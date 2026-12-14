#!/bin/sh
# Headless game simulation (no window).
set -e
cd "$(dirname "$0")"
# the compiler: $MACHIN, else the one on PATH, else where `make install` puts it
MACHIN=${MACHIN:-$(command -v machin || echo "$HOME/.local/bin/machin")}
[ -x "$MACHIN" ] || { echo "no machin compiler: install it (github.com/javimosch/machin) or set MACHIN" >&2; exit 1; }
mkdir -p build
"$MACHIN" encode src/world.src src/game.src tests/sim_test.src > build/sim.mfl
"$MACHIN" build build/sim.mfl -o build/sim
timeout 25 build/sim
./build-pilot.sh
"$MACHIN" encode src/world.src src/game.src src/pilot.src tests/eject_test.src > build/eject.mfl
"$MACHIN" build build/eject.mfl -o build/eject_test --cflags "-I$PWD/src/pilot" --ldflags "-L$PWD/build"
if [ -f "${VACILLE:-$HOME/ai/vacille}/src/core/character.h" ]; then timeout 25 build/eject_test; else echo "no vacille: ejection tests skipped"; fi
