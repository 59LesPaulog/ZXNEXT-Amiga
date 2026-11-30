# AmigaNext: Amiga cores for the ZX Spectrum Next KS3

A port of MiSTer's Minimig (Amiga) core to the ZX Spectrum Next KS3 (board
Issue 5: Xilinx Artix-7 XC7A35T, 4 MB SRAM, 24-bit VGA DAC). Two cores come
from the same source:

- **AmigaNext** (A500): cycle-exact 68000 (fx68k), OCS/ECS. Ready to build.
- **AmigaNext AGA** (A1200): 68020 (TG68K), AGA, 2 MB chip + 1 MB fast RAM.
  Passes the same simulation; whether it fits the XC7A35T is not yet known.

Only one CPU fits in the XC7A35T next to the chipset, so the two machines
are separate cores; install both in different flash slots.

**Status: untested on hardware.** The whole A500 system is simulated (68000,
chipset, SRAM controller, control firmware, SD card, floppy DMA, IDE hard
disk, HDMI video and audio) and passes. It has not yet been through Vivado
or onto a real KS3. Expect a first-build round of fixes; see *Known risks*.

## What you get

| | |
|---|---|
| Machine | Amiga 500: 68000 at 7.09 MHz, OCS or ECS chipset (switchable) |
| Memory | 512 KB to 2 MB chip RAM, up to 1 MB slow RAM (default 1 MB + 512 KB), Kickstart, all in the KS3's 4 MB SRAM |
| Kickstart | 256 KB / 512 KB / 1 MB ROM files (1.2, 1.3, 2.04, 3.1, 3.2...), Amiga Forever encrypted ROMs with `rom.key` |
| Floppy | DF0 and DF1 from `.adf` files, read and write |
| Hard disk | DH0 and DH1 from `.hdf` files on the A600/A1200-style Gayle IDE controller, read and write; images with or without an RDB |
| Video | HDMI and VGA (24-bit colour on the KS3 DAC) with OSD (31 kHz); optional 15 kHz RGB on the VGA pins for SCART |
| Audio | Paula stereo over HDMI (48 kHz) and on the Next's audio outputs |
| Input | PS/2 keyboard, PS/2 mouse (on the second PS/2 channel, needs a splitter), Next membrane keyboard, both joystick ports |

Not included (no room or no hardware): 68030, Zorro III RAM, CD-ROM
images, CD32/CDTV, Toccata, RTG. AGA and the 68020 are in the AGA core.

## SD card layout

```
/machines/amiga/core3.bit   the core (see "Installing"; KS3 / Issue 5 name)
/machines/amiga/core.cfg    one line: name=Amiga 500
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
- **Machine** (top of the settings): pick a stock Amiga in one go; it sets
  chipset, memory, CPU and Kickstart and restarts the Amiga.
  - A500 core: A500 (KS 1.3, 512K + 512K), A500+ (KS 2.04, 1 MB), A600
    (KS 2.05, 1 MB), A500 expanded (1 MB chip + 1 MB slow).
  - AGA core: A500 (68000, KS 1.3), A600 (68000, KS 2.05), A1200 (2 MB),
    A1200 + 1 MB fast RAM, CD32.
  - Kickstarts are looked up by name in `/amiga/`: `kick13.rom`,
    `kick204.rom`, `kick205.rom`, `kick31.rom` / `kick_a1200.rom` (also the
    `kickNNNNN.rom` names, and `kick.rom` as a last resort). If none is there
    the current Kickstart is kept.
  - Changing Kickstart, chipset, chip RAM, extra RAM or CPU by hand makes the
    machine **Custom**, which keeps exactly what you set. A new SD card starts
    as A500 (A500 core) or A1200 (AGA core).
- Other menu items: insert DF0/DF1, pick DH0/DH1 hard disks, Kickstart,
  chipset (OCS/ECS, plus AGA and CD32 on the AGA core), chip RAM size, extra
  RAM, CPU (AGA core: 68000 / 68010 / 68020 / 68020 turbo), reset.
- **Video options...** page:
  - **Scanlines**: off, light (25 %), medium (50 %), dark (75 %); every second
    line of the line-doubled picture is darkened, on HDMI and 31 kHz VGA.
  - **HDMI width**: *720 px, sharp* shows 720 of the Amiga's 754 overscan
    pixels 1:1; *fit all 754 px* squeezes the whole width in (nearest pixel,
    so fine hires detail can lose a column here and there).
  - **HDMI position**: in 720 px mode, move the picture left/right (Enter
    re-centres).
  - VGA 31 kHz / 15 kHz RGB, and the hardware **status boxes** at the top
    left (off by default once the firmware runs).
  - The HDMI mode stays 720 x 576p 50 Hz: the KS3 has no spare memory for a
    frame buffer, so there is no resolution scaler (720p/1080p).
- **Options and controls...** page:
  - **Joysticks**: which Next port is the Amiga's joystick port (port 2).
    Normally Next port 2 = Amiga port 2 and Next port 1 = the mouse port;
    swap it to use Next port 1 for the joystick.
  - HDMI audio on/off.
  - **Buttons as Amiga keys**: each input of the joystick-port stick or pad
    (directions, fire 1, fire 2, and the Mega Drive pad's A, X, Y, Z, Start)
    can type an Amiga key instead. Press Enter on the line, then press the key
    on the PS/2 keyboard or the Next keyboard; Backspace sets it back to
    joystick. A mapped input is no longer seen as a joystick input. Mapping the
    pad's extra buttons switches on Mega Drive pad scanning (pin 7). Memory, CPU and chipset changes reset the Amiga.
  Backspace on a drive line removes that disk. Changing a hard disk resets the Amiga.
- **NMI button** (or a short press of **Reset**): reset the Amiga.
- **Hold Reset for 2 seconds:** reboot the FPGA back to NextZXOS.

Next membrane mapping: letters, digits, Space and Enter as labelled;
Caps Shift = Shift, Symbol Shift = Ctrl, Graph = Alt, True Video / Inv Video =
left / right Amiga, Break = Esc, Edit = Help, Delete = Backspace, Caps Lock,
cursor keys, `, . ; "`. **Extend + 1..0** = F1..F10.

