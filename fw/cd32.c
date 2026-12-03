// AmigaNext: CD32 CD drive, on the Akiko host bridge (next/cd32.v).
//
// Port of Main_MiSTer support/minimig/akiko_cd32.cpp (GPL-3.0): the same
// Chinon drive model (command set, TOC drip, data streaming paced by
// Akiko's sector counter, CD audio with subcode Q, the NVRAM save), with the
// SPI transfers replaced by host_soc registers, 32-bit microsecond timers
// and a one-sector cache instead of MiSTer's 4 x 128-sector prefetch.
#include "lib.h"
#include "hw.h"
#include "osd.h"
#include "fatfs/ff.h"
#include "cdimg.h"
#include "cd32.h"

#define ST_REQ      (1u << 4)
#define ST_SEC_REQ  (1u << 3)
#define ST_RX_BUSY  (1u << 2)
#define ST_CDDA_REQ (1u << 1)
#define ST_NVR      (1u << 0)
#define ST_RST(s)   (((s) >> 5) & 3)

#define CS_CMD  0x1
#define CS_SEC  0x3
#define CS_NVR  0x5
#define CS_SUB  0x9

#define SECTOR_BYTES 2352
#define SUB_BYTES    96
#define SUB_ENTRY    12
#define NVR_BYTES    1024
#define CMD_MAX      32

#define CH_ERR_BADCOMMAND 0x80
#define CH_ERR_NODISK     0xf8
#define CH_ERR_CHECKSUM   0x88
#define CDS_ERROR         0x80
#define CDS_PLAYING       0x08
#define CDS_PLAYEND       0x00

static const int command_lengths[16] = { 1,2,1,1,12,2,1,1,4,1,2,-1,-1,-1,-1,-1 };
static const char firmware_id[] = "CHINON  O-658-2 24";

// ------------------------------------------------------------------ time
// microseconds from the cycle counter (28.375 MHz; /28 is 1.3 % fast, fine
// for drive timing).  32 bits wrap after 71 minutes: compare with after().
static uint32_t us_acc, cy_last, cy_rem;
static uint32_t now_us(void)
{
	uint32_t c;
	__asm__ volatile ("rdcycle %0" : "=r"(c));
	cy_rem += c - cy_last;
	cy_last = c;
	us_acc += cy_rem / 28;
	cy_rem %= 28;
	return us_acc;
}
static int after(uint32_t now, uint32_t t) { return (int32_t)(now - t) >= 0; }

#ifdef SIM
#define SPIN_UP_COLD_US 50000
#define SPIN_UP_WARM_US 50000
#else
#define SPIN_UP_COLD_US 8800000
#define SPIN_UP_WARM_US 3500000
#endif
#define PLAY_NOTIFY_US     640
#define TOC_REPEAT         3
#define TOC_PUSH_PERIOD_US 1667
#define TOC_MAX_POINTS     102
#define CMD_TURNAROUND_US  1000
#define SWAP_SETTLE_US     700000

// ------------------------------------------------------------------ state
static uint8_t  cd_initialized, cd_paused, cd_playing, cd_led_state;
static const uint8_t cd_door = 1;
static uint32_t cd_play_start_lba, cd_play_end_lba;
static int32_t  cd_data_lba_base = -1, cd_data_lba_end = -1, cd_data_lba_last = -1, cd_head_lba = -1;
static uint32_t cd_seek_ready_us;
static uint16_t cd_sec_cnt_last;
static uint32_t cd_sec_cnt_high;
static int      cd_rst_seen = -1;
static int8_t   cd_audio_timeout;
static uint32_t cd_audio_notify_us;
static int32_t  cd_cdda_q_pos = -1, cd_cdda_q_end = -1, cd_cdda_lba_next = -1, cd_cdda_lba_end = -1;
static int      cdrom_speed = 1;

enum { MEDIA_UNKNOWN, MEDIA_ABSENT, MEDIA_PRESENT };
static int      media_level = MEDIA_UNKNOWN;
static int      media_push_pending, media_event, media_swap_absent;
static uint32_t media_swap_ready_us;
static int      media_swap_wait;

