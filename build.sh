#!/bin/sh
# Build ./machin-ridgeline. Fetches raylib 5.0 (static) into vendor/ on first run.
set -e
cd "$(dirname "$0")"
# the compiler: $MACHIN, else the one on PATH, else where `make install` puts it
MACHIN=${MACHIN:-$(command -v machin || echo "$HOME/.local/bin/machin")}
[ -x "$MACHIN" ] || { echo "no machin compiler: install it (github.com/javimosch/machin) or set MACHIN" >&2; exit 1; }
RL=vendor/raylib-5.0_linux_amd64
if [ ! -f $RL/lib/libraylib.a ]; then
  mkdir -p vendor
  curl -fsSL https://github.com/raysan5/raylib/releases/download/5.0/raylib-5.0_linux_amd64.tar.gz | tar xz -C vendor
fi
mkdir -p build
"$MACHIN" encode src/world.src src/game.src src/pilot.src src/noise.src src/spectrum.src src/foam.src src/hud.src src/main.src > build/app.mfl
./build-pilot.sh
"$MACHIN" build build/app.mfl -o machin-ridgeline --cflags "-I$PWD/src -I$PWD/src/pilot -I$PWD/$RL/include" --ldflags "-L$PWD/$RL/lib -L$PWD/build" --static-link raylib
