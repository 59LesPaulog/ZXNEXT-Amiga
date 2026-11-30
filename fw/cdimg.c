// AmigaNext: CD images (.cue/.bin, .iso) on the SD card, for CD32.
// Track layout follows Main_MiSTer ide_cdrom.cpp (load_cue_file/add_track,
// load_iso_file, cdrom_read_raw_sector) so the CD32 drive model sees the
// same LBAs as on MiSTer.  CHD is not supported (convert with chdman).
#include "lib.h"
#include "fatfs/ff.h"
#include "cdimg.h"

int        cd_track_cnt;
cd_track_t cd_track[CD_MAX_TRACKS + 1];

// file names of the image, packed
#define MAX_CD_FILES 100
static char     fpool[3072];
static uint16_t foff[MAX_CD_FILES];
static int      fcount, fused;

// two open files (usually the data track and the audio track being played),
// each with a FatFs fast-seek cluster map so random reads in a 700 MB file
// don't walk the FAT
typedef struct { int file; FIL f; DWORD clmt[64]; uint32_t age; } slot_t;
static slot_t   slots[2] = { { -1 }, { -1 } };
static uint32_t slot_age;
static int      mounted;

static const char *fname(int i) { return fpool + foff[i]; }

static int add_fname(const char *s)
{
	for (int i = 0; i < fcount; i++) if (!strcmp(fname(i), s)) return i;
	int n = strlen(s) + 1;
	if (fcount >= MAX_CD_FILES || fused + n > (int)sizeof(fpool)) return -1;
	foff[fcount] = fused;
	memcpy(fpool + fused, s, n);
	fused += n;
	return fcount++;
}

static FIL *get_file(int fi)
{
	slot_t *s = 0;
	for (int i = 0; i < 2; i++) if (slots[i].file == fi) s = &slots[i];
	if (!s) {
		s = (slots[0].age <= slots[1].age) ? &slots[0] : &slots[1];
		if (s->file >= 0) f_close(&s->f);
		s->file = -1;
		if (f_open(&s->f, fname(fi), FA_READ) != FR_OK) return 0;
		s->clmt[0] = sizeof(s->clmt) / sizeof(s->clmt[0]);
		s->f.cltbl = s->clmt;
		if (f_lseek(&s->f, CREATE_LINKMAP) != FR_OK) s->f.cltbl = 0;   // too fragmented: plain seeks
		s->file = fi;
	}
	s->age = ++slot_age;
	return &s->f;
}

static uint32_t file_size(int fi)
{
	FILINFO fno;
	return f_stat(fname(fi), &fno) == FR_OK ? (uint32_t)fno.fsize : 0;
}

void cd_close(void)
{
	for (int i = 0; i < 2; i++) { if (slots[i].file >= 0) f_close(&slots[i].f); slots[i].file = -1; }
	cd_track_cnt = fcount = fused = 0;
	mounted = 0;
}

int cd_mounted(void) { return mounted; }

// ------------------------------------------------------------------ .iso
static int load_iso(const char *path)
{
	int fi = add_fname(path);
	if (fi < 0) return 0;
	uint32_t size = file_size(fi);
	if (!size) return 0;
	// 2048-byte sectors, or raw 2352 (sync pattern at the start)
	uint16_t ss = 2048;
	FIL *f = get_file(fi);
	if (!f) return 0;
	uint8_t h[12]; UINT n;
	if (f_read(f, h, 12, &n) == FR_OK && n == 12 && h[0] == 0 && h[11] == 0) {
		int sync = 1;
		for (int i = 1; i < 11; i++) if (h[i] != 0xFF) sync = 0;
		if (sync) ss = 2352;
	}
	memset(cd_track, 0, sizeof(cd_track));
	cd_track[0] = (cd_track_t){ .start = 0, .length = size / ss, .skip = 0, .ssize = ss, .attr = 0x40, .number = 1, .file = fi };
	cd_track[1] = (cd_track_t){ .start = size / ss, .number = 2 };
	cd_track_cnt = 2;
	return 1;
}

// ------------------------------------------------------------------ .cue
static int timecode(const char *s, uint32_t *frames)
{
	int v[3] = { 0, 0, 0 }, k = 0;
	while (*s == ' ' || *s == '\t') s++;
	for (; *s && k < 3; s++) {
		if (*s >= '0' && *s <= '9') v[k] = v[k] * 10 + (*s - '0');
		else if (*s == ':') k++;
		else break;
	}
	if (k != 2) return 0;
	*frames = (v[0] * 60 + v[1]) * 75 + v[2];
	return 1;
}