static uint8_t  toc_buffer[TOC_MAX_POINTS * 13];
static int      toc_point_count, toc_push_idx = -1, toc_dump_tail;
static uint32_t toc_push_last_us, cmd_hold_until_us;
static int      cmd_hold;

static uint32_t spin_disc;
static uint32_t spin_owed_us, spin_ready_us;
static int      spin_pending;

static char     save_path[PATH_LEN];
static int      save_load_pending, save_dirty, save_load_failed;
static uint32_t save_dirty_since;

static uint8_t  secbuf[SECTOR_BYTES];
static int32_t  secbuf_lba = -1;

static int cd_present(void) { return media_level == MEDIA_PRESENT; }

static uint8_t bcd(uint32_t v) { return ((v / 10) << 4) | (v % 10); }
static uint8_t unbcd(uint8_t b) { return (b >> 4) * 10 + (b & 15); }
static uint32_t msf_lba(uint8_t m, uint8_t s, uint8_t f) { return (m * 60u + s) * 75u + f - 150u; }

static uint32_t fnv1a(const char *s)
{
	uint32_t h = 0x811c9dc5u;
	while (*s) { h ^= (uint8_t)*s++; h *= 0x01000193u; }
	return h;
}

// ------------------------------------------------------------------ bridge
static uint32_t status(void) { return AK_STATUS; }

static int wait_status(uint32_t mask, int want_set, int iters)
{
	for (int i = 0; i < iters; i++) if (((status() & mask) != 0) == want_set) return 1;
	return 0;
}

static int drain_command(uint8_t *buf)
{
	AK_CS = CS_CMD;
	buf[0] = (uint8_t)AK_DATA;
	int len = command_lengths[buf[0] & 15];
	int total = len < 0 ? CMD_MAX : len + 1;
	if (total > CMD_MAX) total = CMD_MAX;
	for (int i = 1; i < total; i++) buf[i] = (uint8_t)AK_DATA;
	AK_CS = 0;
	wait_status(ST_REQ, 0, 200);
	return total;
}

static void send_response(const uint8_t *p, int len)
{
	if (len < 1 || len > CMD_MAX) return;
	uint32_t sum = 0;
	AK_CS = CS_CMD;
	for (int i = 0; i < len; i++) { AK_DATA = p[i]; sum += p[i]; }
	AK_DATA = (uint8_t)(0xff - (sum & 0xff));
	AK_CS = 0;
	wait_status(ST_RX_BUSY, 1, 200);
}

static uint16_t read_sec_counter(void)
{
	AK_CS = CS_SEC;
	uint16_t w = (uint16_t)AK_DATA;
	AK_CS = 0;
	return w;
}

static void block_write(uint32_t cs, const uint8_t *buf, int bytes)
{
	AK_CS = cs;
	for (int i = 0; i < bytes; i += 2) AK_DATA = buf[i] | (buf[i + 1] << 8);
	AK_CS = 0;
}

static void cdda_flush(void) { CDDA_FLUSH = 1; }

// ------------------------------------------------------------------ tracks
static int real_tracks(void) { return cd_track_cnt > 0 ? cd_track_cnt - 1 : 0; }

static int sector_is_audio(uint32_t lba)
{
	int n = real_tracks();
	if (!n) return 0;
	if (lba < cd_track[0].start) return !(cd_track[0].attr & 0x40);
	for (int i = 0; i < n; i++) {
		if (lba < cd_track[i].start || lba >= cd_track[i + 1].start) continue;
		int gap = (i + 1 < n) && lba >= cd_track[i].start + cd_track[i].length;
		return !(cd_track[gap ? i + 1 : i].attr & 0x40);
	}
	return 0;
}

static int sector_is_data(uint32_t lba)
{
	int n = real_tracks();
	for (int i = 0; i < n; i++)
		if ((cd_track[i].attr & 0x40) && lba >= cd_track[i].start && lba < cd_track[i + 1].start) return 1;
	return 0;
}

