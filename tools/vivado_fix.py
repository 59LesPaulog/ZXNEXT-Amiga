#!/usr/bin/env python3
"""Make MiSTer Verilog acceptable to Vivado (same fixes MiSTeX applies):
 - give a name to unnamed 'always ... begin' blocks that declare variables
 - turn C-style unpacked array sizes  reg [7:0] m[256];  into  m[0:255]
Usage: vivado_fix.py file.v [...]   (edits in place, prints what changed)"""
import re, sys

decl = re.compile(r'^\s*(reg|integer|logic|bit|wire)\b')
for path in sys.argv[1:]:
    src = open(path, encoding='utf-8', errors='replace').read().split('\n')
    out, n_named, n_arr = [], 0, 0
    for i, line in enumerate(src):
        m = re.match(r'^(\s*always\b[^/]*?\bbegin)(\s*(//.*)?)$', line)
        if m and ':' not in m.group(1):
            # look ahead for a declaration before any statement
            j = i + 1
            while j < len(src) and src[j].strip() == '': j += 1
            if j < len(src) and decl.match(src[j]):
                n_named += 1
                line = m.group(1) + f' : vfix_blk{n_named}' + (m.group(2) or '')
        line2 = re.sub(r'(\b(?:reg|logic|wire)\b[^;=]*?\b\w+)\s*\[\s*([0-9]+|[A-Z_][A-Z0-9_]*)\s*\]\s*;',
                       lambda mm: f'{mm.group(1)}[0:({mm.group(2)})-1];', line)
        if line2 != line: n_arr += 1
        out.append(line2)
    open(path, 'w', encoding='utf-8').write('\n'.join(out))
    if n_named or n_arr:
        print(f'{path}: named {n_named} blocks, fixed {n_arr} arrays')
