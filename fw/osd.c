// AmigaNext on-screen display, drawn into MiSTer's osd.v
// 16 lines x 32 characters (256 x 128 pixels).  Protocol as Main_MiSTer:
// 0x20|line followed by 256 column bytes writes a line; 0x41/0x40 shows/hides.
#include "lib.h"
#include "spi.h"
#include "osd.h"
#include "font.h"

#define OSD_CMD_WRITE   0x20
#define OSD_CMD_ENABLE  0x41
#define OSD_CMD_DISABLE 0x40

static uint8_t osdbuf[OSD_LINES * 256];
static uint32_t dirty;
static int visible;

void osd_clear(void)
{
	memset(osdbuf, 0, sizeof(osdbuf));
	dirty = 0xFFFF;
}

void osd_print(int line, const char *s, int invert)
{
	if (line < 0 || line >= OSD_LINES) return;
	uint8_t *p = osdbuf + line * 256;
	uint8_t x = invert ? 0xFF : 0;
	int i = 0;
	for (; *s && i < OSD_COLS; s++, i++) {
		const unsigned char *g = charfont[(uint8_t)*s & 0x7F];
		for (int c = 0; c < 8; c++) *p++ = g[c] ^ x;
	}
	for (; i < OSD_COLS; i++) for (int c = 0; c < 8; c++) *p++ = x;
	dirty |= 1u << line;
}

void osd_update(void)
{
	for (int l = 0; l < OSD_LINES; l++) {
		if (!(dirty & (1u << l))) continue;
		EnableOsd();
		spi8(OSD_CMD_WRITE | l);
		const uint8_t *p = osdbuf + l * 256;
		for (int i = 0; i < 256; i++) spi8(p[i]);
		DisableOsd();
	}
	dirty = 0;
}

void osd_show(int on)
{
	visible = on;
	spi_osd_cmd(on ? OSD_CMD_ENABLE : OSD_CMD_DISABLE);
}

int osd_visible(void) { return visible; }
