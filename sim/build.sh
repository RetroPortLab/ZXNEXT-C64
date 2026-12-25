#!/bin/bash
# The C64 alone (rtl/c64_machine.sv) with the SRAM as a chip. The VHDL goes
# through ghdl --synth, everything runs in Verilator.
set -e
cd "$(dirname "$0")"; R=../rtl; mkdir -p obj/w
ghdl --synth --std=08 -fsynopsys -fexplicit --workdir=obj/w --out=verilog \
  $R/t65/T65_Pack.vhd $R/t65/T65_ALU.vhd $R/t65/T65_MCode.vhd $R/t65/T65.vhd $R/c64/{spram,cpu_6510,fpga64_rgbcolor,c64_matrix,fpga64_buslogic,video_vicII_656x,fpga64_sid_iec,c64_ports}.vhd \
  -e c64_ports > obj/c64_v.v 2> obj/ghdl.err || { tail obj/ghdl.err; exit 1; }
{ echo '`begin_keywords "1364-2005"'; cat obj/c64_v.v; echo '`end_keywords'; } > obj/c64_k.v
verilator --cc --exe --build -j 2 -O3 --x-assign fast --x-initial fast -CFLAGS "-O3 -march=native" -Wno-fatal -Wno-lint -Wno-style -Wno-MULTIDRIVEN \
  --top-module c64_machine -Mdir obj/v $R/c64_machine.sv obj/c64_k.v $R/c64/mos6526.v $R/c64/cartridge.v $R/c64/am29f040.sv $R/c64/reu.v $R/jtopl/jtopl*.v $R/sid/*.sv "$PWD/tb.cpp" > obj/verilator.log 2>&1 || { grep -i error obj/verilator.log | head; exit 1; }
