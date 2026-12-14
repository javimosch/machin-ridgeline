# machin-ridgeline

A small Second World War air-combat game over a mountain island, written in [machin](https://github.com/javimosch/machin)
(MFL). Raiders come over the rim; shoot their wings off, and when yours goes, bail out. Native Linux binary.

**Status: spike.** One map, one aircraft a side, guns and flak (flak is scenery: it does not damage). No sound,
menus or missions. Tested only on Linux x86-64 with Intel graphics. Aircraft, markings, art and code are
original, apart from the reuse listed below; it is period flavour, not a simulation.

You fly it from behind and a little above, with the gunsight where the guns converge (450 m ahead); **C**
moves into the cockpit. A layer of low cumulus, after [machin-clouds](https://github.com/javimosch/machin-clouds),
lies between about 360 and 620 m: duck under it, climb through it or lose someone in it. It hides nothing from
the enemy pilots, who still see and shoot through it.

## Damage
Where a round lands matters. Three hits take a wing or the tail off; the aircraft then rolls and dives, and the
part falls away. A damaged aircraft trails smoke. Lose a wing above 40 m and you bail out by yourself.

## Bailing out (a spike: vacille outside Godot; needs vacille)
**E** bails out. You fall, the round canopy opens (Space pulls it sooner), and you hang from it:

| Where | Keys |
|---|---|
| parachute | left/right slip and turn, **Down** hauls on the risers for a soft landing |
| on foot | **Up** walk, **Shift** run, **Down** back, left/right turn |
| dinghy | **Up** paddle, left/right turn; step ashore in the shallows |
| any | **Enter** flies again |

A braced landing on gentle ground keeps him on his feet. A hard one, or a steep slope, ragdolls him; he gets
up if he is not too hurt. The sea puts him in a dinghy.

The pilot is modelled with forma, rigged with ossature and moved by elan. While he falls, and on a hard
arrival, he is vacille's character: its engine-free core (`src/core/`) on raw Jolt, in `src/pilot/pilot.cpp`.
vacille is a private project, so **a public clone builds without this part**: `build.sh` says so, the game
flies and fights as above, and there is no bailing out. With vacille and a built Jolt, point `VACILLE`, `JOLT`
and `JOLT_LIB` at them (`build-pilot.sh`).

What the spike found:
- **Works as is:** `World` is a small interface (about 110 lines on Jolt, angles need no sign flip), `Skin`
  maps an ossature rig with no overrides, and `take_over` / `release` hand him between clips and ragdoll.
- **Balance differs:** pushed at the chest on flat ground (`tests/stand.cpp`) he stays up to 55 N.s in all
  eight directions and falls from about 80. vacille's figures in Godot fall from 40. Not investigated.
- **One flat floor:** the core has no slopes. The adapter moves `ground_height` under him every tick while Jolt
  collides with the real terrain. His balance logic has not been tried standing on a slope.
- **Not the core's job:** canopy, dinghy, walking and touchdown damage are the adapter's; the parachute descent
  is a point mass posed from a clip, not ragdoll. Get-up and walking are elan's clips.

Not tested by hand: steering, bracing, walking, paddling and Enter (the same code paths run headless).

## Run
Needs [`machin`](https://github.com/javimosch/machin), a C and C++ compiler, OpenGL 3.3 and the OpenGL and X11 development headers.

```sh
./build.sh                                        # fetches raylib 5.0 into vendor/ on first run
./machin-ridgeline                                # fly
./machin-ridgeline --demo 20 --eject 40 --ditch --shot view.png   # autopilot, bail out over the river, one image
./test.sh                                         # headless: five minutes of simulated combat
```
Run from the repo root, or set `RIDGELINE_DATA` to it.

| Key | |
|---|---|
| arrows | pitch and roll (down pulls up) |
| A / D | yaw |
| W / S | throttle |
| space | fire |
| E | bail out |
| C | cockpit view / chase view |
| P | autopilot |

## Layout
- `src/world.src`, `src/game.src`: terrain, flight, guns, enemy pilots. No graphics, so tests run them headless.
- `src/hud.src`: gunsight and instruments.
- `src/scene_gl.h`, `src/shaders/`: sky, low clouds, land, sea, meshes, tracers.
- `models/scripts/`: the aircraft, pilot and cockpit as [forma](https://www.npmjs.com/package/forma-3d) scripts. The
  committed `models/*.mesh` and `pilot.skin` are built from them by `tools/planes.sh` and `tools/pilot.sh`; neither
  is needed to build the game.

## Reused from earlier spikes
- Sea: the wave simulation of [machin-ocean](https://github.com/javimosch/machin-ocean), whose compute shaders
  come unchanged from [directed-ocean](https://github.com/directed-games/directed-ocean) (MIT, see `LICENSE`).
- Clouds: the noise volume of [machin-clouds](https://github.com/javimosch/machin-clouds).

## Notices
The pilot's animation clips (in `models/pilot.skin`) were generated with elan, which drives NVIDIA's MotionBricks
SOMA model; the joint frames they rest on come from MotionBricks, Copyright (c) 2026 NVIDIA CORPORATION &
AFFILIATES, [CC-BY-4.0](https://creativecommons.org/licenses/by/4.0/), changed by retargeting to this pilot.
The aircraft, pilot and cockpit meshes are our own forma scripts' output.
