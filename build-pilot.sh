#!/bin/sh
# The pilot shim: C++ (vacille's core + Jolt) behind a C header, as build/libpilot.a.
# vacille is private and Jolt is large: both are used where they are, neither is copied here. Without them
# stub.c is built instead and the game is the flying half only.
set -e
cd "$(dirname "$0")"
VACILLE=${VACILLE:-$HOME/ai/vacille}
JOLT=${JOLT:-$HOME/ai/b-simu/vendor/JoltPhysics}
JOLT_LIB=${JOLT_LIB:-$HOME/ai/b-simu/build}
mkdir -p build
rm -f build/libpilot.a build/libJolt.a
if [ ! -f "$VACILLE/src/core/character.h" ] || [ ! -f "$JOLT_LIB/libJolt.a" ]; then
    echo "no vacille or libJolt.a (VACILLE, JOLT, JOLT_LIB): building without the pilot, so no bailing out" >&2
    ${CC:-cc} -O2 -c src/pilot/stub.c -o build/pilot.o
    ar rcs build/libpilot.a build/pilot.o
    ar rcs build/libJolt.a
    exit 0
fi
# the defines must be the ones libJolt.a was built with
g++ -std=c++17 -O2 -msse2 -mfpmath=sse -DJPH_OBJECT_LAYER_BITS=16 -DNDEBUG -I"$JOLT" -I"$VACILLE/src/core" \
    -c src/pilot/pilot.cpp -o build/pilot.o
ar rcs build/libpilot.a build/pilot.o
cp "$JOLT_LIB/libJolt.a" build/libJolt.a
