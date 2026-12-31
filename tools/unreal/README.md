# Taking the game to Blender and Unreal

**The whole game is moving to Unreal. Start with [PORT.md](PORT.md)**, which has the order of work; this page has the tools and the look.

The goal is a game that could be mistaken for a photograph. These tools take real pieces of the canyon map out of the browser game, so that nothing about the roads has to be made twice.

```bash
node tools/unreal/export_stretch.mjs 9705 270 export     # a stretch of road: first point, metres, folder
npm run dev                                              # in a second window, for the next line
node tools/unreal/export_car.cjs gt2rs 0b0c0e export/car.glb
python tools/unreal/fetch_scans.py scans                 # about 2 GB of CC0 scans from Poly Haven
pip install bpy pillow numpy                             # Blender as a Python package
```

The forest corner, which sets the standard for everything else:

```bash
python tools/unreal/blender_scene.py export scans forest.png at=9748 width=1600 samples=110 forest=1 cliffs=0 fog=310 sunrel=-9 hdri=kloofendal_28d_misty_puresky_4k.hdr view=verge paint=0b0c0e wet=1 cracks=.1 exposure=1.4 fov=44
```

Use `width=640 samples=16` for a quick look, and `save=forest.blend` to open the scene in Blender. One picture needs 6 to 12 GB of memory.

## What the files hold

- `land-near`, `land-mid`, `land-far`: the ground at 0.5, 4 and 24 m. Corner colours say what grows there: red for trees, green for bushes, blue for red rock, alpha for how close the road is.
- `road`, `lines`, `walls`, `rails`: the asphalt with its real slope and lean. Its picture coordinates are in metres, across and along.
- `plants.json`: where every tree, bush and stone stands: x, y, z, turn, size.
- `stretch.json`: the road's middle line, lane and width, for driving and for traffic.

Everything is in metres with y up, measured from the road halfway along the stretch. In `plants.json` and `stretch.json`, Unreal's place in centimetres is (x, z, y) × 100.

## What makes the picture look real, and what does it in Unreal

| In Blender | In Unreal |
|---|---|
| Light that bounces between everything | Lumen with hardware ray tracing |
| Scanned trees, from a few hundred thousand to over a million polygons each close by; the game has about 26 thousand | Nanite meshes, placed by PCG or as instances from `plants.json` |
| Light hanging in the air | Exponential height fog with volumetric fog on, and a sun that casts volumetric shadows |
| Needles, twigs and bark as real shapes, straying over the white line | Nanite litter patches, placed along the road's edge |
| Damp asphalt with polished wheel tracks | A road material with the same three layers, reflections by Lumen |
| Clear coat on the car | The Automotive paint (clear coat) shading model |

## The first test in Unreal

One corner, one car, driven at speed on an RTX 3080. It is step 1 of the move in [PORT.md](PORT.md). Compare it with the Blender picture and write down the frame rate.

## The new map, once the corner holds up

- Tight, flowing roads through dense mountains and forest, made for driving fast and for drifting.
- Several meetup spots made for photographs, and gas stations.
- Everything at the standard of the forest corner. Nothing goes in that falls short of it.

Its land and roads come from `tools/forest_land.py`, `tools/forest_roads.py` and `tools/forest_map.py`, run in that order with a work folder; the last one draws the map and picks the places for meetups and gas stations. So far that is a plan with real heights and real roads: nothing has been built on it yet.

`map_view.py` stands anywhere in it and takes a picture with the scanned trees, rock and sky, for example from Lake Pier and over the hairpins below The Lookout (places as on the overhead picture, 0 to 1100 each way):

```bash
python tools/unreal/map_view.py map scans lake.png at=453,664 up=2.2 to=335,440,170 open=0 width=1600 samples=40 hdri=kloofendal_48d_partly_cloudy_puresky_4k.hdr
python tools/unreal/map_view.py map scans pass.png at=695,284 high=650 to=722,258,430 fov=40 sunrel=-110 open=0 width=1600 samples=40 hdri=kloofendal_48d_partly_cloudy_puresky_4k.hdr model=export/car.glb "car=Lookout Road,1690"
```

