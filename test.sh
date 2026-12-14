#!/bin/sh
# Headless game simulation (no window).
set -e
cd "$(dirname "$0")"
mkdir -p build
machin encode src/world.src src/game.src tests/sim_test.src > build/sim.mfl
machin build build/sim.mfl -o build/sim
timeout 25 build/sim
./build-pilot.sh
machin encode src/world.src src/game.src src/pilot.src tests/eject_test.src > build/eject.mfl
machin build build/eject.mfl -o build/eject_test --cflags "-I$PWD/src/pilot" --ldflags "-L$PWD/build"
timeout 25 build/eject_test
