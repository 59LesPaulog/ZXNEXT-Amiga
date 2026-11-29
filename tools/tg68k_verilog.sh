#!/bin/bash
# Convert TG68K (VHDL) to Verilog for Verilator/yosys, using GHDL's synthesis.
#   tools/tg68k_verilog.sh OUT.v
# Uses a `ghdl` on PATH, or builds a small driver around libghdl from the
# pyGHDL wheel (pip install pyghdl).  Vivado reads the VHDL directly.
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
OUT=$(realpath -m "${1:-$ROOT/build/tg68k.v}")
mkdir -p "$(dirname "$OUT")"
GHDL=$(command -v ghdl || true)
PREFIX_OPT=""
if [ -z "$GHDL" ]; then
  LIB=$(python3 -c "import pyGHDL,os;print(os.path.dirname(pyGHDL.__file__))")/lib
  GHDL=$ROOT/build/ghdl
  if [ ! -x "$GHDL" ]; then
    SO=$(ls $LIB/libghdl-*.so | head -1); SON=$(basename $SO .so); SON=${SON#lib}
    gcc -O1 -o "$GHDL" "$ROOT/tools/ghdl/ghdl_driver.c" -DPREFIX="\"$LIB\"" -L$LIB -l$SON -Wl,-rpath,$LIB
  fi
  PREFIX_OPT="--PREFIX=$LIB/ghdl"
fi
cd "$ROOT/rtl/tg68k"
"$GHDL" --synth $PREFIX_OPT --std=08 -fsynopsys --out=verilog \
  -gSR_Read=2 -gVBR_Stackframe=2 -gextAddr_Mode=2 -gMUL_Mode=2 -gDIV_Mode=2 -gBitField=2 \
  -gBarrelShifter=1 -gMUL_Hardware=1 \
  TG68K_Pack.vhd TG68K_ALU.vhd TG68KdotC_Kernel.vhd -e TG68KdotC_Kernel > "$OUT"
# GHDL writes the register file with a blocking assignment inside the
# clocked block; Verilator then lets same-edge readers see the new value.
sed -i 's/^\( *regfile\[rdindex_a\]\) = regin;/\1 <= regin;/' "$OUT"
grep -q "regfile\[rdindex_a\] <= regin;" "$OUT" || { echo "tg68k: regfile fix-up failed"; exit 1; }
echo "tg68k: $(wc -l < "$OUT") lines -> $OUT"
