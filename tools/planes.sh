#!/bin/sh
# Rebuild the aircraft and cockpit meshes from their forma scripts.
set -e
cd "$(dirname "$0")/.."
FORMA=${FORMA:-$HOME/ai/defil/tools/forma/og_forma.sh}
W=$(mktemp -d /tmp/ridgeline-planes.XXXXXX)
trap 'rm -rf "$W"' EXIT
mesh() {  # script-name out [origin]
    name=$2; shift 2
    "$FORMA" "$W" eval --strict --scene --out "$name.glb" "$name.forma" >/dev/null
    python3 tools/glb2mesh.py "$W/$name.glb" "models/$name.mesh" "$@"
}
for side in ours theirs; do
    for part in body wingl wingr tail; do
        python3 models/scripts/fighter.py $side $part > "$W/${side}_$part.forma"
        case $part in wingl) at="0 -0.28 -3.0" ;; wingr) at="0 -0.28 3.0" ;; tail) at="-4.2 0 0" ;; *) at="" ;; esac
        mesh x ${side}_$part $at
    done
done
python3 models/scripts/fighter.py ours prop > "$W/prop.forma"; mesh x prop 4.45 0 0
python3 models/scripts/cockpit.py > "$W/cockpit.forma"; mesh x cockpit
