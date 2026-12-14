#!/bin/sh
# Build ./machin-ridgeline. Fetches raylib 5.0 (static) into vendor/ on first run.
set -e
cd "$(dirname "$0")"
RL=vendor/raylib-5.0_linux_amd64
if [ ! -f $RL/lib/libraylib.a ]; then
  mkdir -p vendor
  curl -fsSL https://github.com/raysan5/raylib/releases/download/5.0/raylib-5.0_linux_amd64.tar.gz | tar xz -C vendor
fi
mkdir -p build
machin encode src/world.src src/game.src src/pilot.src src/noise.src src/spectrum.src src/foam.src src/hud.src src/main.src > build/app.mfl
./build-pilot.sh
machin build build/app.mfl -o machin-ridgeline --cflags "-I$PWD/src -I$PWD/src/pilot -I$PWD/$RL/include" --ldflags "-L$PWD/$RL/lib -L$PWD/build" --static-link raylib
