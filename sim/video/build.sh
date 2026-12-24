#!/bin/bash
# next/video_c64.v alone
set -e
cd "$(dirname "$0")"; N=../../next
verilator --cc --exe --build -O3 --x-assign fast --x-initial fast -CFLAGS "-O3 -march=native" -Wno-fatal -Wno-lint -Wno-style -Wno-MULTIDRIVEN -DSIM -Wno-BLKANDNBLK --public-flat-rw \
  --top-module video_c64 -Mdir obj $N/video_c64.v $N/osd.v $N/hdmi/*.sv "$PWD/tb.cpp" > obj.log 2>&1 || { grep -i error obj.log | head; exit 1; }
