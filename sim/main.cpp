// AmigaNext Verilator harness: clocks, SD card (SPI) model on a FAT image,
// UART console, frame capture and pass/fail checks of the test ROM.
//
//   obj/Vtb sd.img [max_ms]
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <vector>
#include <string>
#include "Vtb.h"
#include "verilated.h"

static Vtb *top;
static uint64_t t114 = 0;          // clk_114 cycles

// ------------------------------------------------------------ SD card
struct SdCard {
	FILE *img = nullptr;
	bool cs_prev = true, sclk_prev = false;
	uint8_t rx = 0; int rx_bits = 0;
	uint8_t tx = 0xFF; int tx_bits = 0;
	std::vector<uint8_t> out;        // bytes queued to send
	uint8_t cmdbuf[6]; int cmdlen = 0;
	bool app = false, idle = true;
	// write state
	int wr_state = 0; uint32_t wr_lba = 0; int wr_count = 0; uint8_t wr_buf[512];
	uint64_t reads = 0, writes = 0;

	void queue(uint8_t b) { out.push_back(b); }
	void command(uint8_t c, uint32_t arg) {
		queue(0xFF);                                    // NCR
		if (app) {
			app = false;
			if (c == 41) { idle = false; queue(0x00); return; }
			queue(idle ? 1 : 0); return;
		}
		switch (c) {
		case 0:  idle = true; queue(0x01); break;
		case 8:  queue(0x01); queue(0); queue(0); queue(1); queue(0xAA); break;
		case 55: app = true; queue(idle ? 1 : 0); break;
		case 58: queue(0x00); queue(0xC0); queue(0xFF); queue(0x80); queue(0x00); break;
		case 16: queue(0x00); break;
		case 17: {
			queue(0x00); queue(0xFF); queue(0xFE);
			uint8_t b[512]; memset(b, 0, 512);
			fseek(img, (long)arg * 512, SEEK_SET); if (fread(b, 1, 512, img) != 512) {}
			for (int i = 0; i < 512; i++) queue(b[i]);
			queue(0x12); queue(0x34);
			reads++;
			break; }
		case 24: queue(0x00); wr_state = 1; wr_lba = arg; break;
		default: queue(0x04); break;                    // illegal command
		}
	}
	void byte_in(uint8_t b) {
		if (wr_state == 1) { if (b == 0xFE) { wr_state = 2; wr_count = 0; } return; }
		if (wr_state == 2) {
			if (wr_count < 512) wr_buf[wr_count] = b;
			if (++wr_count == 514) {
				fseek(img, (long)wr_lba * 512, SEEK_SET); fwrite(wr_buf, 1, 512, img); fflush(img);
				writes++;
				queue(0x05); queue(0x00); queue(0x00); queue(0xFF);
				wr_state = 0;
			}
			return;
		}
		if (cmdlen == 0 && (b & 0xC0) != 0x40) return;
		cmdbuf[cmdlen++] = b;
		if (cmdlen == 6) {
			cmdlen = 0;
			command(cmdbuf[0] & 0x3F, (cmdbuf[1] << 24) | (cmdbuf[2] << 16) | (cmdbuf[3] << 8) | cmdbuf[4]);
		}
	}
	void load_tx() {
		if (!out.empty()) { tx = out.front(); out.erase(out.begin()); } else tx = 0xFF;
		tx_bits = 0;
	}
	// called every clk_sys cycle
	void tick() {
		bool cs = top->sd_cs_n, sclk = top->sd_sclk;
		if (cs) { cmdlen = 0; rx_bits = 0; top->sd_miso = 1; cs_prev = cs; sclk_prev = sclk; return; }
		if (cs_prev && !cs) { rx_bits = 0; load_tx(); }
		if (!sclk_prev && sclk) {                       // rising: sample MOSI
			rx = (rx << 1) | (top->sd_mosi & 1);
			if (++rx_bits == 8) { rx_bits = 0; byte_in(rx); }
		}
		if (sclk_prev && !sclk) {                       // falling: next MISO bit
			if (++tx_bits == 8) load_tx();
		}
		top->sd_miso = (tx >> (7 - tx_bits)) & 1;
		cs_prev = cs; sclk_prev = sclk;
	}
} sd;