// ------------------------------------------------------------------ TOC
static void toc_pack(int point, uint8_t control, uint32_t v)
{
	if (toc_point_count >= TOC_MAX_POINTS) return;
	uint8_t *d = &toc_buffer[toc_point_count * 13];
	memset(d, 0, 13);
	d[1] = 1u | (control << 4);
	d[3] = point < 100 ? bcd(point) : (uint8_t)point;
	if (point == 0xA0 || point == 0xA1) d[8] = bcd(v);
	else {
		uint32_t lsn = v + 150u;
		d[8]  = bcd((lsn / 75u) / 60u);
		d[9]  = bcd((lsn / 75u) % 60u);
		d[10] = bcd(lsn % 75u);
	}
	toc_point_count++;
}

static void build_toc(void)
{
	toc_point_count = 0;
	toc_push_idx = -1;
	toc_dump_tail = 0;
	int n = real_tracks();
	if (!cd_mounted() || n < 1 || n > 99) return;
	uint8_t first = (cd_track[0].attr & 0x40) ? 4 : 0;
	toc_pack(0xA0, first, 1);
	toc_pack(0xA1, first, n);
	toc_pack(0xA2, first, cd_track[n].start);
	for (int i = 0; i < n; i++) toc_pack(cd_track[i].number, (cd_track[i].attr & 0x40) ? 4 : 0, cd_track[i].start);
	toc_push_last_us = 0;
}

static void push_toc_entry(void)
{
	uint8_t r[15];
	memset(r, 0, sizeof(r));
	r[0] = 0x06;
	if (!toc_point_count) {
		r[1] = CDS_ERROR | cd_door;
		send_response(r, 15);
		toc_push_idx = -1;
		toc_dump_tail = 1;
		return;
	}
	int point_idx = toc_push_idx / TOC_REPEAT;
	int tracks = toc_point_count - 3;
	int idx = point_idx < tracks ? point_idx + 3 : point_idx - tracks;
	r[1] = 0x0a;
	memcpy(r + 2, &toc_buffer[idx * 13], 13);
	r[6] = bcd(99);
	r[7] = bcd(24u + (uint32_t)toc_push_idx / 75u);
	r[8] = bcd((uint32_t)toc_push_idx % 75u);
	send_response(r, 15);
	toc_push_idx++;
	if (toc_push_idx / TOC_REPEAT >= toc_point_count) {
		toc_push_idx = -1;
		toc_dump_tail = 1;
	}
}

// ------------------------------------------------------------------ commands
static void stop_audio(void)
{
	cd_cdda_lba_next = -1;
	cd_cdda_lba_end  = -1;
}

static void cmd_info(const uint8_t *cmd)
{
	uint8_t r[20];
	r[0] = cmd[0];
	r[1] = cd_door;
	memcpy(&r[2], firmware_id, 18);
	send_response(r, 20);
	cd_initialized = 2;
}

static void playend_notify(int st)
{
	uint8_t r[2];
	r[0] = 0x04;
	r[1] = (st < 0 ? CDS_ERROR : st == 0 ? (CDS_PLAYING | 0x02) : CDS_PLAYEND) | cd_door;
	send_response(r, 2);
}

static void cmd_stop(const uint8_t *cmd)
{
	uint8_t r[2];
	r[0] = cmd[0];
	r[1] = cd_present() ? 0x00 : (CH_ERR_NODISK | cd_door);
	if (cd_present()) cdda_flush();
	cd_playing = cd_paused = 0;
	cd_data_lba_base = cd_data_lba_end = -1;
	stop_audio();
	cd_audio_timeout = 0;
	send_response(r, 2);
}

static void cmd_pause(const uint8_t *cmd)
{
	uint8_t r[2];
	r[0] = cmd[0];
	if (!cd_present()) r[1] = CH_ERR_NODISK | cd_door;
	else { r[1] = (cd_playing ? CDS_PLAYING : 0) | cd_door; cd_paused = 1; }
	toc_push_idx = -1;
	toc_push_last_us = 0;
	toc_dump_tail = 0;
	cd_audio_timeout = 0;
	send_response(r, 2);
}

static void cmd_unpause(const uint8_t *cmd)
{
	uint8_t r[2];
	r[0] = cmd[0];
	if (!cd_present()) r[1] = CH_ERR_NODISK | cd_door;
	else { r[1] = (cd_playing ? CDS_PLAYING : 0) | cd_door; cd_paused = 0; }
	send_response(r, 2);
}

