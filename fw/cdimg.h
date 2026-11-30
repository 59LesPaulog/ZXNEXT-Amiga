// AmigaNext: CD images (.cue/.bin, .iso) on the SD card, for CD32
#ifndef CDIMG_H
#define CDIMG_H

#include <stdint.h>

#define CD_MAX_TRACKS 100

typedef struct {
	uint32_t start;        // LBA of index 01
	uint32_t length;       // sectors
	uint32_t skip;         // byte offset of the track's first sector in its file
	uint16_t ssize;        // bytes per sector in the file: 2352, 2048 or 2336
	uint8_t  attr;         // 0x40 = data
	uint8_t  number;
	uint8_t  file;         // index into the image's file list
} cd_track_t;

// tracks 0..cd_track_cnt-2 are real tracks, the last entry is the lead-out
extern int        cd_track_cnt;
extern cd_track_t cd_track[CD_MAX_TRACKS + 1];

int  cd_open(const char *path);     // .cue or .iso; 1 = mounted
void cd_close(void);
int  cd_mounted(void);

// 2352-byte raw sector (data sectors get a sync/header for 2048-byte images); 0 = ok
int  cd_read_raw(uint32_t lba, uint8_t *buf);
// raw bytes of track ti at lba (audio), 1 = ok
int  cd_read_track_raw(int ti, uint32_t lba, uint8_t *buf, int len);

#endif
