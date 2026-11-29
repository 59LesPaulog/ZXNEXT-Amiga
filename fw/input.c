// AmigaNext input: PS/2 keyboard and mouse, Next membrane keyboard, buttons.
// Key presses become Amiga raw key codes (bit 7 = release) sent to the
// Minimig keyboard controller, or menu keys while the OSD is open.
#include "lib.h"
#include "hw.h"
#include "input.h"
#include "osd.h"

// ------------------------------------------------------------ Amiga side
static uint8_t amiga_down[16];          // bitmap of keys currently held

static void amiga_key(uint8_t code, int down)
{
	uint8_t bit = 1u << (code & 7), *b = &amiga_down[(code >> 3) & 15];
	if (down) { if (*b & bit) return; *b |= bit; }
	else      { if (!(*b & bit)) return; *b &= ~bit; }
	AMIGA_KBD = (2u << 8) | (code & 0x7F) | (down ? 0 : 0x80);
}

void input_release_all(void)
{
	for (int c = 0; c < 128; c++) if (amiga_down[c >> 3] & (1u << (c & 7))) amiga_key(c, 0);
}

// ------------------------------------------------------------ menu key queue
static uint16_t mq[16];
static uint8_t mq_r, mq_w;

static void menu_push(uint16_t k) { uint8_t n = (mq_w + 1) & 15; if (n != mq_r) { mq[mq_w] = k; mq_w = n; } }
int input_menu_key(void) { if (mq_r == mq_w) return 0; int k = mq[mq_r]; mq_r = (mq_r + 1) & 15; return k; }

static int hotkey_menu;        // set when the menu should toggle
static int hotkey_reset;
int input_take_menu_toggle(void) { int r = hotkey_menu; hotkey_menu = 0; return r; }
int input_take_reset(void)       { int r = hotkey_reset; hotkey_reset = 0; return r; }

// Amiga raw code -> menu key (US layout characters for typing names)
static const char amiga_chr[0x40] = {
	'`','1','2','3','4','5','6','7','8','9','0','-','=','\\',0,'0',
	'q','w','e','r','t','y','u','i','o','p','[',']',0,'1','2','3',
	'a','s','d','f','g','h','j','k','l',';','\'',0,0,'4','5','6',
	'<','z','x','c','v','b','n','m',',','.','/',0,'.','7','8','9',
};

static void key_event(uint8_t amiga, int down)
{
	if (osd_visible()) {
		if (!down) return;
		switch (amiga) {
		case 0x4C: menu_push(MK_UP); break;
		case 0x4D: menu_push(MK_DOWN); break;
		case 0x4F: menu_push(MK_LEFT); break;
		case 0x4E: menu_push(MK_RIGHT); break;
		case 0x44: case 0x43: case 0x40: menu_push(MK_ENTER); break;
		case 0x45: menu_push(MK_ESC); break;
		case 0x41: case 0x46: menu_push(MK_BACK); break;
		default: if (amiga < 0x40 && amiga_chr[amiga]) menu_push((uint8_t)amiga_chr[amiga]); break;
		}
		return;
	}
	amiga_key(amiga, down);
}

