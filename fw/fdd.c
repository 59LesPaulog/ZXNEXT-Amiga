/*
AmigaNext floppy emulation: ADF images on the SD card.

Ported from Main_MiSTer support/minimig/minimig_fdd.cpp (2024) with the
file layer changed to FatFs.  Original copyright:

Copyright 2005, 2006, 2007 Dennis van Weeren
Copyright 2008, 2009 Jakub Bednarski

This file is part of Minimig

Minimig is free software; you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation; either version 3 of the License, or
(at your option) any later version.

Minimig is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.
*/

#include "lib.h"
#include "spi.h"
#include "fdd.h"

unsigned char drives = 0;
adfTYPE df[4];

static uint8_t sector_buffer[512];
static unsigned char Error;

#define TRACK_SIZE 12668
#define HEADER_SIZE 0x40
#define DATA_SIZE 0x400
#define SECTOR_SIZE (HEADER_SIZE + DATA_SIZE)
#define SECTOR_COUNT 11
#define LAST_SECTOR (SECTOR_COUNT - 1)
#define GAP_SIZE (TRACK_SIZE - SECTOR_COUNT * SECTOR_SIZE)

#define B2W(a,b) (((((uint16_t)(a))<<8) & 0xFF00) | ((uint16_t)(b) & 0x00FF))

static int seek_lba(adfTYPE *d, uint32_t lba) { return f_lseek(&d->file, lba * 512) == FR_OK; }
static int read_sec(adfTYPE *d, uint8_t *b)  { UINT n; return f_read(&d->file, b, 512, &n) == FR_OK && n == 512; }
static int write_sec(adfTYPE *d, uint8_t *b) { UINT n; int ok = f_write(&d->file, b, 512, &n) == FR_OK && n == 512; f_sync(&d->file); return ok; }

// sends the sector buffer to the FPGA as an Amiga MFM sector (clock bits
// are not inserted; the Amiga strips them anyway)
static void SendSector(unsigned char *pData, unsigned char sector, unsigned char track, unsigned char dsksynch, unsigned char dsksyncl)
{
	unsigned char checksum[4];
	unsigned short i;
	unsigned char x, y;
	unsigned char *p;

	spi_w(0xAAAA);
	spi_w(0xAAAA);

	spi_w(B2W(dsksynch, dsksyncl));
	spi_w(B2W(dsksynch, dsksyncl));

	// odd bits of header
	x = 0x55;
	checksum[0] = x;
	y = (track >> 1) & 0x55;
	checksum[1] = y;
	spi_w(B2W(x, y));

	x = (sector >> 1) & 0x55;
	checksum[2] = x;
	y = ((11 - sector) >> 1) & 0x55;
	checksum[3] = y;
	spi_w(B2W(x, y));

	// even bits of header
	x = 0x55;
	checksum[0] ^= x;
	y = track & 0x55;
	checksum[1] ^= y;
	spi_w(B2W(x, y));

	x = sector & 0x55;
	checksum[2] ^= x;
	y = (11 - sector) & 0x55;
	checksum[3] ^= y;
	spi_w(B2W(x, y));

	// sector label and reserved area
	i = 0x10;
	while (i--) spi_w(0xAAAA);

	// header checksum
	spi_w(0xAAAA);
	spi_w(0xAAAA);
	spi_w(B2W(checksum[0] | 0xAA, checksum[1] | 0xAA));
	spi_w(B2W(checksum[2] | 0xAA, checksum[3] | 0xAA));

	// data checksum
	checksum[0] = checksum[1] = checksum[2] = checksum[3] = 0;
	p = pData;
	i = DATA_SIZE / 2 / 4;
	while (i--) {
		x = *p++; checksum[0] ^= x ^ x >> 1;
		x = *p++; checksum[1] ^= x ^ x >> 1;
		x = *p++; checksum[2] ^= x ^ x >> 1;
		x = *p++; checksum[3] ^= x ^ x >> 1;
	}

	spi_w(0xAAAA);
	spi_w(0xAAAA);
	spi_w(B2W(checksum[0] | 0xAA, checksum[1] | 0xAA));
	spi_w(B2W(checksum[2] | 0xAA, checksum[3] | 0xAA));

	// odd bits of data field
	i = DATA_SIZE / 4;
	p = pData;
	while (i--) {
		x = (*p++ >> 1) | 0xAA;
		y = (*p++ >> 1) | 0xAA;
		spi_w(B2W(x, y));
	}

	// even bits of data field
	i = DATA_SIZE / 4;
	p = pData;
	while (i--) {
		x = *p++ | 0xAA;
		y = *p++ | 0xAA;
		spi_w(B2W(x, y));
	}
}

