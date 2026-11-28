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

static uint16_t peek(uint32_t byte_addr) { top->peek_addr = byte_addr >> 1; top->eval(); return top->peek_data; }

int main(int argc, char **argv)
{
	Verilated::commandArgs(argc, argv);
	if (argc < 2) { fprintf(stderr, "usage: Vtb sd.img [max_ms]\n"); return 2; }
	sd.img = fopen(argv[1], "r+b");
	if (!sd.img) { perror(argv[1]); return 2; }
	double max_ms = argc > 2 ? atof(argv[2]) : 3000;

	top = new Vtb;
	top->reset = 1; top->clk_sys = 0; top->clk_114 = 0; top->sd_miso = 1;
	top->eval();

	uint64_t sys_cycles = 0;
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

		int ms = (int)(sys_cycles / 28375);
		if (ms != last_ms && (ms % 50) == 0) {
			last_ms = ms;
			uint16_t r0 = peek(0x100), r1 = peek(0x104), hb = peek(0x102);
			printf("[tb] %5d ms  sd reads %llu  $100=%04X $102=%04X $104=%04X  frames %d\n",
			       ms, (unsigned long long)sd.reads, r0, hb, r1, video.frames);
			fflush(stdout);
			if (r0 == 0x600D) ram_ok = true;
			if (r0 == 0xBAD1 || r0 == 0xBAD2) break;
			if (r1 == 0x0F0F || r1 == 0xBAD3) { flop_done = true; if (frames_at_pass < 0) frames_at_pass = video.frames; }
			if (flop_done && video.frames >= frames_at_pass + 2) break;
		}
	}

	video.save("frame.ppm");
	uint16_t r0 = peek(0x100), r1 = peek(0x104);
	uint32_t info = (peek(0x108) << 16) | peek(0x10A), data = (peek(0x10C) << 16) | peek(0x10E);
	uint32_t c = video.centre();
	printf("[tb] result: RAM %s, floppy %s (info %08X data %08X), frame %dx%d centre #%06X\n",
	       r0 == 0x600D ? "PASS" : (r0 == 0xBAD1 ? "FAIL(chip)" : r0 == 0xBAD2 ? "FAIL(slow)" : "no result"),
	       r1 == 0x0F0F ? "PASS" : (r1 == 0xBAD3 ? "FAIL" : "no result"), info, data, video.w, video.h, c);
	delete top;
	return (r0 == 0x600D && r1 == 0x0F0F) ? 0 : 1;
}