The five roads come to 35 miles. `forest_roads.py` writes them to `roads.npz` as smooth lines with heights and bridges: nothing is steeper than 14%, the tightest bend has a radius of 11 m, and every junction meets within 2 m of height. The gas stations and meetup spots are places on the map, not built yet.

## The highway and the canyon

Both get the same treatment afterwards: the forest corner's trees, ground, rock, road surface and light, with more models and small details to bring them to life. What is made for one map is used on all three.

### How the canyon and the highway are built

Run these in this repository, then the ones for Unreal in the editor (`py "<repository>/tools/unreal/<name>.py" ...`). Keep the map files as they were before a step (`unreal/Import/canyon_plain.ride`, `canyon_stops.ride`, `highway_plain.ride`): each step reads the one before it.

```bash
python tools/unreal/canyon_parts.py                                   # signs, pumps, diner and walls of the canyon's stops (more_parts.py: the forest's)
python tools/unreal/canyon_stops.py unreal/Import/canyon_plain.ride unreal/Import/canyon_stops.ride unreal/Import/StopParts/canyon_stops.json
python tools/unreal/make_sky.py                                       # the evening sky, worked out from how light goes through air; with a picture's name and `dusk` behind it, the sky just after sunset
node tools/unreal/export_city.mjs                                     # where the browser game has its towns
python tools/unreal/city_parts.py src/scenery/kit.bin unreal/Import/City            # 45 houses, lamps, traffic lights, the rest area's shop, and their pictures
python tools/unreal/traffic_parts.py src/scenery/traffic.bin unreal/Import/City     # the vehicles that stand parked, and those that drive
python tools/unreal/city_layout.py unreal/Import/canyon_stops.ride unreal/Data/canyon.ride unreal/Import/City canyon      # streets, houses, parked cars; walls go into the map file
python tools/unreal/road_layout.py unreal/Import/canyon_stops.ride unreal/Import/City canyon                              # tunnel lights; on the highway signs and lamps as well
```

The highway goes the same way from `highway_plain.ride`, with `casino_lot.py unreal/Import/highway_plain.ride unreal/Import/highway_casino.ride` before the rest, which then read `highway_casino.ride`; the players' houses get their lots on all three maps from `home_lots.py`, right before `city_layout.py` (HOME.md, "The houses"); its rest area comes out of `city_layout.py`. In Unreal: `unreal_plants.py canyon`, `unreal_scene.py evening canyon 3144 gt2rs`, `unreal_stops.py unreal/Import/StopParts/canyon_stops.json`, `unreal_city.py canyon`, then `Bake` on the level's `Land` with `Reach` 0. With `Patch` and `TownOnly` it makes only the land under a town again.

### Traffic

`Driving/Traffic` is the browser game's `src/traffic.js` and `src/backroad.js`: how other people drive, change lanes, turn off and react to being hit. `node tools/unreal/match_traffic.mjs <folder with the plain map files>` plays the same traffic in both and compares everybody's place; `unreal/Tests/Drivers.cpp` alone drives ten minutes round a map and looks for people in one another or off the road. `node tools/unreal/export_traffic.mjs` writes sizes, colours, outlines and lamps to `Driving/Traffic.inc`. `World/RideTraffic` draws it, with the meshes and materials of `unreal_traffic.py`; the player's car brings it along, on every map. `World/RideLamps` does the light under street and highway lamps: forty lights that go from post to post with the player (`posts` in `Moods.json` says how bright, 0 by day).

`unreal/Tests/Town.cpp` holds the drawn streets against what the wheels feel, and the walls against a car. `unreal/Config/Moods.json` is read afresh every time the weather changes, so light can be tuned while the game runs.

Car models marked non-commercial in `CREDITS.md` have to be replaced before the game is sold.