static void SendGap(void)
{
	unsigned short i = GAP_SIZE / 2;
	while (i--) spi_w(0xAAAA);
}

static void ReadTrack(adfTYPE *drive)
{
	unsigned char sector, status, track;
	unsigned short dsksync;
	uint16_t tmp;
	unsigned long lba;

	if (drive->track >= drive->tracks) drive->track = drive->tracks - 1;

	if (drive->track != drive->track_prev) {
		drive->track_prev = drive->track;
		sector = 0;
		drive->sector_offset = sector;
		lba = drive->track * SECTOR_COUNT;
	}
	else {
		sector = drive->sector_offset;
		lba = (drive->track * SECTOR_COUNT) + sector;
	}

	if (!seek_lba(drive, lba)) return;

	EnableFpga();
	tmp = spi_w(0);
	status = (uint8_t)(tmp >> 8);
	track = (uint8_t)tmp;
	dsksync = spi_w(0);
	spi_w(0);
	DisableFpga();

	if (track >= drive->tracks) track = drive->tracks - 1;

	while (1) {
		read_sec(drive, sector_buffer);

		EnableFpga();
		tmp = spi_w(0);
		status = (uint8_t)(tmp >> 8);
		track = (uint8_t)tmp;
		dsksync = spi_w(0);
		spi_w(0);

		if (track >= drive->tracks) track = drive->tracks - 1;

		// workaround for Copy Lock in Wiz'n'Liz and North&South
		if (dsksync == 0x0000 || dsksync == 0x8914 || dsksync == 0xA144) dsksync = 0x4489;

		if (track == drive->track) {
			if (status & CMD_RDTRK) {
				SendSector(sector_buffer, sector, track, (unsigned char)(dsksync >> 8), (unsigned char)dsksync);
				if (sector == LAST_SECTOR) SendGap();
			}
		}

		DisableFpga();

		if (track != drive->track) break;
		if (!(status & CMD_RDTRK)) break;

		sector++;
		if (sector >= SECTOR_COUNT) {
			sector = 0;
			lba = drive->track * SECTOR_COUNT;
			if (!seek_lba(drive, lba)) return;
		}
		drive->sector_offset = sector;
	}
}

static unsigned char FindSync(adfTYPE *drive)
{
	unsigned char c1, c2;
	unsigned short n;
	uint16_t tmp;

	while (1) {
		EnableFpga();
		tmp = spi_w(0);
		c1 = (uint8_t)(tmp >> 8);
		c2 = (uint8_t)tmp;
		if (!(c1 & CMD_WRTRK)) break;
		if (c2 != drive->track) break;
		spi_w(0);
		n = spi_w(0) & 0xBFFF;
		if (n == 0) break;
		n &= 0x3FFF;
		while (n--) {
			if (spi_w(0) == 0x4489) { DisableFpga(); return 1; }
		}
		DisableFpga();
	}
	DisableFpga();
	return 0;
}

