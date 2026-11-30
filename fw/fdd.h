#ifndef FDD_H
#define FDD_H

#include "fatfs/ff.h"

#define CMD_RDTRK 0x01
#define CMD_WRTRK 0x02

#define DSK_INSERTED 0x01
#define DSK_WRITABLE 0x10

#define MAX_TRACKS (83*2)

typedef struct
{
	FIL           file;
	unsigned char status;
	unsigned char tracks;
	unsigned char sector_offset;
	unsigned char track;
	unsigned char track_prev;
	char          name[PATH_LEN];
} adfTYPE;

extern unsigned char drives;
extern adfTYPE df[4];

void UpdateDriveStatus(void);
void HandleFDD(unsigned char c1, unsigned char c2);
int  InsertFloppy(adfTYPE *drive, const char *path);
void EjectFloppy(adfTYPE *drive);

#endif
