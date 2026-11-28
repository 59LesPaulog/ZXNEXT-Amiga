# AmigaNext: Amiga 500 core for the ZX Spectrum Next KS3

A port of MiSTer's Minimig (Amiga) core to the ZX Spectrum Next Issue 3
(KS3, Xilinx Artix-7 XC7A35T).

**Status: untested on hardware.** The whole system has been simulated (68000,
chipset, SRAM controller, control firmware, SD card, floppy DMA, IDE hard
disk, HDMI video and audio), and it passes the simulation test. It has not yet been through Vivado or onto a
real KS3. Expect a first-build round of fixes; see *Known risks* below.

## What you get

| | |
|---|---|
| Machine | Amiga 500: 68000 at 7.09 MHz, OCS or ECS chipset (switchable) |
| Memory | 1 MB chip RAM + 512 KB slow RAM, Kickstart in the Next's 2 MB SRAM |
| Kickstart | 256 KB / 512 KB ROM files (1.2, 1.3, 2.04, 3.1 for A500/A600), Amiga Forever encrypted ROMs with `rom.key` |
| Floppy | DF0 and DF1 from `.adf` files, read and write |
| Hard disk | DH0 and DH1 from `.hdf` files on the A600/A1200-style Gayle IDE controller, read and write; images with or without an RDB |
| Video | HDMI and VGA with OSD (31 kHz); optional 15 kHz RGB on the VGA pins for SCART |
| Audio | Paula stereo over HDMI (48 kHz) and on the Next's audio outputs |
| Input | PS/2 keyboard, PS/2 mouse (on the second PS/2 channel, needs a splitter), Next membrane keyboard, both joystick ports |

Not included (no room or no hardware): AGA, 68020/030, fast RAM, CD-ROM
images, CD32/CDTV, Toccata, RTG.

## SD card layout

```
/machines/amiga/core3.bit   the core (see "Installing")
/amiga/kick.rom             your Kickstart ROM (not supplied)
/amiga/rom.key              only for Amiga Forever encrypted ROMs
/amiga/*.adf                floppy images (subfolders are fine)
/amiga/*.hdf                hard disk images
/amiga/amiganext.cfg        written by the core: last ROM, disks, settings
```

The firmware looks for the Kickstart as `kick.rom`, `KICK.ROM`, `kick13.rom`
or `kick31.rom` in `/amiga`, `/machines/amiga` and the card root, or the ROM
you last picked in the menu.

## Using it

- **Menu:** F12 on a PS/2 keyboard, the Next's **Drive** button, or
  **Extend + Enter** on the membrane. Arrow keys and Enter to navigate, Esc to close.
- Menu items: insert DF0/DF1, pick DH0/DH1 hard disks, eject floppies, pick
  Kickstart, OCS/ECS, VGA 31 kHz or 15 kHz, HDMI audio on/off, reset.
  Backspace on a drive line removes that disk. Changing a hard disk resets the Amiga.
- **NMI button** (or a short press of **Reset**): reset the Amiga.
- **Hold Reset for 2 seconds:** reboot the FPGA back to NextZXOS.

Next membrane mapping: letters, digits, Space and Enter as labelled;
Caps Shift = Shift, Symbol Shift = Ctrl, Graph = Alt, True Video / Inv Video =
left / right Amiga, Break = Esc, Edit = Help, Delete = Backspace, Caps Lock,
cursor keys, `, . ; "`. **Extend + 1..0** = F1..F10.

PS/2 keyboard: standard layout; F11 = Help, Insert = Help, Windows keys =
Amiga keys, F12 = menu.

Joysticks: Next left port = Amiga joystick port (port 2), right port =
Amiga mouse port (port 1). Atari-style 1/2-button sticks.

## Hard disks

The Amiga finds the hard disk through the Kickstart's own IDE driver, which
only the **A600 and A1200 Kickstarts** have (2.05 for the A600, or 3.1 /
3.1.4 for the A600/A1200). An A500 Kickstart (1.3, or the A500 3.1 ROM)
cannot boot or see an IDE disk. Use a 512 KB A600/A1200 ROM as `kick.rom`
when you want hard disks; with no `.hdf` selected the IDE controller stays
switched off, exactly as on an A500.

`.hdf` images made by WinUAE or for MiSTer work as they are: full disk
images with an RDB, or single-partition hardfiles (the core adds a virtual
RDB in front, so the partition appears as DH0 / DH1). Up to 2 GB per image
in practice (FAT32 file limit is 4 GB).

## HDMI

HDMI now carries 48 kHz stereo audio as standard data-island packets
(audio samples, clock regeneration, and AVI / audio / product infoframes).
The video timing is the Amiga's own 31 kHz progressive picture (908 x 625 at
28.375 MHz, 50 Hz PAL), so the AVI infoframe says "no standard mode" rather
than claiming 576p. If a TV refuses the signal, turn **HDMI audio off** in
the menu: that sends plain DVI, which some displays are more relaxed about.

## Building

### 1. Firmware (optional: a prebuilt `fw/fw.hex` is included)

```
cd fw && make          # needs clang + ld.lld (LLVM 15 or newer)
```

### 2. FPGA