static unsigned char GetHeader(unsigned char *pTrack, unsigned char *pSector)
{
	unsigned char c, c1, c2, c3, c4;
	unsigned char i;
	unsigned char checksum[4];
	uint16_t tmp;

	Error = 0;
	while (1) {
		EnableFpga();
		c1 = (uint8_t)(spi_w(0) >> 8);
		if (!(c1 & CMD_WRTRK)) break;
		spi_w(0);
		tmp = spi_w(0);

		if ((tmp & 0x3F00) != 0 || (tmp & 0xFF) > 24) {
			tmp = spi_w(0);
			if (tmp != 0x4489) { Error = 21; break; }

			tmp = spi_w(0);
			c = (uint8_t)(tmp >> 8); checksum[0] = c; c1 = (c & 0x55) << 1;
			c = (uint8_t)tmp;        checksum[1] = c; c2 = (c & 0x55) << 1;
			tmp = spi_w(0);
			c = (uint8_t)(tmp >> 8); checksum[2] = c; c3 = (c & 0x55) << 1;
			c = (uint8_t)tmp;        checksum[3] = c; c4 = (c & 0x55) << 1;
			tmp = spi_w(0);
			c = (uint8_t)(tmp >> 8); checksum[0] ^= c; c1 |= c & 0x55;
			c = (uint8_t)tmp;        checksum[1] ^= c; c2 |= c & 0x55;
			tmp = spi_w(0);
			c = (uint8_t)(tmp >> 8); checksum[2] ^= c; c3 |= c & 0x55;
			c = (uint8_t)tmp;        checksum[3] ^= c; c4 |= c & 0x55;

			if (c1 != 0xFF) Error = 22;
			else if (c2 > 159) Error = 23;
			else if (c3 > 10) Error = 24;
			else if (c4 > 11 || c4 == 0) Error = 25;
			if (Error) break;

			*pTrack = c2;
			*pSector = c3;

			for (i = 0; i < 8; i++) {
				tmp = spi_w(0);
				checksum[0] ^= (uint8_t)(tmp >> 8);
				checksum[1] ^= (uint8_t)tmp;
				tmp = spi_w(0);
				checksum[2] ^= (uint8_t)(tmp >> 8);
				checksum[3] ^= (uint8_t)tmp;
			}

			checksum[0] &= 0x55; checksum[1] &= 0x55; checksum[2] &= 0x55; checksum[3] &= 0x55;

			tmp = (spi_w(0) & 0x5555) << 1; c1 = (uint8_t)(tmp >> 8); c2 = (uint8_t)tmp;
			tmp = (spi_w(0) & 0x5555) << 1; c3 = (uint8_t)(tmp >> 8); c4 = (uint8_t)tmp;
			tmp = spi_w(0) & 0x5555; c1 |= (uint8_t)(tmp >> 8); c2 |= (uint8_t)tmp;
			tmp = spi_w(0) & 0x5555; c3 |= (uint8_t)(tmp >> 8); c4 |= (uint8_t)tmp;

			if (c1 != checksum[0] || c2 != checksum[1] || c3 != checksum[2] || c4 != checksum[3]) { Error = 26; break; }

			DisableFpga();
			return 1;
		}
		else if ((tmp & 0x8000) == 0) { Error = 20; break; }

		DisableFpga();
	}
	DisableFpga();
	return 0;
}

static unsigned char GetData(void)
{
	unsigned char c, c1, c2, c3, c4;
	unsigned char i;
	unsigned char *p;
	unsigned short n;
	unsigned char checksum[4];
	uint16_t tmp;

	Error = 0;
	while (1) {
		EnableFpga();
		c1 = (uint8_t)(spi_w(0) >> 8);
		if (!(c1 & CMD_WRTRK)) break;
		spi_w(0);
		tmp = spi_w(0);
		n = tmp & 0x3FFF;

		if (n >= 0x204) {
			tmp = (spi_w(0) & 0x5555) << 1; c1 = (uint8_t)(tmp >> 8); c2 = (uint8_t)tmp & 0x55;
			tmp = (spi_w(0) & 0x5555) << 1; c3 = (uint8_t)(tmp >> 8); c4 = (uint8_t)tmp;
			tmp = spi_w(0) & 0x5555; c1 |= (uint8_t)(tmp >> 8); c2 |= (uint8_t)tmp;
			tmp = spi_w(0) & 0x5555; c3 |= (uint8_t)(tmp >> 8); c4 |= (uint8_t)tmp;

			checksum[0] = checksum[1] = checksum[2] = checksum[3] = 0;

			i = 128; p = sector_buffer;
			do {
				tmp = spi_w(0);
				c = (uint8_t)(tmp >> 8); checksum[0] ^= c; *p++ = (c & 0x55) << 1;
				c = (uint8_t)tmp;        checksum[1] ^= c; *p++ = (c & 0x55) << 1;
				tmp = spi_w(0);
				c = (uint8_t)(tmp >> 8); checksum[2] ^= c; *p++ = (c & 0x55) << 1;
				c = (uint8_t)tmp;        checksum[3] ^= c; *p++ = (c & 0x55) << 1;
			} while (--i);

			i = 128; p = sector_buffer;
			do {
				tmp = spi_w(0);
				c = (uint8_t)(tmp >> 8); checksum[0] ^= c; *p++ |= c & 0x55;
				c = (uint8_t)tmp;        checksum[1] ^= c; *p++ |= c & 0x55;
				tmp = spi_w(0);
				c = (uint8_t)(tmp >> 8); checksum[2] ^= c; *p++ |= c & 0x55;
				c = (uint8_t)tmp;        checksum[3] ^= c; *p++ |= c & 0x55;
			} while (--i);

			checksum[0] &= 0x55; checksum[1] &= 0x55; checksum[2] &= 0x55; checksum[3] &= 0x55;

			if (c1 != checksum[0] || c2 != checksum[1] || c3 != checksum[2] || c4 != checksum[3]) { Error = 29; break; }

			DisableFpga();
			return 1;
		}
		else if ((tmp & 0x8000) == 0) { Error = 28; break; }

		DisableFpga();
	}
	DisableFpga();
	return 0;
}

