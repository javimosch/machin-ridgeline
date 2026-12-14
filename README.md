# machin-ridgeline

A small cockpit air-combat game over a mountain island, written in [machin](https://github.com/javimosch/machin) (MFL).
Bandits come over the rim; shoot them down and don't hit the ground. Native Linux binary.

**Status: spike.** One map, one aircraft, one enemy type, a gun. No sound, menus or scoring beyond kills.
Tested only on Linux x86-64 with Intel graphics. Original game, art and code, apart from the reuse listed below.

## Ejection (a spike: vacille outside Godot)

**E** ejects (it also fires by itself when you are shot down more than 40 m up). Left and right steer
the canopy, **Down** flares just before touchdown, **Enter** flies again. The canopy opens by itself
after 1.5 s; Space pulls it sooner.

The pilot is modelled with forma, rigged with ossature, moved by elan, and between the seat and the
get-up he is vacille's character: its engine-free core
(`src/core/`) on raw Jolt, in `src/pilot/pilot.cpp`. vacille is private, so **this part builds only
where it is checked out** (`VACILLE`, `JOLT`, `JOLT_LIB` in `build-pilot.sh`).

The ground is the danger: predicted touchdown speed, slope and water are passed to vacille's
`danger()`, so he guards or curls, and a hard arrival costs health and legs.

What the spike found:
- **Works as is:** `World` is a small interface (about 110 lines on Jolt, angles need no sign flip),
  `Skin` maps an ossature rig with no overrides, ragdoll to skinned mesh to elan clip hand over cleanly.
- **Balance differs:** pushed at the chest on flat ground (`tests/stand.cpp`) he stays up to 55 N.s in
  all eight directions and falls from about 80. vacille's figures in Godot fall from 40. Not investigated.
- **One flat floor:** the core has no slopes. The adapter moves `ground_height` under him every tick
  while Jolt collides with the real terrain. His balance logic has not been tried standing on a slope.
- **Not the core's job:** parachute, water, touchdown damage and the canopy arm pose are the adapter's.
- **Get-up:** done by elan's clips here, not by vacille's own.

Not tested: flying the descent by hand (steering and flare), Enter to fly again, sound (there is none).

## Run
Needs `machin`, a C compiler, OpenGL 3.3 and the OpenGL and X11 development headers.

```sh
./build.sh                                        # fetches raylib 5.0 into vendor/ on first run
./machin-ridgeline                                # fly
./machin-ridgeline --demo 186.8 --shot view.png   # the autopilot flies for that long, then one image
./test.sh                                         # headless: five minutes of simulated combat
```
Run from the repo root, or set `RIDGELINE_DATA` to it.

| Key | |
|---|---|
| arrows | pitch and roll (down pulls up) |
| A / D | yaw |
| W / S | throttle |
| space | fire |
| P | autopilot |

## Layout
- `src/world.src`, `src/game.src`: terrain, flight, guns, enemy pilots. No graphics, so tests run them headless.
- `src/hud.src`: head-up display, radar and instruments.
- `src/scene_gl.h`, `src/shaders/`: sky with clouds, land, sea, meshes, tracers.
- `models/scripts/`: the aircraft and cockpit as [forma](https://www.npmjs.com/package/forma-3d) scripts. The
  committed `models/*.mesh` are built from them with `tools/glb2mesh.py`; forma is not needed to build the game.

## Reused from earlier spikes
- Sea: the wave simulation of [machin-ocean](https://github.com/javimosch/machin-ocean), whose compute shaders
  come unchanged from [directed-ocean](https://github.com/directed-games/directed-ocean) (MIT, see `LICENSE`).
- Clouds: the noise volume of [machin-clouds](https://github.com/javimosch/machin-clouds).