```
cd vivado
vivado -mode batch -source build.tcl
```

Vivado 2020.2 or newer; the free edition supports the XC7A35T. Output:
`vivado/build/amiganext.bit`, plus timing and utilisation reports.

### 3. Simulation (optional)

```
sim/build.sh           # needs verilator (pip install verilator), clang, g++
```

This builds the firmware and a small 68000 test ROM, makes a FAT32 SD
image with that ROM as `kick.rom`, a test `.adf` and a test `.hdf`, then
simulates the core booting. The test ROM checks chip RAM, slow RAM, the
overlay switch, a DF0 track read through disk DMA and a sector read from
DH0 through Gayle IDE; the result shows as green on screen. The testbench
also decodes the HDMI stream like a TV would: TMDS/TERC4 symbols, guard
bands, packet ECC, the audio clock regeneration values, a 48 kHz test tone
and every video pixel. `sim/build/frame.ppm` is the captured frame.

`tools/lint.sh` elaborates the design with yosys as a quick check.

## Installing on the KS3

Copy the bitstream to the SD card as `/machines/amiga/core3.bit` and start
it the way your NextZXOS version loads extra cores. KS2 boards used
`core2.bit` for Issue 4; **check the KS3 documentation for the exact file
name and core slot**, because I could not confirm it. The design does not
fit the KS2's XC7A15T.

## How it is put together

```
rtl/minimig/   MiSTer Minimig chipset (pinned to the version MiSTeX builds in
               Vivado, with MiSTeX's Vivado fixes), unmodified otherwise
rtl/fx68k/     fx68k 68000 core
next/          Next-specific parts written for this port:
  amiganext_top.v   board pins, clocks, HDMI serialisers, reboot-to-Next
  amiganext_core.v  CPU + chipset + memory + video + control CPU
  sram_ctrl.v       2 MB async SRAM in place of MiSTer's SDRAM controller
  cpu68k.v          fx68k wired straight to the chip bus (68000 only)
  host_soc.v        PicoRV32 control CPU, replaces MiSTer's ARM side
  linedoubler.v     15 kHz to 31 kHz
  hdmi/hdmi_tx.sv   HDMI transmitter with audio (packets from hdl-util/hdmi)
  hdmi_out.v        hdmi_tx + OSERDES serialisers
  host_ide.v        Gayle IDE registers on the control CPU's host port
  next_io.v         membrane keyboard, joysticks, PS/2, sigma-delta audio
  osd.v             MiSTer's OSD
fw/            control CPU firmware: SD card + FatFs, Kickstart loading,
               ADF floppy and HDF hard disk emulation (ported from
               Main_MiSTer), OSD menu, keyboard and mouse translation
vivado/        build script and KS3 constraints
sim/           Verilator testbench, SD card model, 68000 test ROM
```

On MiSTer, an ARM Linux program loads the Kickstart, encodes floppy tracks
to MFM, sends the configuration and drives the OSD. The Next has no such
processor, so a PicoRV32 RISC-V CPU in the FPGA runs firmware that does
those jobs over the same host port. The floppy and hard disk code are
ports of MiSTer's `minimig_fdd.cpp` and `ide.cpp`.

Memory map in the SRAM: chip RAM at 0 to 1 MB, slow RAM at 1 to 1.5 MB,
Kickstart at 1.5 to 2 MB. The SRAM controller runs at 113.5 MHz with the same
16-step cycle as MiSTer's SDRAM controller, so the chipset sees the same timing.

## Known risks for the first hardware build

1. **Pin assignments** come from the Issue 4 (KS2) board. The KS3 uses the
   same CSG324 package, but its upgraded VGA output may use different or extra
   pins. Check `vivado/amiganext_ks3.xdc` against KS3 documentation.
2. **Core file name and slot** on KS3 (`core3.bit` is a guess).
3. **HDMI** uses the Amiga's own 31 kHz timing (908 x 625 at 28.375 MHz,
   50 Hz). Most TVs accept it, but some may not. VGA is the safest first test;
   try HDMI audio off (DVI) if a TV shows nothing.
4. **Timing closure** at 113.5 MHz (SRAM controller) and 28.375 MHz has not
   been checked in Vivado yet.
5. **The reboot to NextZXOS** (ICAPE2 jump to flash address 0) is untested.

## Licences

Minimig, fx68k, the OSD, the floppy and IDE code and this port are GPL-3.0
(see `LICENSE`). The HDMI packet modules in `next/hdmi/` are MIT (hdl-util/hdmi,
Sameer Puri, `next/hdmi/LICENSE-MIT`). PicoRV32 is ISC, FatFs uses its own BSD-style licence
(`fw/fatfs/LICENSE.txt`). The board pin locations were taken from BeebFpga's
Spectrum Next constraints. No Kickstart ROMs are included.

Credits: Minimig by Dennis van Weeren, Jakub Bednarski, Tobias Gubener, Rok
Krajnc, A.M. Robinson and others; MiSTer port by Alexey Melnikov (Sorgelig);
fx68k by Jorge Cwik; MiSTeX Vivado fixes by the MiSTeX developers; PicoRV32
by Claire Wolf; FatFs by ChaN; HDMI packets by Sameer Puri (hdl-util).