// ------------------------------------------------------------ UART (115200 @ 28.375 MHz)
struct Uart {
	int state = -1; int cnt = 0; uint8_t byte = 0; bool prev = true;
	std::string line;
	void tick() {
		bool tx = top->uart_tx;
		if (state < 0) { if (prev && !tx) { state = 0; cnt = 246 + 123; byte = 0; } }
		else if (--cnt == 0) {
			if (state < 8) { byte |= (tx ? 1 : 0) << state; state++; cnt = 246; }
			else {
				state = -1;
				if (byte == '\n') { printf("[fw] %s\n", line.c_str()); fflush(stdout); line.clear(); }
				else if (byte != '\r') line += (char)byte;
			}
		}
		prev = tx;
	}
} uart;

// ------------------------------------------------------------ video
struct Video {
	int x = 0, y = 0, frames = 0; bool hs_prev = false, vs_prev = false, de_prev = false;
	std::vector<uint32_t> fb = std::vector<uint32_t>(1024 * 700, 0);
	int w = 0, h = 0;
	void save(const char *name) {
		FILE *f = fopen(name, "wb");
		int W = w ? w : 800, H = h ? h : 600;
		fprintf(f, "P6\n%d %d\n255\n", W, H);
		for (int j = 0; j < H; j++) for (int i = 0; i < W; i++) {
			uint32_t p = fb[j * 1024 + i];
			fputc(p >> 16, f); fputc(p >> 8, f); fputc(p, f);
		}
		fclose(f);
	}
	uint32_t centre() { return fb[(h ? h / 2 : 300) * 1024 + (w ? w / 2 : 400)]; }
	void tick() {
		bool de = top->osd_de, vs = top->osd_vs;
		if (!vs_prev && vs) { if (y > 10) { h = y; frames++; } y = 0; }
		if (de && x < 1024 && y < 700) fb[y * 1024 + x] = top->osd_rgb;
		if (de) x++;
		if (de_prev && !de) { if (x > 100) w = x; x = 0; y++; }
		de_prev = de; vs_prev = vs;
	}
} video;


