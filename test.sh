#!/bin/sh
# Headless game simulation (no window).
set -e
cd "$(dirname "$0")"
mkdir -p build
machin encode src/world.src src/game.src tests/sim_test.src > build/sim.mfl
machin build build/sim.mfl -o build/sim
timeout 25 build/sim