// Main_MiSTer add_track(): fill in the previous track's length and this
// track's absolute start and byte offset
static int add_track(cd_track_t *curr, uint32_t *shift, int32_t prestart, uint32_t *total_pregap, uint32_t curr_pregap)
{
	uint32_t skip = 0;
	if (cd_track_cnt >= CD_MAX_TRACKS + 1) return 0;
	if (prestart >= 0) {
		if (prestart > (int32_t)curr->start) return 0;
		skip = curr->start - prestart;
	}
	if (!cd_track_cnt) {
		curr->skip = skip * curr->ssize;
		curr->start += curr_pregap;
		*total_pregap = curr_pregap;
		cd_track[cd_track_cnt++] = *curr;
		return 1;
	}
	cd_track_t *prev = &cd_track[cd_track_cnt - 1];
	if (prev->file == curr->file) {
		curr->start += *shift;
		if (!prev->length) prev->length = curr->start + *total_pregap - prev->start - skip;
		curr->skip += prev->skip + prev->length * prev->ssize + skip * curr->ssize;
		*total_pregap += curr_pregap;
		curr->start += *total_pregap;
	}
	else {
		uint32_t tmp = file_size(prev->file) - prev->skip;
		prev->length = tmp / prev->ssize;
		if (tmp % prev->ssize) prev->length++;
		curr->start += prev->start + prev->length + curr_pregap;
		curr->skip = skip * curr->ssize;
		*shift += prev->start + prev->length;
		*total_pregap = curr_pregap;
	}
	if (curr->number <= 1 || prev->number + 1 != curr->number || curr->start < prev->start + prev->length) return 0;
	cd_track[cd_track_cnt++] = *curr;
	return 1;
}

static char *word(char **p)
{
	char *s = *p;
	while (*s == ' ' || *s == '\t') s++;
	char *w = s;
	while (*s && *s != ' ' && *s != '\t') s++;
	if (*s) *s++ = 0;
	*p = s;
	return w;
}

static int load_cue(const char *path)
{
	FIL f; UINT n;
	char *text = (char *)scratch;
	if (f_open(&f, path, FA_READ) != FR_OK) return 0;
	f_read(&f, text, sizeof(scratch) - 1, &n);
	f_close(&f);
	text[n] = 0;

	char dir[PATH_LEN];
	strlcpy_(dir, path, sizeof(dir));
	char *sl = strrchr(dir, '/');
	if (sl) sl[1] = 0; else dir[0] = 0;

	memset(cd_track, 0, sizeof(cd_track));
	cd_track_cnt = 0;
	cd_track_t t = { 0 };
	uint32_t shift = 0, curr_pregap = 0, total_pregap = 0;
	int32_t prestart = -1;
	int can_add = 0, cur_file = -1;

	for (char *line = text; line && *line; ) {
		char *e = line;
		while (*e && *e != '\n' && *e != '\r') e++;
		char *next = *e ? e + 1 : 0;
		*e = 0;
		char *p = line;
		char *cmd = word(&p);
		for (char *c = cmd; *c; c++) *c = toupper(*c);

		if (!strcmp(cmd, "FILE")) {
			if (can_add && !add_track(&t, &shift, prestart, &total_pregap, curr_pregap)) return 0;
			can_add = 0;
			char *q1 = strchr(p, '"'), *q2 = q1 ? strchr(q1 + 1, '"') : 0;
			char name[PATH_LEN];
			if (q1 && q2) { *q2 = 0; strlcpy_(name, dir, sizeof(name)); strlcat_(name, q1 + 1, sizeof(name)); }
			else { strlcpy_(name, dir, sizeof(name)); strlcat_(name, word(&p), sizeof(name)); }
			cur_file = add_fname(name);
			if (cur_file < 0) return 0;
		}
		else if (!strcmp(cmd, "TRACK")) {
			if (can_add && !add_track(&t, &shift, prestart, &total_pregap, curr_pregap)) return 0;
			char *num = word(&p);
			int tn = 0;
			for (; *num >= '0' && *num <= '9'; num++) tn = tn * 10 + (*num - '0');
			char *type = word(&p);
			for (char *c = type; *c; c++) *c = toupper(*c);
			t = (cd_track_t){ .number = tn, .file = cur_file };
			curr_pregap = 0;
			prestart = -1;
			if      (!strcmp(type, "AUDIO"))      { t.ssize = 2352; t.attr = 0; }
			else if (!strcmp(type, "MODE1/2048")) { t.ssize = 2048; t.attr = 0x40; }
			else if (!strcmp(type, "MODE1/2352")) { t.ssize = 2352; t.attr = 0x40; }
			else if (!strcmp(type, "MODE2/2336")) { t.ssize = 2336; t.attr = 0x40; }
			else if (!strcmp(type, "MODE2/2352")) { t.ssize = 2352; t.attr = 0x40; }
			else return 0;
			if (cur_file < 0) return 0;
			can_add = 1;
		}
		else if (!strcmp(cmd, "INDEX")) {
			char *idx = word(&p);
			uint32_t fr;
			if (!timecode(p, &fr)) return 0;
			if (idx[0] == '0' && idx[1] == '1' && !idx[2]) t.start = fr;
			else if (idx[0] == '1' && !idx[1]) t.start = fr;
			else if (idx[0] == '0' && (idx[1] == '0' || !idx[1])) prestart = fr;
		}
		else if (!strcmp(cmd, "PREGAP")) {
			if (!timecode(p, &curr_pregap)) return 0;
		}
		line = next;
	}
	if (!can_add || !add_track(&t, &shift, prestart, &total_pregap, curr_pregap)) return 0;

	// lead-out
	cd_track_t *last = &cd_track[cd_track_cnt - 1];
	if (!last->length) {   // single-file images: length from the file size
		uint32_t tmp = file_size(last->file) - last->skip;
		last->length = tmp / last->ssize + (tmp % last->ssize ? 1 : 0);
	}
	cd_track[cd_track_cnt] = (cd_track_t){ .start = last->start + last->length, .number = last->number + 1 };
	cd_track_cnt++;
	return 1;
}

