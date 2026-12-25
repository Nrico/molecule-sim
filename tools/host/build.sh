#!/bin/sh
# Builds the Mac harness from the same scene sources the board runs.
cd "$(dirname "$0")/../.." && /usr/bin/clang++ -std=c++17 -O2 -Wno-deprecated-declarations -o tools/host/run \
  tools/host/host.cpp src/sim.cpp src/gfx.cpp src/scenes.cpp src/scenes/*.cpp