static uint32_t drive_seek_ms(int32_t seek)
{
	static const int32_t d[] = { 0, 1000, 10000, 100000, 200000 }, f[] = { 19, 26, 44, 77, 102 };
	int i = 1;
	while (i < 4 && seek > d[i]) i++;
	return ((seek > d[4]) ? f[4] : f[i - 1] + (f[i] - f[i - 1]) * (seek - d[i - 1]) / (d[i] - d[i - 1])) * 1000 / 75;
}

static uint32_t seek_ms(int32_t lba)
{
	int32_t s = cd_head_lba - lba;
	if (s < 0) s = -s;
	if (s <= 2) return 1000 / (75 * cdrom_speed);
	return drive_seek_ms(s);
}

static void cmd_multi(const uint8_t *cmd)
{
	uint8_t r[2];
	r[0] = cmd[0];
	if (cd_playing) { cd_playing = 0; stop_audio(); cdda_flush(); }
	cd_paused = 0;
	cdrom_speed = (cmd[8] & 0x40) ? 2 : 1;
	if (!cd_present()) { r[1] = 0x01; send_response(r, 2); return; }

	uint32_t s_total = (unbcd(cmd[1]) * 60u + unbcd(cmd[2])) * 75u + unbcd(cmd[3]);
	int seek_negative = s_total < 150u;
	uint32_t s_lba = s_total - 150u;
	uint32_t e_lba = msf_lba(unbcd(cmd[4]), unbcd(cmd[5]), unbcd(cmd[6]));
	int32_t  e_pos = (int32_t)e_lba;
	cd_play_start_lba = s_lba;
	cd_play_end_lba   = e_lba;

	int data_read = (cmd[7] & 0x80) != 0;
	if (data_read || seek_negative) { cd_playing = 0; stop_audio(); cd_audio_timeout = 0; }
	if (data_read) {
		cd_data_lba_base = seek_negative ? -1 : (int32_t)s_lba;
		cd_data_lba_end  = e_pos;
		cd_sec_cnt_last  = 0;
		cd_sec_cnt_high  = 0;
		r[1] = 0x02;
		cd_seek_ready_us = now_us() + seek_ms((int32_t)s_lba) * 1000;
	}
	else if (seek_negative) {
		cd_data_lba_base = -1;
		toc_push_idx = 0;
		toc_push_last_us = 0;
		toc_dump_tail = 0;
		r[1] = 0x00;
	}
	else {
		cd_data_lba_base = -1;
		toc_push_idx = -1;
		toc_dump_tail = 0;
		r[1] = 0x42;
		if (sector_is_audio(s_lba)) {
			cd_playing       = 1;
			cd_cdda_lba_next = (int32_t)s_lba;
			cd_cdda_lba_end  = e_pos;
			cd_cdda_q_pos    = (int32_t)s_lba;
			cd_cdda_q_end    = e_pos;
			cd_head_lba      = (int32_t)s_lba;
			if (e_pos <= (int32_t)s_lba) { stop_audio(); cd_audio_timeout = -1; }
			else { cd_audio_timeout = 1; cd_audio_notify_us = now_us() + PLAY_NOTIFY_US; }
		}
		else { stop_audio(); cd_audio_timeout = -3; }
	}
	send_response(r, 2);
}

static void cmd_led(const uint8_t *cmd)
{
	if (cmd[1] & 0x80) {
		uint8_t r[2];
		cd_led_state = cmd[1] & 1;
		r[0] = cmd[0];
		r[1] = cd_led_state;
		send_response(r, 2);
	}
}

