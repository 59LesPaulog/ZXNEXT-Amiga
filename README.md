# AmigaNext: Amiga 500 core for the ZX Spectrum Next KS3

A port of MiSTer's Minimig (Amiga) core to the ZX Spectrum Next Issue 3
(KS3, Xilinx Artix-7 XC7A35T).

**Status: untested on hardware.** The whole system has been simulated (68000,
chipset, SRAM controller, control firmware, SD card, floppy DMA, video), and
it passes the simulation test. It has not yet been through Vivado or onto a
real KS3. Expect a first-build round of fixes; see *Known risks* below.

## What you get

| | |
|---|---|
| Machine | Amiga 500: 68000 at 7.09 MHz, OCS or ECS chipset (switchable) |
| Memory | 1 MB chip RAM + 512 KB slow RAM, Kickstart in the Next's 2 MB SRAM |
| Kickstart | 256 KB / 512 KB ROM files (1.2, 1.3, 2.04, 3.1 for A500/A600), Amiga Forever encrypted ROMs with `rom.key` |
| Floppy | DF0 and DF1 from `.adf` files, read and write |
| Video | HDMI (DVI signal, 31 kHz, no HDMI audio) and VGA with OSD; optional 15 kHz RGB on the VGA pins for SCART |
| Audio | Paula stereo on the Next's audio outputs |
| Input | PS/2 keyboard, PS/2 mouse (on the second PS/2 channel, needs a splitter), Next membrane keyboard, both joystick ports |

Not included (no room or no hardware): AGA, 68020/030, fast RAM, hard
disk images (the IDE controller is present but not wired to the firmware
yet), HDMI audio, CD32/CDTV, Toccata, RTG.

## SD card layout

```
/machines/amiga/core3.bit   the core (see "Installing")
/amiga/kick.rom             your Kickstart ROM (not supplied)
/amiga/rom.key              only for Amiga Forever encrypted ROMs
/amiga/*.adf                floppy images (subfolders are fine)
/amiga/amiganext.cfg        written by the core: last ROM, disks, settings
```

The firmware looks for the Kickstart as `kick.rom`, `KICK.ROM`, `kick13.rom`
or `kick31.rom` in `/amiga`, `/machines/amiga` and the card root, or the ROM
you last picked in the menu.

## Using it

- **Menu:** F12 on a PS/2 keyboard, the Next's **Drive** button, or
  **Extend + Enter** on the membrane. Arrow keys and Enter to navigate, Esc to close.
- Menu items: insert DF0/DF1, eject, pick Kickstart, OCS/ECS, VGA 31 kHz or 15 kHz, reset.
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
image with that ROM as `kick.rom` and a test `.adf`, then simulates the core
booting. The test ROM checks chip RAM, slow RAM, the overlay switch and a
DF0 track read through disk DMA, and the result shows as green on screen.
`sim/build/frame.ppm` is the captured HDMI frame.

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
  dvi_out.v         TMDS encoders and OSERDES
  next_io.v         membrane keyboard, joysticks, PS/2, sigma-delta audio
  osd.v             MiSTer's OSD
fw/            control CPU firmware: SD card + FatFs, Kickstart loading,
               ADF floppy emulation (ported from Main_MiSTer), OSD menu,
               keyboard and mouse translation
vivado/        build script and KS3 constraints
sim/           Verilator testbench, SD card model, 68000 test ROM
```

On MiSTer, an ARM Linux program loads the Kickstart, encodes floppy tracks
to MFM, sends the configuration and drives the OSD. The Next has no such
processor, so a PicoRV32 RISC-V CPU in the FPGA runs firmware that does
those jobs over the same host port. The floppy code is a direct port of
MiSTer's `minimig_fdd.cpp`.

Memory map in the SRAM: chip RAM at 0 to 1 MB, slow RAM at 1 to 1.5 MB,
Kickstart at 1.5 to 2 MB. The SRAM controller runs at 113.5 MHz with the same
16-step cycle as MiSTer's SDRAM controller, so the chipset sees the same timing.

## Known risks for the first hardware build

1. **Pin assignments** come from the Issue 4 (KS2) board. The KS3 uses the
   same CSG324 package, but its upgraded VGA output may use different or extra
   pins. Check `vivado/amiganext_ks3.xdc` against KS3 documentation.
2. **Core file name and slot** on KS3 (`core3.bit` is a guess).
3. **HDMI** uses the Amiga's own 31 kHz timing (908 x 625 at 28.375 MHz,
   50 Hz). Most TVs accept it, but some may not. VGA is the safest first test.
4. **Timing closure** at 113.5 MHz (SRAM controller) and 28.375 MHz has not
   been checked in Vivado yet.
5. **The reboot to NextZXOS** (ICAPE2 jump to flash address 0) is untested.

## Licences

Minimig, fx68k, the OSD, the floppy code and this port are GPL-3.0 (see
`LICENSE`). PicoRV32 is ISC, FatFs uses its own BSD-style licence
(`fw/fatfs/LICENSE.txt`). The board pin locations were taken from BeebFpga's
Spectrum Next constraints. No Kickstart ROMs are included.

Credits: Minimig by Dennis van Weeren, Jakub Bednarski, Tobias Gubener, Rok
Krajnc, A.M. Robinson and others; MiSTer port by Alexey Melnikov (Sorgelig);
fx68k by Jorge Cwik; MiSTeX Vivado fixes by the MiSTeX developers; PicoRV32
by Claire Wolf; FatFs by ChaN.