// ------------------------------------------------------------ HDMI receiver model
// Decodes the three TMDS words per pixel the way a sink would: control,
// guard bands, TERC4 data islands (with BCH ECC checks) and video.
struct Hdmi {
	int terc4[1024]; int ctrl[1024];
	enum { NONE, VGUARD, DGUARD, TERC, CTRL, VIDEO } last = NONE;
	int run = 0;                 // TERC4 cycles in the current island
	int pre_run = 0;             // consecutive data-island preamble cycles
	bool in_island = false;
	uint32_t hdr = 0; uint64_t sub[4] = {0,0,0,0};
	uint64_t packets = 0, bad_ecc = 0, bad_structure = 0, types[256] = {0};
	uint32_t acr_n = 0, acr_cts = 0;
	std::vector<int16_t> left;   // decoded audio samples (L)
	uint64_t video_pixels = 0, video_mismatch = 0, first_mm = 0, last_mm = 0;
	uint32_t rgb_hist[4] = {0,0,0,0}; int de_hist[4] = {0,0,0,0};
	int vline = 0, vcol = 0, vs_prev = 0, de_prev2 = 0;
	Hdmi() {
		static const char *t[16] = {"1010011100","1001100011","1011100100","1011100010","0101110001","0100011110",
			"0110001110","0100111100","1011001100","0100111001","0110011100","1011000110","1010001110","1001110001",
			"0101100011","1011000011"};
		for (int i = 0; i < 1024; i++) terc4[i] = -1, ctrl[i] = -1;
		for (int k = 0; k < 16; k++) { int v = 0; for (int b = 0; b < 10; b++) v = (v << 1) | (t[k][b] - '0'); terc4[v] = k; }
		ctrl[0b1101010100] = 0; ctrl[0b0010101011] = 1; ctrl[0b0101010100] = 2; ctrl[0b1010101011] = 3;
	}
	static uint8_t ecc8(const uint8_t *bits, int n) {
		uint8_t e = 0;
		for (int i = 0; i < n; i++) e = (e >> 1) ^ (((e ^ bits[i]) & 1) ? 0x83 : 0);
		return e;
	}
	static int tmds_decode(int q) {
		int d = q & 0xFF; if (q & 0x200) d ^= 0xFF;
		int out = d & 1;
		for (int i = 1; i < 8; i++) {
			int b = ((d >> i) ^ (d >> (i - 1))) & 1;
			if (!(q & 0x100)) b ^= 1;
			out |= b << i;
		}
		return out;
	}
	void finish_packet() {
		packets++;
		uint8_t hb[24], hp = (hdr >> 24) & 0xFF;
		for (int i = 0; i < 24; i++) hb[i] = (hdr >> i) & 1;
		if (ecc8(hb, 24) != hp) bad_ecc++;
		for (int k = 0; k < 4; k++) {
			uint8_t sb[56]; for (int i = 0; i < 56; i++) sb[i] = (sub[k] >> i) & 1;
			if (ecc8(sb, 56) != ((sub[k] >> 56) & 0xFF)) bad_ecc++;
		}
		uint8_t type = hdr & 0xFF;
		types[type]++;
		if (type == 0x01) {
			uint64_t s = sub[0];
			acr_cts = (((s >> 8) & 0x0F) << 16) | (((s >> 16) & 0xFF) << 8) | ((s >> 24) & 0xFF);
			acr_n   = (((s >> 32) & 0x0F) << 16) | (((s >> 40) & 0xFF) << 8) | ((s >> 48) & 0xFF);
		}
		if (type == 0x02) {
			uint8_t present = (hdr >> 8) & 0x0F;
			for (int k = 0; k < 4; k++) if (present & (1 << k)) left.push_back((int16_t)((sub[k] >> 8) & 0xFFFF));
		}
	}
	void tick(int q0, int q1, int q2, uint32_t rgb_in, bool de_in, bool vs_in = false) {
		if (vs_in && !vs_prev) vline = 0;
		vs_prev = vs_in;
		if (de_in) vcol++;
		if (!de_in && de_prev2) { vline++; vcol = 0; }
		de_prev2 = de_in;
		// sink-side view of the expected pixel (hdmi_tx delays video and DE by 3 clocks)
		rgb_hist[3] = rgb_hist[2]; rgb_hist[2] = rgb_hist[1]; rgb_hist[1] = rgb_hist[0]; rgb_hist[0] = rgb_in;
		de_hist[3] = de_hist[2]; de_hist[2] = de_hist[1]; de_hist[1] = de_hist[0]; de_hist[0] = de_in;

		bool vguard = q0 == 0b1011001100 && q1 == 0b0100110011 && q2 == 0b1011001100;
		bool dguard = q1 == 0b0100110011 && q2 == 0b0100110011 && terc4[q0] >= 0;
		bool terc   = terc4[q0] >= 0 && terc4[q1] >= 0 && terc4[q2] >= 0 && !dguard;
		bool isctrl = ctrl[q0] >= 0 && ctrl[q1] >= 0 && ctrl[q2] >= 0;

		if (isctrl) {
			// data island preamble: CTL0..3 = 1,0,1,0 -> ch1 = 01, ch2 = 01
			if (ctrl[q1] == 1 && ctrl[q2] == 1) pre_run++; else pre_run = 0;
			if (in_island) { bad_structure++; in_island = false; }
			last = CTRL; return;
		}
		if (dguard) {
			// guard bands are 2 cycles: leading (after the preamble) or trailing (after packets)
			if (!in_island && last == CTRL) {
				if (pre_run != 8) bad_structure++;
				in_island = true; run = 0;
			}
			else if (in_island && run > 0) {
				if (run % 32) bad_structure++;
				in_island = false;
			}
			pre_run = 0; last = DGUARD; return;
		}
		if (terc && in_island) {
			int c = run % 32;
			if (c == 0) { hdr = 0; for (int k = 0; k < 4; k++) sub[k] = 0; }
			int d0 = terc4[q0], d1 = terc4[q1], d2 = terc4[q2];
			hdr |= (uint32_t)((d0 >> 2) & 1) << c;
			for (int k = 0; k < 4; k++) {
				sub[k] |= (uint64_t)((d1 >> k) & 1) << (2 * c);
				sub[k] |= (uint64_t)((d2 >> k) & 1) << (2 * c + 1);
			}
			if (c == 31) finish_packet();
			run++; last = TERC; return;
		}
		if (vguard) { last = VGUARD; pre_run = 0; return; }
		// video period
		if (de_hist[3]) {
			video_pixels++;
			uint32_t got = (tmds_decode(q2) << 16) | (tmds_decode(q1) << 8) | tmds_decode(q0);
			// the first frame after reset is ignored (the transmitter is still learning the timing)
			if (got != rgb_hist[3] && video_pixels > 600000) { if (!video_mismatch) first_mm = video_pixels; last_mm = video_pixels; video_mismatch++;
				if (video_mismatch < 10) printf("[tb] mismatch at line %d col %d: got %06X expected %06X\n", vline, vcol, got, rgb_hist[3]); }
		}
		last = VIDEO; pre_run = 0;
	}
} hdmi;