// ------------------------------------------------------------ PS/2 keyboard
// set 2 make code -> Amiga raw code (0xFF = unmapped)
static const uint8_t ps2_map[0x84] = {
	[0x00 ... 0x83] = 0xFF,
	[0x0E]=0x00, [0x16]=0x01, [0x1E]=0x02, [0x26]=0x03, [0x25]=0x04, [0x2E]=0x05, [0x36]=0x06,
	[0x3D]=0x07, [0x3E]=0x08, [0x46]=0x09, [0x45]=0x0A, [0x4E]=0x0B, [0x55]=0x0C, [0x5D]=0x0D,
	[0x66]=0x41, [0x0D]=0x42,
	[0x15]=0x10, [0x1D]=0x11, [0x24]=0x12, [0x2D]=0x13, [0x2C]=0x14, [0x35]=0x15, [0x3C]=0x16,
	[0x43]=0x17, [0x44]=0x18, [0x4D]=0x19, [0x54]=0x1A, [0x5B]=0x1B, [0x5A]=0x44,
	[0x58]=0x62,
	[0x1C]=0x20, [0x1B]=0x21, [0x23]=0x22, [0x2B]=0x23, [0x34]=0x24, [0x33]=0x25, [0x3B]=0x26,
	[0x42]=0x27, [0x4B]=0x28, [0x4C]=0x29, [0x52]=0x2A,
	[0x12]=0x60, [0x61]=0x30, [0x1A]=0x31, [0x22]=0x32, [0x21]=0x33, [0x2A]=0x34, [0x32]=0x35,
	[0x31]=0x36, [0x3A]=0x37, [0x41]=0x38, [0x49]=0x39, [0x4A]=0x3A, [0x59]=0x61,
	[0x14]=0x63, [0x11]=0x64, [0x29]=0x40, [0x76]=0x45,
	[0x05]=0x50, [0x06]=0x51, [0x04]=0x52, [0x0C]=0x53, [0x03]=0x54, [0x0B]=0x55, [0x83]=0x56,
	[0x0A]=0x57, [0x01]=0x58, [0x09]=0x59, [0x78]=0x5F,           // F11 = Help
	[0x70]=0x0F, [0x69]=0x1D, [0x72]=0x1E, [0x7A]=0x1F, [0x6B]=0x2D, [0x73]=0x2E, [0x74]=0x2F,
	[0x6C]=0x3D, [0x75]=0x3E, [0x7D]=0x3F, [0x71]=0x3C, [0x79]=0x5E, [0x7B]=0x4A, [0x7C]=0x5D,
	[0x77]=0x5A, [0x7E]=0x5B,
};

static uint8_t ps2_e0_map(uint8_t c)
{
	switch (c) {
	case 0x75: return 0x4C; case 0x72: return 0x4D; case 0x74: return 0x4E; case 0x6B: return 0x4F;
	case 0x71: return 0x46; case 0x5A: return 0x43; case 0x4A: return 0x5C;
	case 0x14: return 0x63; case 0x11: return 0x65;
	case 0x1F: return 0x66; case 0x27: return 0x67; case 0x2F: return 0x67;
	case 0x70: return 0x5F;                                        // Insert = Help
	}
	return 0xFF;
}

static int ps2_e0, ps2_f0, caps_on;

static void ps2_kbd_byte(uint8_t b)
{
	if (b == 0xE0) { ps2_e0 = 1; return; }
	if (b == 0xF0) { ps2_f0 = 1; return; }
	if (b == 0xE1 || b == 0xAA || b == 0xFA || b == 0xEE) { ps2_e0 = ps2_f0 = 0; return; }
	int down = !ps2_f0, ext = ps2_e0;
	uint8_t a = ext ? ps2_e0_map(b) : (b < sizeof(ps2_map) ? ps2_map[b] : 0xFF);
	ps2_e0 = ps2_f0 = 0;

	if (!ext && b == 0x07) { if (down) hotkey_menu = 1; return; }       // F12: menu
	if (a == 0xFF) return;
	if (a == 0x62 && !osd_visible()) {                                 // Caps Lock toggles
		if (down) { caps_on = !caps_on; amiga_key(0x62, caps_on); }
		return;
	}
	key_event(a, down);
}

