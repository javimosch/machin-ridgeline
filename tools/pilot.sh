#!/bin/sh
# Rebuild models/pilot.skin: forma models him, ossature rigs him, elan moves him. Only needed to change him.
set -e
cd "$(dirname "$0")/.."
FORMA=${FORMA:-$HOME/ai/defil/tools/forma/og_forma.sh}
OSSATURE=${OSSATURE:-$HOME/ai/ossature/build/ossature}
ELAN=${ELAN:-$HOME/ai/elan/build/elan}
W=$(mktemp -d /tmp/ridgeline-pilot.XXXXXX)
trap 'rm -rf "$W"' EXIT
python3 models/scripts/pilot.py > "$W/pilot.forma"
"$FORMA" "$W" eval --strict --scene --out pilot.glb pilot.forma
"$OSSATURE" rig "$W/pilot.glb" -o "$W/rigged.glb"
"$ELAN" make models/poses/chute.pose:0.6 -o "$W/chute"
"$ELAN" make --from lie_back stand -o "$W/back"
"$ELAN" make --from lie_front stand -o "$W/front"
"$ELAN" make stride_l@0.5:0.6 stride_r@1.1:0.6 stride_l@1.7:0.6 stride_r@2.3:0.6 stride_l@2.9:0.6 -o "$W/walk"
"$ELAN" make --from sit_floor sit_floor:0.6 -o "$W/sit"
"$ELAN" make wave_out wave_in:0.6 wave_out:0.6 wave_in:0.6 stand -o "$W/wave"
for c in chute back front wave walk sit; do "$ELAN" retarget "$W/$c" "$W/rigged.glb" -o "$W/p_$c"; done
python3 tools/glb2skin.py models/pilot.skin "$W/rigged.glb" chute="$W/p_chute.glb" back="$W/p_back.glb" front="$W/p_front.glb" wave="$W/p_wave.glb" sit="$W/p_sit.glb" walk="$W/p_walk.glb:loop"
