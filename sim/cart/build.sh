#!/bin/bash
# The C64 alone with a cartridge (rtl/c64/cartridge.v) set up by fw/crt.c.
# Needs ../build.sh run first (the C64 through ghdl).
set -e
cd "$(dirname "$0")"; R=../../rtl; [ -f ../obj/c64_k.v ] || { echo "run ../build.sh first"; exit 1; }
mkdir -p obj
verilator --cc --exe --build -j 2 -O3 --x-assign fast --x-initial fast -CFLAGS "-O3 -march=native" -Wno-fatal -Wno-lint -Wno-style -Wno-MULTIDRIVEN \
  --top-module c64_machine -Mdir obj/v $R/c64_machine.sv ../obj/c64_k.v $R/c64/mos6526.v $R/c64/cartridge.v $R/c64/am29f040.sv $R/c64/reu.v $R/jtopl/jtopl*.v ../drive/sid_none.v \
  "$PWD/tb.cpp" "$PWD/../../fw/crt.c" > obj/verilator.log 2>&1 || { grep -i -A3 "error" obj/verilator.log | head -30; exit 1; }