static void q_position(uint32_t lba, uint8_t q[12])
{
	memset(q, 0, 12);
	int n = real_tracks();
	if (!n) return;
	int i = n - 1;
	while (i >= 0 && lba < cd_track[i].start) i--;
	const cd_track_t *t;
	uint8_t index = 1;
	uint32_t rel;
	if (i < 0) { t = &cd_track[0]; index = 0; rel = t->start - lba; }
	else if (i + 1 < n && lba >= cd_track[i].start + cd_track[i].length) { t = &cd_track[i + 1]; index = 0; rel = t->start - lba; }
	else { t = &cd_track[i]; rel = lba - t->start; }
	uint32_t ab = lba + 150u;
	q[0] = (t->attr & 0xf0) | 0x01;
	q[1] = bcd(t->number);
	q[2] = bcd(index);
	q[3] = bcd((rel / 75u) / 60u);
	q[4] = bcd((rel / 75u) % 60u);
	q[5] = bcd(rel % 75u);
	q[7] = bcd((ab / 75u) / 60u);
	q[8] = bcd((ab / 75u) % 60u);
	q[9] = bcd(ab % 75u);
	uint16_t crc = 0;
	for (int k = 0; k < 10; k++) {
		crc ^= (uint16_t)(q[k] << 8);
		for (int b = 0; b < 8; b++) crc = (crc & 0x8000) ? (uint16_t)((crc << 1) ^ 0x1021) : (uint16_t)(crc << 1);
	}
	crc = ~crc;
	q[10] = crc >> 8;
	q[11] = (uint8_t)crc;
}

static void cmd_subq(const uint8_t *cmd)
{
	uint8_t r[15];
	memset(r, 0, sizeof(r));
	r[0] = cmd[0];
	if (cd_mounted() && cd_playing) {
		int32_t pos = cd_cdda_lba_next >= 0 ? cd_cdda_lba_next : cd_cdda_q_pos >= 0 ? cd_cdda_q_pos : (int32_t)cd_play_start_lba;
		uint8_t q[12];
		q_position((uint32_t)pos, q);
		r[3] = q[0]; r[4] = q[1]; r[5] = q[2];
		memcpy(&r[6], &q[3], 3);
		memcpy(&r[10], &q[7], 3);
	}
	send_response(r, 15);
}

static void cmd_bad(const uint8_t *cmd, uint8_t err)
{
	uint8_t r[2];
	r[0] = (cmd[0] & 0xf0) | 5;
	r[1] = err | cd_door;
	send_response(r, 2);
}

// ------------------------------------------------------------------ subcode
static void push_subcode(uint32_t lba)
{
	static uint8_t s[SUB_BYTES], d[SUB_BYTES];
	memset(s, 0, sizeof(s));
	q_position(lba, s + SUB_ENTRY);
	for (int i = 0; i < SUB_BYTES; i++) {
		int dmask = 0x80, smask = 1 << (7 - (i & 7));
		d[i] = 0;
		for (int j = 0; j < 8; j++) { if (s[(i / 8) + j * SUB_ENTRY] & smask) d[i] |= dmask; dmask >>= 1; }
	}
	AK_CS = CS_SUB;
	for (int i = 0; i < SUB_BYTES; i++) AK_DATA = d[i];
	AK_CS = 0;
}

// ------------------------------------------------------------------ NVRAM (CD32 save memory)
static const uint8_t nvr_blank_head[9] = { 0x00, 0x56, 0xA9, 0, 0, 0, 0, 0, 0x02 };

static void nvr_dump(uint8_t *out)
{
	AK_CS = CS_NVR;
	for (int i = 0; i < NVR_BYTES; i++) out[i] = (uint8_t)AK_DATA;
	AK_CS = 0;
}

static void nvr_load_blank(void)
{
	uint8_t *b = scratch;
	memset(b, 0, NVR_BYTES);
	memcpy(b, nvr_blank_head, sizeof(nvr_blank_head));
	block_write(CS_NVR, b, NVR_BYTES);
}

static void nvr_load(const char *path)
{
	uint8_t *b = scratch;
	FIL f; UINT n;
	save_load_failed = 0;
	if (f_open(&f, path, FA_READ) != FR_OK) { printf_("cd32: no save yet (%s)\n", path); nvr_load_blank(); return; }
	int ok = f_size(&f) == NVR_BYTES && f_read(&f, b, NVR_BYTES, &n) == FR_OK && n == NVR_BYTES;
	f_close(&f);
	if (!ok) { save_load_failed = 1; printf_("cd32: bad save file %s\n", path); return; }
	block_write(CS_NVR, b, NVR_BYTES);
	printf_("cd32: save memory loaded from %s\n", path);
}

