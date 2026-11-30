// AmigaNext: CD32 CD drive (Akiko host side)
#ifndef CD32_H
#define CD32_H

void cd32_init(void);                 // CD32 mode switched on (or the Amiga reset by the menu)
void cd32_set_cd(const char *path);   // image chosen in the menu (0 or "" = none)
void cd32_poll(void);                 // main loop
void cd32_menu_opened(void);          // a good moment to write the save memory

#endif
