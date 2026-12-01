#!/bin/bash
# Boot a hard disk image on the AGA core in simulation (A1200, Kickstart 3.x).
#   sim/hd_test.sh kick.rom image.hdf [max_ms]
# Uses the AGA simulation build (run AGA=1 sim/build.sh once first).
# Writes frames every 250 ms to build/hdrun/frame_*.ppm.
set -e
cd "$(dirname "$0")"
KICK=$(readlink -f "$1"); HDF=$(readlink -f "$2"); MS=${3:-8000}
W=build/hdrun; mkdir -p $W; rm -f $W/frame_*.ppm
make -s -C ../fw B=build_sim EXTRA="-DSIM $FWDEFS"
printf 'machine=custom\nkick=/amiga/kick.rom\nhd0=/amiga/test.hdf\nchipset=16\nchipram=3\nextram=%s\ncpu=2\n' "${EXTRAM:-0}" > $W/aga.cfg
SZ=$(( $(du -sm "$HDF" | cut -f1) + 32 ))
./build/mkimg $W/sd.img $SZ "/amiga/kick.rom=$KICK" "/amiga/test.hdf=$HDF" "/amiga/amiganext_aga.cfg=$W/aga.cfg" > /dev/null
cp ../fw/build_sim/fw.hex build/*.mem $W/
cd $W && TB_FRAMES=1 ../obj_aga/Vtb sd.img $MS aga | tee run.txt | grep -v "centre\|^\[tb\] *[0-9]* ms" ; grep "ms " run.txt | tail -1
