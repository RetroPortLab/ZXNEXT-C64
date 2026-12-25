#!/bin/bash
# the whole core with the real firmware (fw/build) and an SD card image
set -e
cd "$(dirname "$0")"; R=../../rtl; N=../../next; [ -f ../obj/c64_k.v ] && [ -f ../drive/obj/drive_k.v ] || { echo "run ../build.sh and ../drive/build.sh first"; exit 1; }
rm -f obj/Vtb_shell   # (a failed build must not leave the last one to be run by mistake)
verilator --cc --exe --build -j 2 -O3 --x-assign fast --x-initial fast -CFLAGS "-O3 -march=native" -Wno-fatal -Wno-lint -Wno-style -Wno-MULTIDRIVEN -DSIM \
  --top-module tb_shell -Mdir obj tb_shell.sv $N/c64next_core.sv $N/next_io.v $N/host_soc.v $N/pi_bridge.v $N/picorv32.v $R/c64_machine.sv $R/c64/mos6526.v $R/c64/cartridge.v $R/c64/am29f040.sv $R/c64/reu.v $R/jtopl/jtopl*.v $R/c64/c1530.sv $R/c64/c1351.v $R/sid/*.sv ../obj/c64_k.v $R/c1541/lfsr.v $R/c1541/c1541_direct_gcr.sv $R/c1541/c1541_logic.sv $R/c1541/c1541_next.sv ../drive/obj/drive_k.v "$PWD/tb.cpp" > obj.log 2>&1 || { grep -i "error" obj.log | head; exit 1; }
cp ../../fw/build/fw_?.hex .
