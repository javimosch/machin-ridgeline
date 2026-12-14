#!/bin/sh
# The pilot shim: C++ (vacille's core + Jolt) behind a C header, as build/libpilot.a.
# vacille is private and Jolt is large: both are used where they are, neither is copied here.
set -e
cd "$(dirname "$0")"
VACILLE=${VACILLE:-$HOME/ai/vacille}
JOLT=${JOLT:-$HOME/ai/b-simu/vendor/JoltPhysics}
JOLT_LIB=${JOLT_LIB:-$HOME/ai/b-simu/build}
[ -f "$VACILLE/src/core/character.h" ] || { echo "no vacille at $VACILLE (set VACILLE)" >&2; exit 1; }
[ -f "$JOLT_LIB/libJolt.a" ] || { echo "no libJolt.a in $JOLT_LIB (set JOLT, JOLT_LIB)" >&2; exit 1; }
mkdir -p build
# the defines must be the ones libJolt.a was built with
g++ -std=c++17 -O2 -msse2 -mfpmath=sse -DJPH_OBJECT_LAYER_BITS=16 -DNDEBUG -I"$JOLT" -I"$VACILLE/src/core" \
    -c src/pilot/pilot.cpp -o build/pilot.o
rm -f build/libpilot.a
ar rcs build/libpilot.a build/pilot.o
cp "$JOLT_LIB/libJolt.a" build/libJolt.a