// ------------------------------------------------------------ PS/2 mouse
// host -> device byte, bit-banged on the open-drain lines of channel 1
static int ps2_mouse_send(uint8_t v)
{
	uint32_t t;
	PS2_LINES = 0x2;                      // clock low (inhibit)
	delay_ms(1);
	PS2_LINES = 0xA;                      // data low (start bit), clock low
	PS2_LINES = 0x8;                      // release clock, keep data low
	int par = 1;
	for (int i = 0; i < 10; i++) {
		int bit = (i < 8) ? (v >> i) & 1 : (i == 8) ? par : 1;
		if (i < 8) par ^= bit;
		t = millis();
		while (PS2_LINES & 0x2) if (millis() - t > 20) goto fail;    // wait clock low
		PS2_LINES = bit ? 0x0 : 0x8;
		t = millis();
		while (!(PS2_LINES & 0x2)) if (millis() - t > 20) goto fail; // wait clock high
	}
	PS2_LINES = 0x0;
	t = millis();
	while (PS2_LINES & 0x8) if (millis() - t > 20) goto fail;        // device ack (data low)
	return 1;
fail:
	PS2_LINES = 0x0;
	return 0;
}

static int mouse_ok, mpkt_n;
static uint8_t mpkt[3];

static void mouse_init(void)
{
	while (PS2_MOUSE & 0x100) ;           // flush
	if (!ps2_mouse_send(0xFF)) return;    // reset
	delay_ms(600);
	while (PS2_MOUSE & 0x100) ;
	if (!ps2_mouse_send(0xF4)) return;    // enable streaming
	delay_ms(20);
	while (PS2_MOUSE & 0x100) ;
	mouse_ok = 1;
	printf_("ps2: mouse enabled\n");
}

static void ps2_mouse_byte(uint8_t b)
{
	if (mpkt_n == 0 && !(b & 0x08)) return;   // resync on the always-1 bit
	mpkt[mpkt_n++] = b;
	if (mpkt_n < 3) return;
	mpkt_n = 0;
	int dx = mpkt[1] - ((mpkt[0] & 0x10) ? 256 : 0);
	int dy = mpkt[2] - ((mpkt[0] & 0x20) ? 256 : 0);
	dy = -dy;
	if (dx > 127) dx = 127; if (dx < -127) dx = -127;
	if (dy > 127) dy = 127; if (dy < -127) dy = -127;
	if (osd_visible()) return;
	if (dx) AMIGA_KBD = (0u << 8) | (uint8_t)dx;
	if (dy) AMIGA_KBD = (1u << 8) | (uint8_t)dy;
	AMIGA_MBTN = (mpkt[0] & 1) | ((mpkt[0] & 2)) | ((mpkt[0] & 4));
}

// ------------------------------------------------------------ Next membrane
// bit = row*7 + col.  Rows/columns as on the Next:
//   row0 CS Z X C V | UP EXTEND   (col 6, col 5)
//   row1 A S D F G  | GRAPH CAPSLOCK
//   row2 Q W E R T  | INV TRUE
//   row3 1 2 3 4 5  | EDIT BREAK
//   row4 0 9 8 7 6  | " ;
//   row5 P O I U Y  | . ,
//   row6 EN L K J H | RIGHT DELETE
//   row7 SP SS M N B| DOWN LEFT
#define K(r,c) ((r)*7+(c))
static const uint8_t memb_map[56] = {
	[K(0,0)]=0x60, [K(0,1)]=0x31, [K(0,2)]=0x32, [K(0,3)]=0x33, [K(0,4)]=0x34, [K(0,5)]=0xFF, [K(0,6)]=0x4C,
	[K(1,0)]=0x20, [K(1,1)]=0x21, [K(1,2)]=0x22, [K(1,3)]=0x23, [K(1,4)]=0x24, [K(1,5)]=0x62, [K(1,6)]=0x64,
	[K(2,0)]=0x10, [K(2,1)]=0x11, [K(2,2)]=0x12, [K(2,3)]=0x13, [K(2,4)]=0x14, [K(2,5)]=0x66, [K(2,6)]=0x67,
	[K(3,0)]=0x01, [K(3,1)]=0x02, [K(3,2)]=0x03, [K(3,3)]=0x04, [K(3,4)]=0x05, [K(3,5)]=0x45, [K(3,6)]=0x5F,
	[K(4,0)]=0x0A, [K(4,1)]=0x09, [K(4,2)]=0x08, [K(4,3)]=0x07, [K(4,4)]=0x06, [K(4,5)]=0x29, [K(4,6)]=0x2A,
	[K(5,0)]=0x19, [K(5,1)]=0x18, [K(5,2)]=0x17, [K(5,3)]=0x16, [K(5,4)]=0x15, [K(5,5)]=0x38, [K(5,6)]=0x39,
	[K(6,0)]=0x44, [K(6,1)]=0x28, [K(6,2)]=0x27, [K(6,3)]=0x26, [K(6,4)]=0x25, [K(6,5)]=0x41, [K(6,6)]=0x4E,
	[K(7,0)]=0x40, [K(7,1)]=0x63, [K(7,2)]=0x37, [K(7,3)]=0x36, [K(7,4)]=0x35, [K(7,5)]=0x4F, [K(7,6)]=0x4D,
};
// EXTEND + 1..0 = F1..F10, EXTEND + Enter = menu
static const uint8_t memb_ext_digit[10] = { 0x50,0x51,0x52,0x53,0x54,0x55,0x56,0x57,0x58,0x59 };