static int nvr_save(void)
{
	uint8_t *b = scratch, *disk = scratch + NVR_BYTES;
	if (!save_path[0] || save_load_failed) return 0;
	nvr_dump(b);
	FIL f; UINT n;
	if (f_open(&f, save_path, FA_READ) == FR_OK) {
		int same = f_read(&f, disk, NVR_BYTES, &n) == FR_OK && n == NVR_BYTES && !memcmp(disk, b, NVR_BYTES);
		f_close(&f);
		if (same) return 1;
	}
	f_mkdir("/amiga/saves");
	if (f_open(&f, save_path, FA_WRITE | FA_CREATE_ALWAYS) != FR_OK) return 0;
	int ok = f_write(&f, b, NVR_BYTES, &n) == FR_OK && n == NVR_BYTES;
	f_close(&f);
	printf_("cd32: save memory written to %s\n", save_path);
	return ok;
}

// ------------------------------------------------------------------ CD audio
static int cdda_pump(void)
{
	if (cd_cdda_lba_next < 0 || cd_paused) return 0;
	if (!(status() & ST_CDDA_REQ)) return 0;
	uint32_t lba = (uint32_t)cd_cdda_lba_next;
	uint32_t lead_out = real_tracks() ? cd_track[real_tracks()].start : 0;
	if (lba >= lead_out) {
		cd_cdda_q_pos = (int32_t)lba;
		stop_audio();
		cd_audio_timeout = -1;
		return 0;
	}
	// find the track (an index-0 gap is read from the previous track's file)
	int ti = -1, index0 = 0, n = real_tracks();
	for (int i = 0; i < n; i++) {
		uint32_t end = cd_track[i].start + cd_track[i].length;
		if (lba >= cd_track[i].start && lba < end) { ti = i; break; }
		if (i + 1 < n && lba < cd_track[i + 1].start && lba >= end) { ti = i; index0 = 1; break; }
	}
	int ok = 0;
	if (ti >= 0 && !(cd_track[ti].attr & 0x40) && cd_track[ti].ssize == 2352) {
		int rt = (index0 && cd_track[ti].number > 1) ? cd_track[ti].number - 2 : ti;
		ok = cd_read_track_raw(rt, lba, secbuf, SECTOR_BYTES);
	}
	secbuf_lba = -1;
	const int16_t *smp = (const int16_t *)secbuf;
	for (int i = 0; i < SECTOR_BYTES / 2; i++) CDDA_DATA = ok ? (uint16_t)smp[i] : 0;   // L, R, L, R ...
	cd_cdda_lba_next++;
	cd_cdda_q_pos = cd_head_lba = (int32_t)lba;
	push_subcode(lba);
	if (cd_cdda_lba_next >= cd_cdda_lba_end) {
		cd_cdda_q_pos = cd_cdda_q_end;
		stop_audio();
		cd_audio_timeout = -1;
	}
	return 1;
}

// ------------------------------------------------------------------ data
static uint32_t sector_count(uint16_t counter)
{
	if (counter < cd_sec_cnt_last)
		cd_sec_cnt_high = (cd_sec_cnt_last == 0xffff && !counter) ? cd_sec_cnt_high + 0x10000 : 0;
	cd_sec_cnt_last = counter;
	return cd_sec_cnt_high + counter;
}

static int handle_sec_req(void)
{
	uint16_t counter = read_sec_counter();
	if (cd_data_lba_base == -1 || !cd_mounted()) return 0;
	int32_t lba_s = cd_data_lba_base + (int32_t)sector_count(counter);
	if (cd_data_lba_end >= 0 && lba_s > cd_data_lba_end) { cd_data_lba_base = cd_data_lba_end = -1; return 0; }
	int at_end = cd_data_lba_end >= 0 && lba_s == cd_data_lba_end;
	int32_t rl = at_end ? lba_s - 1 : lba_s;
	if (rl < 0 || !sector_is_data((uint32_t)rl)) {
		if (at_end) cd_data_lba_base = cd_data_lba_end = -1;
		return 0;
	}
	if (secbuf_lba != rl) {
		if (cd_read_raw((uint32_t)rl, secbuf) != 0) { secbuf_lba = -1; return 0; }
		secbuf_lba = rl;
	}
	if (!after(now_us(), cd_seek_ready_us)) return 0;
	if (read_sec_counter() != counter) return 0;
	cd_data_lba_last = cd_head_lba = rl;
	block_write(CS_SEC, secbuf, SECTOR_BYTES);
	push_subcode((uint32_t)rl);
#ifdef SIM
	{ static uint32_t n, t0; if (!n) t0 = millis(); if (++n == 65) { printf_("cd32: 64 sectors in %u ms\n", millis() - t0); n = 0; } }
#endif
	if (at_end) cd_data_lba_base = cd_data_lba_end = -1;
	return 1;
}

