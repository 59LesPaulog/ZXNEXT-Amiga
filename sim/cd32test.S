// AmigaNext CD32 simulation test ROM (512 KB at $F80000, run in CD32 mode
// with the Robocod CD image mounted).  Drives Akiko the way cd.device does,
// without the CD32 ROMs:
//   1. Akiko ID ($B80000 = $C0CA)
//   2. command INFO (07) through TX DMA, reply through RX DMA: "CHINON"
//   3. data read of LBA 16 (the ISO volume descriptor) through the sector
//      (PBX) DMA into chip RAM: "CD001" at byte 17 of the raw sector
// Result for the testbench: $100 = $CD32 passed, $BADn failed at step n;
// $104 = RX ring index, $106 = step.  Background: green pass, red fail.
	.text
	.long	0x00080000
	.long	0x00F80008
start:
	lea	0xdff000, %a5
	move.w	#0x7fff, 0x9a(%a5)
	move.w	#0x7fff, 0x96(%a5)
	lea	0xbfe001, %a1
	move.b	#3, 0x200(%a1)
	move.b	#2, (%a1)               // overlay off
	move.w	#0x0444, 0x180(%a5)
	lea	0x100, %a6
	move.w	#0, (%a6)
	lea	0xB80000, %a4

	// ---- 1: ID
	move.w	#1, 6(%a6)
	move.w	(%a4), %d0
	move.w	#0xC0CA, %d2
	cmp.w	%d2, %d0
	bne	fail

	// ---- 2: INFO
	move.w	#2, 6(%a6)
	move.l	#0x20000, 0x14(%a4)     // misc: RX ring $20000, TX ring $20200
	move.l	#0x30000, 0x10(%a4)     // sector buffers from $30000
	move.b	#0x60, 0x24(%a4)        // TXD | RXD
	move.b	#0xFF, 0x1F(%a4)        // RX compare: take up to 255 bytes
	lea	0x20200, %a0
	move.b	#0x17, (%a0)            // INFO, sequence 1
	move.b	#0xE8, 1(%a0)           // checksum
	move.b	#2, 0x1D(%a4)           // TX compare: send 2 bytes
	// wait for INFO's 21-byte reply (after the drive's media report, if it came first)
	move.l	#400000, %d1
w1:	move.l	#0, %d0
	move.b	0x1A(%a4), %d0          // RX index
	move.w	%d0, 4(%a6)
	move.w	#21, %d2
	cmp.w	%d2, %d0
	bge	got1
	sub.l	#1, %d1
	bne	w1
	bra	fail
got1:	move.l	#20000, %d1           // let a late byte or two land
w1b:	sub.l	#1, %d1
	bne	w1b
	lea	0x20000, %a0              // find "CH" in the first 40 bytes
	move.l	#40, %d1
	move.b	#0x43, %d2
	move.b	#0x48, %d3
srch:	move.b	(%a0)+, %d0
	cmp.b	%d2, %d0
	bne	snext
	move.b	(%a0), %d0
	cmp.b	%d3, %d0
	beq	info_ok
snext:	sub.l	#1, %d1
	bne	srch
	bra	fail3
info_ok:
	// ---- 4: read LBA 16 (MSF 00:02:16) .. 20, data mode
	move.w	#4, 6(%a6)
	lea	0x20202, %a0
	move.b	#0x24, (%a0)+           // PLAY/READ, sequence 2
	move.b	#0x00, (%a0)+
	move.b	#0x02, (%a0)+
	move.b	#0x16, (%a0)+
	move.b	#0x00, (%a0)+
	move.b	#0x02, (%a0)+
	move.b	#0x20, (%a0)+
	move.b	#0x80, (%a0)+           // data
	move.b	#0x00, (%a0)+
	move.b	#0x00, (%a0)+
	move.b	#0x00, (%a0)+
	move.b	#0x00, (%a0)+
	move.b	#0x21, (%a0)+           // checksum
	move.b	#15, 0x1D(%a4)          // TX compare: 13 more bytes (TX DMA runs while ENABLE is off)
	move.l	#400000, %d1
wt:	move.b	0x19(%a4), %d0          // TX index
	move.b	#15, %d2
	cmp.b	%d2, %d0
	beq	sent
	sub.l	#1, %d1
	bne	wt
	bra	fail
sent:	move.b	#0x6C, 0x24(%a4)        // TXD | RXD | PBX | ENABLE
	move.w	#0x0001, 0x20(%a4)      // fill sector slot 0
	move.l	#2000000, %d1
w2:	move.w	0x20(%a4), %d0          // slot 0 bit clears when the sector has arrived
	btst	#0, %d0
	beq	got2
	sub.l	#1, %d1
	bne	w2
	bra	fail
got2:	move.b	#0x60, 0x24(%a4)        // stop streaming
	move.w	#5, 6(%a6)
	lea	0x30000, %a0
	move.b	17(%a0), %d0
	move.b	#0x43, %d2
	cmp.b	%d2, %d0              // 'C'
	bne	fail
	move.b	18(%a0), %d0
	move.b	#0x44, %d2
	cmp.b	%d2, %d0              // 'D'
	bne	fail
	move.b	19(%a0), %d0
	move.b	#0x30, %d2
	cmp.b	%d2, %d0              // '0'
	bne	fail
	move.b	21(%a0), %d0
	move.b	#0x31, %d2
	cmp.b	%d2, %d0              // '1'
	bne	fail
	// ---- 6: stream LBA 30.. at 2x for the firmware's throughput log
	move.w	#6, 6(%a6)
	lea	0x20200, %a0
	move.l	#0, %d0
	move.b	0x19(%a4), %d0          // TX index
	adda.l	%d0, %a0
	move.b	#0x34, (%a0)+           // PLAY/READ, sequence 3: 00:02:30 .. 00:20:00
	move.b	#0x00, (%a0)+
	move.b	#0x02, (%a0)+
	move.b	#0x30, (%a0)+
	move.b	#0x00, (%a0)+
	move.b	#0x20, (%a0)+
	move.b	#0x00, (%a0)+
	move.b	#0x80, (%a0)+
	move.b	#0x40, (%a0)+           // double speed
	move.b	#0x00, (%a0)+
	move.b	#0x00, (%a0)+
	move.b	#0x00, (%a0)+
	move.b	#0xB9, (%a0)+           // checksum
	add.b	#13, %d0
	move.b	%d0, 0x1D(%a4)
	move.l	#400000, %d1
wt2:	move.b	0x19(%a4), %d3
	cmp.b	%d0, %d3
	beq	sent2
	sub.l	#1, %d1
	bne	wt2
	bra	fail
sent2:	move.b	#0x6C, 0x24(%a4)
	move.l	#10, %d4                // re-arm all 16 slots 10 times (160 sectors)
rearm:	move.w	#0xFFFF, 0x20(%a4)
wpbx:	move.w	0x20(%a4), %d0
	bne	wpbx
	sub.l	#1, %d4
	bne	rearm
	move.b	#0x60, 0x24(%a4)
	move.w	#0xCD32, (%a6)
	move.w	#0x00f0, 0x180(%a5)
	bra	done
fail3:	move.w	#3, 6(%a6)
fail:	move.w	6(%a6), %d0
	or.w	#0xBAD0, %d0
	move.w	%d0, (%a6)
	move.w	#0x0f00, 0x180(%a5)
done:	bra	done
