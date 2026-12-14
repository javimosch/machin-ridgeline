# machin-ridgeline

A small cockpit air-combat game over a mountain island, written in [machin](https://github.com/javimosch/machin) (MFL).
Bandits come over the rim; shoot them down and don't hit the ground. Native Linux binary.

**Status: spike.** One map, one aircraft, one enemy type, a gun. No sound, menus or scoring beyond kills.
Tested only on Linux x86-64 with Intel graphics. Original game, art and code, apart from the reuse listed below.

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