static uint64_t memb_prev;
static uint8_t memb_sent[56];          // the code sent for each key while held

static void membrane_poll(void)
{
	uint64_t m = KEYB_LO | ((uint64_t)KEYB_HI << 32);
	// a floating or misread matrix shows lots of keys at once; never pass
	// that on (it could hold Ctrl + both Amiga keys = keyboard reset)
	int n = 0;
	for (uint64_t t = m; t; t &= t - 1) n++;
	if (n > 8) m = 0;
	uint64_t ch = m ^ memb_prev;
	if (!ch) return;
	int extend = (m >> K(0,5)) & 1;
	for (int i = 0; i < 56; i++) {
		if (!((ch >> i) & 1) || i == K(0,5)) continue;
		int down = (m >> i) & 1;
		if (down) {
			uint8_t a = memb_map[i];
			if (extend) {
				if (i == K(6,0)) { hotkey_menu = 1; memb_sent[i] = 0xFF; continue; }
				int digit = -1;
				if (i >= K(3,0) && i <= K(3,4)) digit = i - K(3,0);          // 1..5
				if (i >= K(4,0) && i <= K(4,4)) digit = 9 - (i - K(4,0));    // 0,9,8,7,6
				if (digit >= 0) a = memb_ext_digit[digit];
			}
			memb_sent[i] = a;
			if (a != 0xFF) key_event(a, 1);
		}
		else if (memb_sent[i] != 0xFF) {
			key_event(memb_sent[i], 0);
			memb_sent[i] = 0xFF;
		}
	}
	memb_prev = m;
}

// ------------------------------------------------------------ buttons
static uint32_t btn_prev, reset_t0;

static void buttons_poll(void)
{
	uint32_t b = INPUTS & (BTN_DRIVE | BTN_NMI | BTN_RESET);
	uint32_t pressed = b & ~btn_prev;
	if (pressed & BTN_DRIVE) hotkey_menu = 1;
	if (pressed & BTN_NMI)   hotkey_reset = 1;
	if (pressed & BTN_RESET) reset_t0 = millis();
	if ((b & BTN_RESET) && millis() - reset_t0 > 2000) MISC = MISC_REBOOT_NEXT;   // back to NextZXOS
	if ((btn_prev & BTN_RESET) && !(b & BTN_RESET)) hotkey_reset = 1;
	btn_prev = b;
}

// ------------------------------------------------------------ public
void input_init(void)
{
	memset(memb_sent, 0xFF, sizeof(memb_sent));
	memb_prev = 0;
	mouse_init();
}

void input_poll(void)
{
	uint32_t v;
	while ((v = PS2_KBD) & 0x100) ps2_kbd_byte((uint8_t)v);
	while ((v = PS2_MOUSE) & 0x100) ps2_mouse_byte((uint8_t)v);
	membrane_poll();
	buttons_poll();
}