static void WriteTrack(adfTYPE *drive)
{
	unsigned char Track, Sector;
	unsigned long lba = drive->track * SECTOR_COUNT;

	drive->track_prev = 0xFF;   // force the next read to start at sector 0

	while (FindSync(drive)) {
		if (GetHeader(&Track, &Sector)) {
			if (Track == drive->track) {
				if (!seek_lba(drive, lba + Sector)) return;
				if (GetData()) {
					if (drive->status & DSK_WRITABLE) write_sec(drive, sector_buffer);
					else Error = 30;
				}
			}
			else Error = 27;
		}
		if (Error) printf_("fdd: write error %u\n", Error);
	}
}

void UpdateDriveStatus(void)
{
	EnableFpga();
	spi_w(0x1000 | df[0].status | (df[1].status << 1) | (df[2].status << 2) | (df[3].status << 3));
	DisableFpga();
}

void HandleFDD(unsigned char c1, unsigned char c2)
{
	unsigned char sel;
	drives = (c1 >> 4) & 0x03;

	if (c1 & CMD_RDTRK) {
		sel = (c1 >> 6) & 0x03;
		df[sel].track = c2;
		if (df[sel].status & DSK_INSERTED) ReadTrack(&df[sel]);
	}
	else if (c1 & CMD_WRTRK) {
		sel = (c1 >> 6) & 0x03;
		df[sel].track = c2;
		if (df[sel].status & DSK_INSERTED) WriteTrack(&df[sel]);
	}
}

void EjectFloppy(adfTYPE *drive)
{
	if (drive->status & DSK_INSERTED) f_close(&drive->file);
	drive->status = 0;
	drive->name[0] = 0;
	UpdateDriveStatus();
}

int InsertFloppy(adfTYPE *drive, const char *path)
{
	EjectFloppy(drive);

	int writable = 1;
	if (f_open(&drive->file, path, FA_READ | FA_WRITE) != FR_OK) {
		writable = 0;
		if (f_open(&drive->file, path, FA_READ) != FR_OK) return 0;
	}
	FILINFO fi;
	if (f_stat(path, &fi) == FR_OK && (fi.fattrib & AM_RDO)) writable = 0;

	unsigned long tracks = f_size(&drive->file) / (512 * 11);
	if (tracks > MAX_TRACKS) tracks = MAX_TRACKS;
	if (tracks == 0) { f_close(&drive->file); return 0; }
	drive->tracks = (unsigned char)tracks;

	strlcpy_(drive->name, path, sizeof(drive->name));
	drive->status = DSK_INSERTED | (writable ? DSK_WRITABLE : 0);
	drive->sector_offset = 0;
	drive->track = 0;
	drive->track_prev = 0xFF;
	UpdateDriveStatus();
	printf_("fdd: inserted %s (%u tracks, %s)\n", path, drive->tracks, writable ? "rw" : "ro");
	return 1;
}
