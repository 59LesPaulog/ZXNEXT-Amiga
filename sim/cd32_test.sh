#!/bin/bash
# CD32 hardware/firmware test: the AGA core in CD32 mode with a CD image,
# driven by sim/cd32test.S (Akiko ID, INFO command, a data sector by DMA).
#   sim/cd32_test.sh path/to/game.cue [max_ms]
# Uses the AGA simulation build (run AGA=1 sim/build.sh once first).
set -e
cd "$(dirname "$0")"
CUE=$(readlink -f "$1"); MS=${2:-6000}
[ -f "$CUE" ] || { echo "usage: $0 game.cue [ms]"; exit 2; }
W=build/cd32run; mkdir -p $W
make -s -C ../fw B=build_sim EXTRA=-DSIM
clang --target=m68k-unknown-elf -mcpu=68000 -c cd32test.S -o build/cd32test.o
llvm-objcopy -O binary build/cd32test.o build/cd32test.bin
python3 -c "d=open('build/cd32test.bin','rb').read(); open('$W/kick.rom','wb').write(d+bytes(512*1024-len(d)))"
D=$(dirname "$CUE"); B=$(basename "$CUE")
printf 'cd32=1\ncd32kick=/amiga/kick.rom\ncd=/amiga/cd/%s\n' "$B" > $W/aga.cfg
ARGS=( "/amiga/kick.rom=$W/kick.rom" "/amiga/amiganext_aga.cfg=$W/aga.cfg" )
for f in "$D"/*; do ARGS+=( "/amiga/cd/$(basename "$f")=$f" ); done
SZ=$(( $(du -sm "$D" | cut -f1) + 64 ))
./build/mkimg $W/sd.img $SZ "${ARGS[@]}" > /dev/null
cp ../fw/build_sim/fw.hex build/*.mem $W/
cd $W && ../obj_aga/Vtb sd.img $MS aga | tee run.txt | grep -v "^\[tb\] *[0-9]* ms" ; grep "ms " run.txt | tail -1