// ------------------------------------------------------------------ reset / media
static void guest_reset(void)
{
	cd_initialized = cd_paused = cd_playing = cd_led_state = 0;
	cd_data_lba_base = cd_data_lba_end = -1;
	cd_audio_timeout = 0;
	stop_audio();
	media_push_pending = media_swap_absent = media_swap_wait = 0;
	toc_push_idx = -1;
	toc_dump_tail = 0;
	cmd_hold = 0;
	cdrom_speed = 1;
	cd_sec_cnt_last = 0;
	cd_sec_cnt_high = 0;
	cdda_flush();
}

void cd32_init(void)
{
	guest_reset();
	cd_rst_seen = -1;
	cd_head_lba = cd_data_lba_last = -1;
	media_level = MEDIA_UNKNOWN;
	media_event = 0;
	toc_point_count = 0;
	secbuf_lba = -1;
	// the save memory is block RAM: give it its contents again
	if (save_path[0]) save_load_pending = 1;
	else nvr_load_blank();
}

void cd32_set_cd(const char *path)
{
	media_event = 1;
	uint32_t disc = (path && *path) ? fnv1a(path) : 0;
	if (disc != spin_disc) {
		spin_disc = disc;
		spin_owed_us = !disc ? 0 : cd_initialized < 2 ? SPIN_UP_COLD_US : SPIN_UP_WARM_US;
		spin_pending = 0;
	}
	char np[PATH_LEN] = "";
	if (path && *path) {
		const char *b = strrchr(path, '/');
		b = b ? b + 1 : path;
		snprintf_(np, sizeof(np), "/amiga/saves/cd32-%08x.nvr", fnv1a(b));
	}
	if (!strcmp(np, save_path)) return;
	if (save_path[0] && save_dirty) nvr_save();
	strlcpy_(save_path, np, sizeof(save_path));
	save_dirty = 0;
	save_load_failed = 0;
	save_load_pending = save_path[0] != 0;
}

void cd32_menu_opened(void)
{
	if (save_dirty && nvr_save()) save_dirty = 0;
}

static void spin_up(uint32_t now)
{
	if (!spin_owed_us) return;
	spin_ready_us = now + spin_owed_us;
	spin_owed_us = 0;
	spin_pending = 1;
}

static int spinning(uint32_t now)
{
	if (spin_pending && after(now, spin_ready_us)) spin_pending = 0;
	return spin_pending;
}

