#ifndef OSD_H
#define OSD_H

#define OSD_LINES 16
#define OSD_COLS  32

void osd_clear(void);
void osd_print(int line, const char *s, int invert);
void osd_update(void);
void osd_show(int on);
int  osd_visible(void);

#endif
