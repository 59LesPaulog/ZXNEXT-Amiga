#ifndef IDE_H
#define IDE_H

#include <stdint.h>
#include "fatfs/ff.h"

// units 0/1 = primary master/slave, 2/3 = secondary master/slave
int  ide_open(int unit, const char *path);   // path NULL/"" = no disk
int  ide_present(int unit);
void ide_stats(uint32_t *cmds, uint32_t *errs, uint8_t *cmd, uint32_t *lba);   // served, failed, last failure
const char *ide_name(int unit);
void ide_log_save(void);   // /amiga/idelog.txt: the last IDE events
void ide_poll(void);
uint16_t ide_check(void);

#endif