// ------------------------------------------------------------------ main loop
void cd32_poll(void)
{
	int level = cd_mounted() ? MEDIA_PRESENT : MEDIA_ABSENT;
	uint32_t now = now_us();

	if (level != media_level || media_event) {
		int swap = media_event && level == MEDIA_PRESENT && cd_initialized >= 1;
		media_event = 0;
		cd_data_lba_base = cd_data_lba_end = -1;
		cd_head_lba = -1;
		secbuf_lba = -1;
		stop_audio();
		cd_playing = cd_paused = 0;
		cd_audio_timeout = 0;
		toc_point_count = 0;
		toc_push_idx = -1;
		toc_dump_tail = 0;
		cdda_flush();
		media_level = level;
		media_push_pending = 1;
		if (swap) media_swap_absent = 1;
		if (level == MEDIA_PRESENT) build_toc();
		if (level == MEDIA_PRESENT && !swap) spin_up(now);
	}

	if (save_load_pending && !scratch_names) {
		save_load_pending = 0;
		nvr_load(save_path);
	}

	uint32_t st = status();
	int rst = ST_RST(st);
	if (rst != cd_rst_seen) {
		if (cd_rst_seen >= 0) guest_reset();
		cd_rst_seen = rst;
		return;
	}
	int rx_idle = !(st & ST_RX_BUSY);

	if (toc_dump_tail && rx_idle) {
		toc_dump_tail = 0;
		cmd_hold = 1;
		cmd_hold_until_us = now + CMD_TURNAROUND_US;
	}
	if (cmd_hold && after(now, cmd_hold_until_us)) cmd_hold = 0;

	if (cd_initialized == 0 && rx_idle) {
		if (cd_present()) { uint8_t r[2] = { 0x0a, 0x83 }; send_response(r, 2); }
		media_push_pending = 0;
		cd_initialized = 1;
		return;
	}

	if (media_swap_absent && cd_initialized >= 1 && rx_idle) {
		uint8_t r[2] = { 0x0a, 0x00 };
		send_response(r, 2);
		media_swap_absent = 0;
		media_swap_wait = 1;
		media_swap_ready_us = now + SWAP_SETTLE_US;
		return;
	}

	if (media_push_pending && cd_initialized >= 1 && rx_idle && (!media_swap_wait || after(now, media_swap_ready_us))) {
		media_swap_wait = 0;
		uint8_t r[2] = { 0x0a, cd_present() ? 0x83 : 0x00 };
		send_response(r, 2);
		media_push_pending = 0;
		build_toc();
		if (cd_present()) spin_up(now);
		return;
	}

	// save memory: write it out a few seconds after the game last changed it
	// (the dirty flag stays set until the memory is read out by nvr_save)
	if ((st & ST_NVR) && !save_dirty) { save_dirty = 1; save_dirty_since = now; }
	if (save_dirty && !scratch_names && after(now, save_dirty_since + 3000000) && cd_data_lba_base < 0 && cd_cdda_lba_next < 0) {
		if (!save_path[0] || save_load_failed || nvr_save()) save_dirty = 0;
		else save_dirty_since = now;
	}

	if (cd_audio_timeout && rx_idle && cd_initialized >= 2) {
		if (cd_audio_timeout == 1) {
			if (after(now, cd_audio_notify_us)) { playend_notify(0); cd_audio_timeout = 0; return; }
		}
		else if (cd_audio_timeout == -1) cd_audio_timeout = -2;
		else if (cd_audio_timeout == -2) { playend_notify(1); cd_playing = 0; cd_audio_timeout = 0; return; }
		else if (cd_audio_timeout == -3) { playend_notify(-1); cd_playing = 0; cd_audio_timeout = 0; return; }
	}

	if (cd_initialized == 2 && toc_push_idx >= 0 && rx_idle && !spinning(now) &&
	    (now - toc_push_last_us) >= TOC_PUSH_PERIOD_US) {
		toc_push_last_us = now;
		push_toc_entry();
		return;
	}

	if (cdda_pump()) return;

	if (st & ST_SEC_REQ) { if (handle_sec_req()) return; }

	if (!(st & ST_REQ)) return;
	if (toc_push_idx >= 0 || toc_dump_tail || cmd_hold) return;

	uint8_t cmd[CMD_MAX];
	int n = drain_command(cmd);
	if (n < 1) return;
	int op = cmd[0] & 15;
	int len = command_lengths[op];
	if (len > 0) {
		if (n < len + 1) { cmd_bad(cmd, CH_ERR_CHECKSUM); return; }
		uint32_t sum = 0;
		for (int i = 0; i < len + 1; i++) sum += cmd[i];
		if ((sum & 0xff) != 0xff) { cmd_bad(cmd, CH_ERR_CHECKSUM); return; }
	}
#ifdef SIM
	if (op != 5) { printf_("cd32: cmd %x:", op); for (int i = 0; i < n && i < 13; i++) printf_(" %02x", cmd[i]); printf_("\n"); }
#endif
	switch (op) {
		case 0x0: { uint8_t r[1] = { cmd[0] }; send_response(r, 1); break; }
		case 0x1: cmd_stop(cmd);    break;
		case 0x2: cmd_pause(cmd);   break;
		case 0x3: cmd_unpause(cmd); break;
		case 0x4: cmd_multi(cmd);   break;
		case 0x5: cmd_led(cmd);     break;
		case 0x6: cmd_subq(cmd);    break;
		case 0x7: cmd_info(cmd);    break;
		case 0x8: case 0x9: case 0xa: break;
		default:  cmd_bad(cmd, CH_ERR_BADCOMMAND); break;
	}
}
