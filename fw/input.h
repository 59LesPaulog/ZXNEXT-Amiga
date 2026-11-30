#ifndef INPUT_H
#define INPUT_H

enum { MK_UP = 0x100, MK_DOWN, MK_LEFT, MK_RIGHT, MK_ENTER, MK_ESC, MK_BACK };

#define MISC_RGB15K      0x02
#define MISC_KICK1MB     0x08
#define MISC_DVI         0x04
#define MISC_CD32        0x10
#define MISC_REBOOT_NEXT 0x80

void input_init(void);
void input_poll(void);
void input_release_all(void);
int  input_menu_key(void);
int  input_take_menu_toggle(void);
int  input_take_reset(void);

#endif