PS/2 keyboard: standard layout; F11 = Help, Insert = Help, Windows keys =
Amiga keys, F12 = menu.

PS/2 mouse: plug it straight into the Next's PS/2 socket, or use a
keyboard/mouse splitter cable. The core finds the mouse on either at start-up
and also when it's plugged in later. It drives the Amiga mouse port (port 1);
pressing fire on a joystick in the right port switches that port to the
joystick, and a mouse click switches it back.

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

## CD32 (AGA core)

In the menu, step **Chipset** past AGA to **CD32**. The second drive line
becomes **CD:**; pick a `.cue` (with its `.bin` files next to it) or an
`.iso`. CHD images are not supported: convert them on a PC with MAME's
`chdman extractcd -i game.chd -o game.cue`.

ROMs, in `/amiga/`:
- `cd32.rom`: 1 MB, the CD32 extended ROM followed by the CD32 Kickstart
  (MiSTer's layout), or
- `kick40060.CD32` (512 KB Kickstart) plus `cd32_ext.rom` or
  `kick40060.CD32.ext` (512 KB extended ROM). Any Kickstart picked in CD32 mode
  looks for the extended ROM next to it.

The CD32's save memory (NVRAM) is kept per game in `/amiga/saves/`, written
a few seconds after a game saves and when the menu opens.

Controller: a Mega Drive 6-button pad on either Next joystick port. B = red,
C = blue, A = green, X = yellow, Y = left shoulder, Z = right shoulder,
Start or Mode = play. In CD32 mode the core drives joystick pin 7 as the
pad's select line (normally it carries a debug serial log).

Built from MiSTer Minimig-AGA's native CD32 (Akiko RTL and the drive model in
Main_MiSTer's `akiko_cd32.cpp`, ported to the control CPU).

## HDMI

The HDMI output is standard **720 x 576p 50 Hz** (CEA-861 mode 17, 27 MHz
pixel clock): the same mode the Next's own core uses, so any TV that shows the
Next will show this. It runs from its own PLL and stays up even while the
Amiga is held in reset. The Amiga's line-doubled picture has exactly the same
32 us line period, so each line goes through a 4-line buffer (no frame
buffer, no lag); the central 720 of the 754 Amiga pixels are shown.

Audio is 48 kHz stereo in standard data-island packets (audio samples, clock
regeneration, AVI / audio / product infoframes). If a TV refuses the signal,
turn **HDMI audio off** in the menu: that sends plain DVI.

`sim/hdmi_test.sh` checks the 576p path at the real clock ratio (timing,
every pixel, and the serialised TMDS words).

## Building (Windows)

You need **Vivado** (free edition, Artix-7 device support only) and its free
**Basic Tier** licence; newer Vivado versions refuse to start without it.

1. Unzip AmigaNext somewhere with a short path and no spaces, for example
   `C:\amiganext`.
2. Open **Vivado 2026.x Tcl Shell** from the Start menu (it has Vivado on the
   PATH) and run:

   ```
   cd C:/amiganext/vivado
   vivado -mode batch -source build.tcl
   ```

   For the AGA core add `-tclargs aga` (output `vivado\build_aga\amiganext_aga.bit`).
   `vivado\build_windows.bat` builds both cores in one go.
3. It takes roughly 20 to 40 minutes. At the end it prints
   `AmigaNext: worst setup slack ...` and writes
   `vivado\build\amiganext.bit`. Timing, utilisation and DRC reports are in
   the same folder; **send me `build\utilization.rpt`, `build\timing.rpt`
   and the console output if anything fails or the slack is negative.**

The firmware is prebuilt (`fw/fw.hex`); rebuilding it needs clang and
ld.lld (`cd fw && make`). On Linux the same `vivado -mode batch -source
build.tcl` works; `-tclargs aga` builds the AGA core into `build_aga/`.

### Simulation (optional, Linux)

```
sim/build.sh           # A500 core: needs verilator (pip install verilator), clang, g++
AGA=1 sim/build.sh     # AGA core: also needs pip install pyghdl (TG68K VHDL -> Verilog)
```

This builds the firmware and a small 68000 test ROM, makes a FAT32 SD image
with that ROM as `kick.rom`, a test `.adf` and a test `.hdf`, then simulates
the core booting. The test ROM checks chip RAM (2 MB on the AGA core), slow
RAM or autoconfigured fast RAM, the overlay switch, a DF0 track read through
disk DMA and a sector read from DH0 through Gayle IDE; the result shows as
green on screen. The testbench also checks every 4-word chip RAM read
against the SRAM, and decodes the HDMI stream like a TV would (TMDS/TERC4,
packet ECC, audio clock regeneration, a 48 kHz test tone, every pixel).

## Installing on the KS3

The Next keeps extra cores in flash slots 8 to 31 and installs them from
`/machines/<name>/core3.bit` (on the KS3) with its Extra Cores updater:

1. On the SD card create `/machines/amiga/` and copy
   `vivado\build\amiganext.bit` there as **`core3.bit`**. The firmware picks
   the file by board: `core.bit` for Issue 2 boards, `core2.bit` for Issue 4
   (KS2) and `core3.bit` for Issue 5 (KS3).
2. In the same folder create `core.cfg` containing the line
   `name=Amiga 500`.
3. Put your Kickstart in `/amiga/kick.rom` (and any `.adf` / `.hdf` files in `/amiga/`).
4. Hard reset the Next while holding **C**. The Extra Cores module starts;
   press **SPACE**, pick the Amiga core and a free slot, and let it write the
   flash. Then start it from the same menu.
5. Rebuilt the core? Copy the new `core3.bit` over the old one; the updater
   marks the slot with `*` and offers to upgrade it.

The AGA core installs the same way from its own folder, e.g.
`/machines/amigaaga/core3.bit` with `name=Amiga 1200`. It keeps its settings in
`/amiga/amiganext_aga.cfg` and looks for `kick_a1200.rom`, then `kick31.rom`,
then `kick.rom`, so both cores can share `/amiga/` with different ROMs.

From NextZXOS you can also start an installed core with `.CORE AMIGA` (the
8.3 name of its folder under `/machines`).

Inside the core, **hold Reset for 2 seconds** to go back to NextZXOS.

## How it is put together

```
rtl/minimig/   MiSTer Minimig chipset (pinned to the version MiSTeX builds in
               Vivado, with MiSTeX's Vivado fixes), unmodified otherwise
rtl/fx68k/     fx68k 68000 core
rtl/tg68k/     TG68K 68000/68020 core (VHDL)
next/          Next-specific parts written for this port:
  amiganext_top.v   board pins, clocks, HDMI serialisers, reboot-to-Next
  amiganext_core.v  CPU + chipset + memory + video + control CPU
  sram_ctrl.v       4 MB async SRAM in place of MiSTer's SDRAM controller
  cpu68k.v          fx68k wired straight to the chip bus (A500 core)
  cpu_tg68k.v       TG68K 68020, fast RAM and turbo (AGA core, from MiSTer's cpu_wrapper)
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

Memory map in the 4 MB SRAM: chip RAM 0-2 MB, Kickstart 2-3 MB (a 1 MB ROM
fills it; a 512 KB ROM is mirrored at $E0), slow RAM or fast RAM 3-4 MB. The
SRAM controller runs at 113.5 MHz with the same 16-step cycle as MiSTer's
SDRAM controller: a 4-word chip read (needed by AGA) in steps 0-13 and a CPU
slot (fast RAM, turbo Kickstart/chip) in steps 12-15.

## Known risks for the first hardware build

1. **Pins** come from the SpecNext team's own Issue 5 files
   (`zxnext_pins_issue5.xdc`), so they should be right; the VGA uses the
   same double-data-rate scheme as the Next core for the ADV7125 DAC.
2. **The 50 MHz clock**: the Next's own constraints over-constrain it; this
   core assumes a 50 MHz oscillator, as the Next core does.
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
(`fw/fatfs/LICENSE.txt`). The board pin locations were taken from the ZX Spectrum
Next project's Issue 5 constraints (GPL-3.0). No Kickstart ROMs are included.

Credits: Minimig by Dennis van Weeren, Jakub Bednarski, Tobias Gubener, Rok
Krajnc, A.M. Robinson and others; MiSTer port by Alexey Melnikov (Sorgelig);
fx68k by Jorge Cwik; TG68K by Tobias Gubener; MiSTeX Vivado fixes by the MiSTeX developers; PicoRV32
by Claire Wolf; FatFs by ChaN; HDMI packets by Sameer Puri (hdl-util).
