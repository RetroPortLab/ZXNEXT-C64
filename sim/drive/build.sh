#!/bin/bash
# The C64 with its 1541 (rtl/c1541) and the firmware's disk code (fw/d64.c).
# Needs ../build.sh run first (the C64 through ghdl).
set -e
cd "$(dirname "$0")"; R=../../rtl; [ -f ../obj/c64_k.v ] || { echo "run ../build.sh first"; exit 1; }
mkdir -p obj/w
for e in c1541_cpu iecdrv_via6522; do
  ghdl --synth --std=08 -fsynopsys -fexplicit --workdir=obj/w --out=verilog $R/t65/T65_Pack.vhd $R/t65/T65_ALU.vhd $R/t65/T65_MCode.vhd $R/t65/T65.vhd $R/c1541/c1541_cpu.vhd $R/c1541/iecdrv_via6522.vhd -e $e > obj/$e.raw.v 2> obj/ghdl_$e.err || { tail obj/ghdl_$e.err; exit 1; }
done
# (the 6502 is in the C64's netlist too: this one's modules get their own names)
python3 - <<'PY'
import re
out=['`begin_keywords "1364-2005"']
for e in ('c1541_cpu','iecdrv_via6522'):
    s=open('obj/%s.raw.v'%e).read()
    for m in set(re.findall(r'^module\s+(\S+)',s,re.M)):
        if m!=e: s=re.sub(r'\b%s\b'%re.escape(m),'drv_'+m,s)
    out.append(s)
out.append('`end_keywords')
open('obj/drive_k.v','w').write('\n'.join(out))
PY
verilator --cc --exe --build -j 2 -O3 --x-assign fast --x-initial fast --savable -CFLAGS "-O3 -march=native" -Wno-fatal -Wno-lint -Wno-style -Wno-MULTIDRIVEN \
  --top-module tb_drive -Mdir obj/v tb_drive.sv $R/c64_machine.sv ../obj/c64_k.v $R/c64/mos6526.v $R/c64/cartridge.v $R/c64/am29f040.sv $R/c64/reu.v $R/jtopl/jtopl*.v sid_none.v $R/c1541/c1541_next.sv $R/c1541/c1541_logic.sv $R/c1541/c1541_direct_gcr.sv $R/c1541/lfsr.v obj/drive_k.v \
  "$PWD/tb.cpp" "$PWD/../../fw/d64.c" > obj/verilator.log 2>&1 || { grep -i -A3 "error" obj/verilator.log | head -30; exit 1; }
