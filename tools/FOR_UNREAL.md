# What the Unreal version can take over from here

For whoever works on the move to Unreal (`tools/unreal/PORT.md` on its own branch). Everything below is finished and in the browser game on this branch. Shapes are in metres, x right, y up, -z forward, the origin on the ground between the axles unless it says otherwise.

| What | Shapes | Numbers and rules (no three.js in them) |
|---|---|---|
| 45 rims | `src/rims/<id>.bin`, made by `tools/rims` (format: `tools/rims/README.md`). One file for each design; every size and depth is worked out from it by the rules in `src/rimShape.js` | `src/wheelFit.js`: what fits which car, and why not. `src/setups.js`: the ready setups |
| Five kinds of tires | drawn by `src/tireKit.js` from the pictures in `src/tires` | `src/tires.js`: what tires and stance do to the driving, used by `src/vehicle.js` and `fit()` in `src/cars.js`. Tests with numbers: `test/tires.test.js` |
| Body kits: Apex (M4), Updraft and Afterburner (McLaren) | `tools/widebody/<id>`; `build.py --fine` makes the dense version without the browser's limits (0.7 to 1.2 million triangles), one mesh for each material, carbon UVs in metres | `src/kits/list.js`: arches, spacers, weight, drag and downforce, and which of the car's own parts a kit replaces |
| Kits for more cars | `tools/widebody/kitlab/README.md`: measures a car, makes a first draft with one command, checks it | `tools/widebody/kitlab/cars/<car>.json` |
| Cabin colors | which triangles belong to which part: `src/interiors/<car>.bin` | `src/interiors/sets.js`: 16 sets, 11 materials with roughness and metalness |
| Cabin lights and buttons | places of strips, stars, lamps and buttons: `src/cabinLights.json`, `src/cabinButtons.json` | `src/cabinState.js` (what is on), `src/cabinMotion.js` (how buttons move and lights breathe) |
| Doors | which triangles go with which door, cuts and new shapes: `src/doors/<car>.bin`; hinge lines, handles, check straps: `src/doors/list.json` | `src/doorMotion.js`: how a door swings, stops and falls shut, and where any spot of it is meanwhile; how to get them out of the game's scene: `tools/doors/README.md` |
| Touchscreen | drawn by `src/screenDraw.js` | `src/screenPages.js`: what stands where on every page, and what a press does |
| Wheel forces | | `Feel`, `Rim` and `Guard` in `src/wheel.js` and `src/rimWorker.js`; `test/wheel.test.js` holds the numbers, with a simulated motor |

Things that are easy to get wrong:

- A tire that comes up past the arch goes up behind the fender at its full height. It must not be made smaller to fit.
- With no rims, tires or kit chosen, a car drives exactly as it did before. The driving model already in C++ matches that; `tires.js` and the sizes for each axle in `vehicle.js` come on top.
- Kits are drawn for a car 35 mm lower than the factory has it, in the body's own heights. `arch` in `list.js` says how much higher the middle of an opening is than the wheel's at the factory's height.
- Straight rims carry letters and are not mirrored for the right side of the car; swept ones are (`swept` in the file's header).
- The browser's shaders for carbon, metal and paint are only one way to draw these materials. The names and the color, roughness and metalness in the data are what counts.
