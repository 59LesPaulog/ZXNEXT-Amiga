#!/bin/bash
# Elaborate (and optionally synthesise) AmigaNext with yosys as a sanity check.
#   tools/lint.sh          elaborate + check
#   tools/lint.sh synth    full synth_xilinx resource estimate
# Needs yosys (or: pip install yowasp-yosys).
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
YOSYS=$(command -v yosys || command -v yowasp-yosys)
T="$ROOT/build/lint"; rm -rf "$T"; mkdir -p "$T"
cp -r "$ROOT/rtl/minimig" "$T/minimig"; cp "$ROOT/next/osd.v" "$T/minimig/"
# yosys rejects initialisers on variables declared inside always blocks
python3 - "$T/minimig" <<'PY'
import re,sys,pathlib
for p in pathlib.Path(sys.argv[1]).glob('*.v'):
    out=[];depth=0
    for line in p.read_text(errors='replace').split('\n'):
        code=line.split('//')[0]
        if depth>0:
            m=re.match(r'^(\s*(?:reg|integer|logic)\b[^=;]*?)\s*=\s*[^;]+;(.*)$',line)
            if m and '(' not in m.group(1): line=m.group(1)+';'+m.group(2)
        depth=max(0,depth+len(re.findall(r'\bbegin\b',code))-len(re.findall(r'\bend\b',code)))
        out.append(line)
    p.write_text('\n'.join(out))
PY
NEXT="$(ls $ROOT/next/*.v | grep -v "picorv32\|/osd.v" | tr "\n" " ") $ROOT/tools/lint/hdmi_tx_bb.v"
# AGA=1: the A1200/CD32 build (TG68K converted by sim/build.sh, Akiko)
DEFS="-D YOSYS"
if [ -n "$AGA" ]; then
  NEXT="$NEXT $ROOT/sim/build/tg68k.v $(ls $ROOT/rtl/cd32/*.v | tr "\n" " ")"
  DEFS="$DEFS -D AMIGA_AGA -D TG68K_FIXED_GENERICS"
fi
cp "$ROOT/fw/build/fw.hex" "$T/fw.hex" 2>/dev/null || echo "00000013" > "$T/fw.hex"
cd "$T"
STEP="hierarchy -check -top amiganext_top; proc; check -assert"
[ "$1" = "synth" ] && STEP="hierarchy -check -top amiganext_top; synth_xilinx -family xc7 -flatten; tee -o $ROOT/tools/lint/stat.txt stat"
$YOSYS -q -l "$T/log.txt" -p "read_verilog -lib -specify +/xilinx/cells_sim.v +/xilinx/cells_xtra.v; read_verilog -sv $DEFS $ROOT/tools/lint/dpram_lint.sv $ROOT/tools/lint/fx68k_bb.v $ROOT/next/picorv32.v $NEXT $T/minimig/*.v; $STEP" \
  && echo "yosys: OK" || { grep -i "error" "$T/log.txt" | head; exit 1; }
grep -i "warning" "$T/log.txt" | grep -v "Replacing memory\|Resizing cell port\|has no driver\|is used but" | sort | uniq | head -40
