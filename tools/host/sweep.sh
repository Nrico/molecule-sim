#!/bin/bash
# sweep.sh SCENE FRAMES EVERYLINE "DEF1=a DEF2=b" ["..."] — build with -D overrides and print debug lines
sc=$1; fr=$2; ev=$3; shift 3
for cfg in "$@"; do
  defs=""; for kv in $cfg; do defs="$defs -D$kv"; done
  /usr/bin/clang++ -std=c++17 -O2 $defs -o run_t host.cpp ../../src/sim.cpp ../../src/gfx.cpp ../../src/scenes.cpp ../../src/scenes/*.cpp || exit 1
  echo "== $cfg"; ./run_t $sc $fr 0 /tmp | awk -v e=$ev 'NR%e==0'
done
