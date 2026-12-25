#!/bin/bash
# The C64 with the 16 MB REU whose memory is the Pi's: c64_machine, pi_bridge
# and the real pi/piram.c (HOSTTEST).  Needs ../build.sh run first.
set -e
cd "$(dirname "$0")"; R=../../rtl; [ -f ../obj/c64_k.v ] || { echo "run ../build.sh first"; exit 1; }
mkdir -p obj
verilator --cc --exe --build -j 2 -O3 --x-assign fast --x-initial fast -CFLAGS "-O3 -march=native -DHOSTTEST" -LDFLAGS "-pthread" -Wno-fatal -Wno-lint -Wno-style -Wno-MULTIDRIVEN \
  --top-module tb_reupi -Mdir obj/v tb_reupi.sv $R/c64_machine.sv ../../next/pi_bridge.v ../obj/c64_k.v $R/c64/mos6526.v $R/c64/cartridge.v $R/c64/am29f040.sv $R/c64/reu.v $R/jtopl/jtopl*.v ../drive/sid_none.v \
  "$PWD/tb.cpp" "$PWD/../../fw/crt.c" "$PWD/../../pi/piram.c" > obj/verilator.log 2>&1 || { grep -i -A3 "error" obj/verilator.log | head -30; exit 1; }