static uint16_t peek(uint32_t byte_addr) { top->peek_addr = byte_addr >> 1; top->eval(); return top->peek_data; }

int main(int argc, char **argv)
{
	Verilated::commandArgs(argc, argv);
	if (argc < 2) { fprintf(stderr, "usage: Vtb sd.img [max_ms] [aga]\n"); return 2; }
	sd.img = fopen(argv[1], "r+b");
	if (!sd.img) { perror(argv[1]); return 2; }
	double max_ms = argc > 2 ? atof(argv[2]) : 3000;

	top = new Vtb;
	top->reset = 1; top->clk_sys = 0; top->clk_114 = 0; top->sd_miso = 1;
	top->eval();

	uint64_t sys_cycles = 0, pcm_count = 0;
	top->aud_test = 1;
	const uint64_t limit = (uint64_t)(max_ms * 28375.0);
	int last_ms = -1; bool ram_ok = false, flop_done = false;
	int frames_at_pass = -1;

	while (sys_cycles < limit) {
		// one clk_sys period = 4 clk_114 periods, rising edges aligned
		for (int ph = 0; ph < 8; ph++) {
			top->clk_114 = !(ph & 1);
			top->clk_sys = (ph < 4);
			top->eval();
			t114 += (ph & 1) ? 0 : 1;
		}
		sys_cycles++;
		if (sys_cycles == 64) top->reset = 0;
		sd.tick(); uart.tick(); video.tick();
		hdmi.tick(top->tmds0, top->tmds1, top->tmds2, top->osd_rgb, top->osd_de, top->osd_vs);
		if (top->pcm_ce) {                          // 48 kHz test tone: sawtooth on the left channel
			pcm_count++;
			top->aud_l_in = (uint16_t)(pcm_count * 1000);
			top->aud_r_in = (uint16_t)(-(int)pcm_count * 1000);
		}

		int ms = (int)(sys_cycles / 28375);
		if (ms != last_ms && (ms % 50) == 0) {
			last_ms = ms;
			uint16_t r0 = peek(0x100), r1 = peek(0x104), hb = peek(0x102), r2 = peek(0x106);
			printf("[tb] %5d ms  sd reads %llu  $100=%04X $102=%04X $104=%04X $106=%04X  frames %d  hdmi packets %llu\n",
			       ms, (unsigned long long)sd.reads, r0, hb, r1, r2, video.frames, (unsigned long long)hdmi.packets);
			fflush(stdout);
			if (r0 == 0x600D) ram_ok = true;
			if (r0 == 0xBAD1 || r0 == 0xBAD2) break;
			if (r1 == 0xBAD3 || r2 == 0x1DE0 || r2 == 0xBAD4) { flop_done = true; if (frames_at_pass < 0) frames_at_pass = video.frames; }
			if (flop_done && video.frames >= frames_at_pass + 2) break;
			if (getenv("TB_FRAMES") && (ms % 250) == 0) {
				char fn[64]; snprintf(fn, sizeof(fn), "frame_%05d.ppm", ms); video.save(fn);
				printf("[tb] %d ms centre #%06X\n", ms, video.centre());
			}
		}
	}

	video.save("frame.ppm");
	uint16_t r0 = peek(0x100), r1 = peek(0x104), r2 = peek(0x106);
	uint32_t hdword = (peek(0x110) << 16) | peek(0x112);
	uint32_t info = (peek(0x108) << 16) | peek(0x10A), data = (peek(0x10C) << 16) | peek(0x10E);
	uint32_t c = video.centre();
	printf("[tb] result: RAM %s, floppy %s (info %08X data %08X), frame %dx%d centre #%06X\n",
	       r0 == 0x600D ? "PASS" : (r0 == 0xBAD1 ? "FAIL(chip)" : r0 == 0xBAD2 ? "FAIL(slow)" : "no result"),
	       r1 == 0x0F0F ? "PASS" : (r1 == 0xBAD3 ? "FAIL" : "no result"), info, data, video.w, video.h, c);
	printf("[tb] hard disk %s (first long %08X)\n", r2 == 0x1DE0 ? "PASS" : r2 == 0xBAD4 ? "FAIL" : "no result", hdword);

	if (getenv("TB_DUMP")) {
		for (uint32_t a : {0x000000u, 0x200000u, 0x280000u, 0x300000u})
			printf("[tb] sram byte %06X: %04X %04X %04X %04X\n", a, peek(a), peek(a+2), peek(a+4), peek(a+6));
	}
	if (getenv("TB_DUMP")) {
		int bad = 0;
		for (int i = 0; i < 128; i++) {
			uint32_t v = (peek(0x20000 + i*4) << 16) | peek(0x20002 + i*4), e = 0xD0005000u | (i*4);
			if (v != e && bad++ < 12) printf("[tb] sector long %3d: %08X (want %08X)\n", i, v, e);
		}
		printf("[tb] sector: %d bad longs\n", bad);
	}
	bool aga = argc > 3 && !strcmp(argv[3], "aga");
	uint32_t top1 = (peek(0x118) << 16) | peek(0x11A), top0 = (peek(0x11C) << 16) | peek(0x11E);
	bool chip2m = top1 == 0x2BADCAFE && top0 != 0x2BADCAFE;
	printf("[tb] chip RAM: %s (expected %s)\n", chip2m ? "2 MB" : "1 MB (mirrored)", aga ? "2 MB" : "1 MB");
	printf("[tb] 4-word chip reads checked: %u, mismatches %u\n", top->chk48_cnt, top->chk48_err);
	bool mem_ok = chip2m == aga && top->chk48_cnt > 1000 && top->chk48_err == 0;
	printf("[tb] memory map %s\n", mem_ok ? "PASS" : "FAIL");

	// HDMI checks
	int saw_ok = 1, nsamp = (int)hdmi.left.size();
	for (int i = 1; i < nsamp; i++) if ((int16_t)(hdmi.left[i] - hdmi.left[i-1]) != 1000) { saw_ok = 0; break; }
	double secs = sys_cycles / 28375000.0;
	printf("[tb] hdmi: %llu packets, ECC errors %llu, structure errors %llu; ACR %llu (N=%u CTS=%u), audio %llu, AVI %llu, audio IF %llu, SPD %llu\n",
	       (unsigned long long)hdmi.packets, (unsigned long long)hdmi.bad_ecc, (unsigned long long)hdmi.bad_structure,
	       (unsigned long long)hdmi.types[1], hdmi.acr_n, hdmi.acr_cts, (unsigned long long)hdmi.types[2],
	       (unsigned long long)hdmi.types[0x82], (unsigned long long)hdmi.types[0x84], (unsigned long long)hdmi.types[0x83]);
	printf("[tb] hdmi: %d samples decoded (%.0f/s, pcm_ce %llu), sawtooth %s; video %llu pixels, %llu mismatches\n",
	       nsamp, nsamp / secs, (unsigned long long)pcm_count, saw_ok && nsamp > 1000 ? "intact" : "BROKEN",
	       (unsigned long long)hdmi.video_pixels, (unsigned long long)hdmi.video_mismatch);
	bool hdmi_ok = hdmi.bad_ecc == 0 && hdmi.bad_structure == 0 && hdmi.acr_n == 6144 &&
	               hdmi.acr_cts >= 28370 && hdmi.acr_cts <= 28380 && saw_ok && nsamp > 1000 && hdmi.video_mismatch == 0;
	if (hdmi.video_mismatch) printf("[tb] hdmi: video mismatches between pixel %llu and %llu\n", (unsigned long long)hdmi.first_mm, (unsigned long long)hdmi.last_mm);
	printf("[tb] HDMI audio %s\n", hdmi_ok ? "PASS" : "FAIL");
	top->final();
	delete top;
	return (r0 == 0x600D && r1 == 0x0F0F && r2 == 0x1DE0 && hdmi_ok && mem_ok) ? 0 : 1;
}
