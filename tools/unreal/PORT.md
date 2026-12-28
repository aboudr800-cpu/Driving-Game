# Moving the whole game to Unreal

Decided: the entire game moves to Unreal Engine 5.8, played on a PC with an RTX 3080. The browser game stays as it is, for playing now and as the reference for how everything should drive and sound. The bar for the look is a photograph; `README.md` in this folder says how the forest corner reached it in Blender and what does the same job in Unreal.

Work in this order. Each step ends in something that can be driven, and nothing made in one step is thrown away in the next. Show the player each step running and write its frame rate down here.

## Working rules

- Work in the live editor and check on screen; do not write long code that has never been run.
- Do not render pictures in Blender any more. The game itself is the picture.
- The project goes in `unreal/` at the top of the repository, large files through Git LFS.
- Look for a good ready-made pack (Fab) before modelling common things such as guard rails, signs and pumps, and ask before anything that costs money.

## 0. Which version to move

The newest cars and handling are not on this branch. `claude/eager-thompson-csekv4` adds the Mustang GTD, interiors and steering-wheel work; `claude/brave-carson-oni6j4` adds the race driver, cabin lights and a stronger sun. They clash with each other in 12 files, so ask the player which one they play and take `src/cars.js`, `src/vehicle.js`, `src/models` and `src/engines` from there.

## 1. One road and one car

- The forest road: `export_stretch.mjs 9705 270`, scans from `fetch_scans.py`, light, fog, needles and wet asphalt as listed in `README.md`. Nanite, Lumen with hardware ray tracing, volumetric fog, DLSS with Ray Reconstruction. A 3080 has no DLSS frame generation.
- The black GT2 RS from `export_car.cjs gt2rs 0b0c0e`, clear-coat paint, turning wheels.
- Driving: port `src/vehicle.js` (449 lines) to a C++ component with its own fixed step of 1/240 s, and `src/cars.js` to a data table. Do not use Unreal's own vehicle physics: the feel players know is in this file. It is a rigid body on four sprung wheels with a slip-based tyre, engine, gearbox and assists. Game space is metres, x right, y up, -z forward; Unreal is centimetres, x forward, y right, z up.
- `test/physics.test.js` says how the cars should accelerate, brake, corner and drift. Run the same inputs through both and compare the numbers.

## 2. Everything about driving

| What | Where it is now |
|---|---|
| Cameras, cockpit, mirrors, wipers, dash screens | `camera.js`, `cabin.js`, `dash.js`, `gauge.js`, `wipers.js`, `pane.js` |
| Engine, turbo and exhaust sound | `audio.js`, `turbo.js`, `overrun.js`, `src/engines` (loops named by car and engine speed, `-off` for slowing down), `src/pops` |
| Echoes off tunnels and rock | `echo.js` |
| Smoke, skid marks, flames | `effects.js`, `flames.js` |
| Keys, controller, steering wheel with force feedback | `input.js`, `binds.js`, `wheel.js`, `force.js`; the wheel can be reached directly in Unreal, without the browser's helper |
| All the other cars, garage, tunes, paint | `cars.js`, `garage.js`, `menu.js`, `src/models` |

## 3. The new forest map

`forest_land.py`, `forest_roads.py` (heights, bridges and lines in `roads.npz`) and `forest_map.py`, run in that order with a work folder. 35 miles of road, three gas stations and six meetup spots marked; none of those places is built. Heights go in as a landscape, roads as splines. Then build The Lookout first.

## 4. The canyon and the highway

- Canyon: heights and roads are in `src/scenery/canyon.bin`, read by `src/canyon.js`; what grows where comes from `src/digger.js`. `export_stretch.mjs` takes out stretches, not yet the whole map.
- Highway: `src/world.js` holds its shape, `src/highway.js` and `src/city.js` what stands along it. There is no exporter for it yet.
- Rebuild both with the forest map's materials, trees and light.

## 5. Traffic, weather and friends

- Traffic: `traffic.js`, `trafficModel.js`. Weather, time of day and clouds: `weather.js`, `scene.js`, `clouds.js`.
- Rooms for 5 players, voice, radio from friends' cars: `net.js`, `wire.js`, `players.js`, `voice.js`, `music.js`. The browser's way of connecting does not carry over. Use Unreal's own networking with Epic Online Services for rooms and voice. YouTube in the dash needs its own answer; own songs are simple.

## Before it is sold

The BMW M4, Jeep Trackhawk and McLaren 765LT models may not be used commercially (see `CREDITS.md`). They need replacing. Real makers' names and badges need permission too.

## Progress

Nothing has been run in Unreal yet.