int cd_open(const char *path)
{
	cd_close();
	const char *ext = strrchr(path, '.');
	int ok = 0;
	if (ext && !strcasecmp(ext, ".cue")) ok = load_cue(path);
	else if (ext && !strcasecmp(ext, ".iso")) ok = load_iso(path);
	if (!ok) { cd_close(); printf_("cd: cannot use %s\n", path); return 0; }
	mounted = 1;
	printf_("cd: %s, %d tracks, lead-out %u\n", path, cd_track_cnt - 1, cd_track[cd_track_cnt - 1].start);
	for (int i = 0; i < cd_track_cnt - 1; i++)
		printf_("cd:  track %d %s start %u length %u (%u-byte sectors)\n", cd_track[i].number,
		        cd_track[i].attr ? "data " : "audio", cd_track[i].start, cd_track[i].length, cd_track[i].ssize);
	return 1;
}

// Main_MiSTer get_track_from_lba(): the pregap before a track belongs to it
static int track_of(uint32_t lba)
{
	for (int i = 0; i < cd_track_cnt; i++) {
		uint32_t s = i ? cd_track[i - 1].start + cd_track[i - 1].length : 0;
		uint32_t e = cd_track[i].start + cd_track[i].length;
		if (lba >= s && lba < e) return i;
	}
	return -1;
}

int cd_read_track_raw(int ti, uint32_t lba, uint8_t *buf, int len)
{
	cd_track_t *t = &cd_track[ti];
	FIL *f = get_file(t->file);
	if (!f) return 0;
	UINT n;
	if (f_lseek(f, t->skip + (lba - t->start) * t->ssize) != FR_OK) return 0;
	return f_read(f, buf, len, &n) == FR_OK && (int)n == len;
}

static uint8_t bcd(uint32_t v) { return ((v / 10) << 4) | (v % 10); }

int cd_read_raw(uint32_t lba, uint8_t *buf)
{
	if (!mounted) return -1;
	int ti = track_of(lba);
	if (ti < 0 || ti >= cd_track_cnt - 1) return -1;
	cd_track_t *t = &cd_track[ti];
	FIL *f = get_file(t->file);
	if (!f) return -1;
	UINT n;
	if (f_lseek(f, t->skip + (lba - t->start) * t->ssize) != FR_OK) return -1;
	if (t->ssize == 2352) return (f_read(f, buf, 2352, &n) == FR_OK && n) ? 0 : -1;
	if (t->ssize == 2336) {
		memset(buf, 0, 16);
		return (f_read(f, buf + 16, 2336, &n) == FR_OK && n) ? 0 : -1;
	}
	// 2048: build the raw sector's sync and header (EDC/ECC are left zero;
	// Akiko and cd.device don't check them)
	memset(buf, 0, 2352);
	memset(buf + 1, 0xFF, 10);
	uint32_t a = lba + 150;
	buf[12] = bcd(a / (75 * 60));
	buf[13] = bcd((a / 75) % 60);
	buf[14] = bcd(a % 75);
	buf[15] = 1;
	return (f_read(f, buf + 16, 2048, &n) == FR_OK && n) ? 0 : -1;
}
