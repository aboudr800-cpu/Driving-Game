# Moving the whole game to Unreal

Decided: the entire game moves to Unreal Engine 5.8, played on a PC with an RTX 3080. The browser game stays as it is, for playing now and as the reference for how everything should drive and sound. The bar for the look is a photograph; `README.md` in this folder says how the forest corner reached it in Blender and what does the same job in Unreal.

Work in this order. Each step ends in something that can be driven, and nothing made in one step is thrown away in the next. Show the player each step running and write its frame rate down here.

**The target pictures are in `tools/unreal/target` (1 to 3).** The player sent them as the bar for quality; look at them before any work on the look, and hold the running game up against them. What to notice: tall old trunks standing close together with bare lower stems, dark gaps between them and pale misty sky behind; a thick carpet of brown needles right up to the white line; smooth damp asphalt that takes a soft sheen from the sky; paint so dark that only reflections draw the car's shape. They show how real it has to look, not that every road must be this dark.

## Working rules

- Work in the live editor and check on screen; do not write long code that has never been run.
- Do not render pictures in Blender any more. The game itself is the picture.
- The project goes in `unreal/` at the top of the repository, large files through Git LFS.
- Look for a good ready-made pack (Fab) before modelling common things such as guard rails, signs and pumps, and ask before anything that costs money.

## Where it stands

| Piece | State |
|---|---|
| Driving model, nine cars, all parts and tunes (`unreal/Source/ForARide/Driving`, plain C++) | Done and checked against the browser game, outside Unreal |
| Menu, garage and gauge (`UI/Sheet`, `UI/Hud`, `UI/Menu`: plain C++; `UI/RideOverlay`, `Game/RideScreen`, `Game/RideMood`: the Unreal side) | Drawn and checked on five shapes of screen outside Unreal (`unreal/Tests/Hud.cpp` also paints pictures of the screens). The gauge is a copy of the browser game's `gauge.js`: same shape, size and corner; do not restyle it. The Unreal side has never been compiled in Unreal. |
| Rims, tires, stance and fit (`Wheels/WheelFit`, `Wheels/WheelShape`: plain C++; `Game/RideWheels`, `unreal_wheels.py`: the Unreal side) | All 45 rims, 24 finishes and 5 tires of the browser game, in any size, with its rules of what fits. `match_wheels.mjs` and `match_shapes.mjs` hold rules and shapes against the browser game: the same. The meshes are built while the game runs, so every slider shows on the car. Not compiled in Unreal yet. The size is not yet written on the tire's wall |
| What tires, stance, ride height and kits do to the driving (`Wheels/Handling`, `Driving/CarPhysics`) | Done and checked: `match_driving.mjs` now drives with random rims, tires, heights and kits, and all drives end in the same place |
| Body kits: Apex (M4), Updraft and Afterburner (765LT) | `export_car.cjs m4+apex` saves a car with its kit on; it becomes a car of its own, `/Game/Cars/m4_apex`. The denser version (`build.py --fine` on the other branch, needs Blender) can replace it later |
| Forest, canyon and highway as maps to drive on (`RideMap`) | Done and checked outside Unreal. The canyon's town, station buildings and the forest's stops are not in it yet |
| Road and land shapes of all three maps (`World/RideMesh`, plain C++): asphalt, lines, land, bridges, rails, tunnels, one square of 64 m at a time | Done and checked outside Unreal: 9 thousand triangles a square, about 24 million for the whole forest |
| Where every trunk, tree, sapling, fern, rock, needle patch, twig and handful of pebbles stands (`World/RidePlants`, plain C++), and how many are drawn | Done and checked outside Unreal. At most 40 thousand trees, 14 thousand small plants and rocks and 18 thousand pieces of litter at once, a first guess for the RTX 3080 that has to be measured. The canyon has no streams or rock faces yet; the highway borrows the canyon's rules |
| Needle patches, twigs and pebbles as real shapes (`World/RideLitter`, plain C++) | Done and held up against the target pictures here. In Unreal, press MakeLitter on the `RideForest` |
| Materials of asphalt, lines, ground, concrete, stone, steel and litter, all wetted by one number (`unreal/Shaders/RideSurface.ush`, `unreal_materials.py`) | Done. The sums are checked here and held up against the target pictures; seen in Unreal on all three maps. Barriers and bridges have joints, rain streaks and tire scuffs (`Cast`), tunnels concrete rings with soot, on the highway cream panels as well (`Lining`, `MI_Lining_highway`), rock faces big cracks over fine grain (`Craggy`). Soil, moss and their patches are laid on from straight above, so they fade out where a bank gets steep (`Cliff` in `M_Land`), or they run down it in streaks. A pattern along the road must repeat within 64 m. After a change of shape in `RideMesh` that only shows in some places, `unreal_again.py <map> tunnels` or a few road points renews just those |
| The highway's mountains (`mountains.py`, once after `export_map.mjs`; `prepare.mjs maps` does it) | Rain and landslides carve valleys, ribs and gullies into the browser game's smooth hills, only far from roads, tunnels and the city. It is in `highway.ride` itself, so wheels, trees and eyes agree. After it the whole map has to be baked again (25 minutes). Far woods look like crowns, worked out one by one (`Canopy`, `Crown`), and from 110 m on the ground's patches come from a picture 487 m wide: hills far away show every pattern that repeats |
| Lamps that stay where they are: tunnels, rest areas, stops (`ARideLamps::Follow`) | They follow the camera's exposure part of the way (tags `RideTube`, `RideLot`, `RideStop`), or they are glow-worms at noon and glaring at night. In a tunnel the eye opens slowly and is dazzled on the way out (`ARideCar::Adapt`, `Ride.TunnelEv`). Towns light up the night around them: a little from afar, much more between their houses (`Townlit` in `RideMood`; `ARideCar::Skies` counts how much town stands within half a mile). The glass of street and road lamps hangs out of the head, so that a lit lamp is seen from far away. The tubes in a tunnel shine down, so at night its ceiling would be black: their bounce counts up to 3.4 times, and the lining gives off a little light of its own (`Tubes` in `MPC_Ride`, from `RideMood`) |
| The first seconds of a map (`ARideCar::Unveil`) | The picture stays dark, the menu apart, until the card has its materials ready, or one sees grey checkers |
| Dusk (`RideMood`) | Half the engine's ozone (`SetOtherAbsorptionScale`) and a little less red and blue in the picture: with the engine's own air the road turns purple |
| Rain on the road (`M_Splash` in `unreal_weather.py`) | A splash has a foot and six drops that fly apart, no two alike. The spray behind the tires is mist, not smoke: hardly any of the net of `T_SmokeBreak` in it. Behind clouds the sun is a light 16 degrees wide; its picture is switched off in wet asphalt and windows (`Mirrored` in `RideMood`) |
| Trees, saplings, ferns, mossy rocks, fallen trunks and stumps (`plant_parts.py`, `unreal_plants.py`) | A first forest of real scans is ready to be brought in; better packs are chosen in [MODELS.md](MODELS.md). Never seen in Unreal |
| Engine, backfire and turbo sound for nine cars, mixed in one block with simple tyre, road and wind noise (`Sound/CarSound`, `Sound/CarMixer`, `Sound/RideSound`) | Done and checked here: the engines against the browser game, the mix for pitch, loudness and cost. Never heard in Unreal. Rain, echo, knocks and voices are not ported |
| The nine cars: meshes, paint, glass, lamps, headlights, brake lights, steering wheel (`car_parts.py`, `unreal_cars.py`, `RideCar`) | Taken apart and measured here; seen in Unreal. What shines in a headlight and where its lenses and strips are says `headlights.json` for each car. Screens are black, and wipers, mirrors and the cockpit view are still to do |
| Level, sky, light, mist, camera look, three moods (`unreal_scene.py`) | Written, every name checked against Unreal's own list; the numbers are first settings |
| Test lap that drives itself and measures the frame rate (key F9, `Driving/AutoDrive`) | The driver is checked on all roads here |
| `unreal/ForARide.uproject`, `RideCar` (pawn, keys, controller, chase camera), `RideMapSubsystem`, `World/RideWorld` (its Bake button makes the shapes into Nanite meshes), `World/RideForest` (puts the plants round the camera while driving) | Written, never compiled or run. Start here |
| Steering wheel and force feedback (`Force/`: plain C++; `Force/WheelLoop` talks to Windows' DirectInput; `RideCar::Desk`; menu page Wheel) | `Rim` and `WheelGuard` are the browser game's, held against it by `match_force.mjs`. New: a loop of 1000 forces a second, the tires' answer to the hands worked out ahead (no delay at any frame rate), road grain, judder, anti-lock pulse, blows, parked weight. 715 checks with a simulated wheel (`unreal/Tests/Force.cpp`). WheelLoop compiles for Windows but has never run, and no real wheel has been tried: do that first, with Strength at 3 N·m. Settings in `Saved/Wheel.txt`. dinput8 and dxguid are new in Build.cs |
| On foot (`Foot/Walker`, `Foot/Doors`, `Foot/Camera`, `Foot/Steps`, `UI/FootView`: plain C++; `Game/RideFoot`: the Unreal side) | Out of the car by its real door and back in, walking, running, over rails, falling, the sound of steps on each ground, along in a friend's car (`FRideFoot::Friends` is empty until there is a network), a 3D phone with selfie side and live screen (`make_phone.py`, `unreal_phone.py`), and a big camera in the photo view. Checked here on all three maps with every car (`unreal/Tests/Foot.cpp`). The Unreal side has never been compiled. There is no person or hand to be seen yet: `Walker::Hand` and `Phone::Pose` say where a hand belongs |
| Doors that open (`Foot/Doors`; `export_car.cjs` cuts them free, `car_parts.py` makes `doorL`, `doorL_glass`, `gripL` (handle outside), `leverL` (inside), `strapL` and the same for R; `RideCar::Hang` hangs them) | The motion is the browser game's (`match_doors.mjs`: the same). New: handles that are pulled first (`door_handles.json`, then `make_doors.mjs`), and a door stops where a wall or rail is. Cars exported before this have to be made again: `node tools/unreal/prepare.mjs cars`, then `unreal_cars.py`. The Mustang's, McLaren's and Lamborghini's outer handles are part of the body skin, so those stay still |
| Police (`Police/`: plain C++; the browser's code it was made from is in `unreal/Reference/police`) | **Unreal's own since 30 December 2026**: who does what (`Chase::Jobs`, `InFront`, `Flank`), the levels and the cars (`Dispatch`). Players said the police were easy to escape, pushed them along from behind and did not arrest somebody who touched nothing. Now the closest car goes past and brakes them from in front, one on each side, one behind that never touches; every level does it. A police car has the player's power for its weight, and a little more, and the player's top speed plus 3, 7 or 12 percent, whatever is fitted. `unreal/Tests/Arrest.cpp` (its header says how) holds that: an undriven car has to be arrested every time; how often fast drivers get away is printed. `match_police.mjs` still compares roads, sight, touching and the driver at the wheel. Before that: Done and checked outside Unreal, for 1 to 5 players: `match_police.mjs` holds it against the browser game on highway and canyon (`... unreal/Data 2 20 ask highway` takes under two minutes), `unreal/Tests/Police.cpp` tries all three maps, several players and the network. The host runs it: `Join` each player, `Begin` or `Patrol`, then each step the players' cars, the traffic, `Chase::Step`; `Now().Pack` for the others, `PoliceNews::Unpack` and `Drift` there. In the game: `Police/Patrol` (when they come, the arrest, what is said; `unreal/Tests/Patrol.cpp`), `Police/Lights` and `Sound/Siren` (held against the browser's by `match_police_lights.mjs`), `UI/ChaseView`, `World/RidePolice` (their cars, LEDs, light on the trees, sirens, the nearest engine) and `Traffic::Company`, so that everybody makes room for them. Settings, Police: off, easy, medium, hard; it starts on hard. Never compiled in Unreal. |
| Suspension (`Wheels/Chassis`: springs, dampers, bars, height, toe and what they add up to; `UI/Menu`, page Suspension; `Game/RideRig`) | The sums and the page are done and checked outside Unreal (`unreal/Tests/Chassis.cpp`, `Tests/Hud.cpp`). Six dials, each front and rear, seven ready-made set-ups, saved for each car; Factory drives exactly like the browser game (`match_driving.mjs`). The page shows damper curves, the body settling after a bump, and the balance. `Game/RideRig` draws the car see-through on four posts that shake it, with coilovers, arms and bars that move with the dials (`make_chassis.py`, `unreal_chassis.py`). Its places were tried in a small picture here with the same numbers; the C++ itself has never been compiled in Unreal. The arms are the same double wishbones on every car, not each car's real ones. A friend's set-up is not sent yet |
| Playing together (`Net/Party`, `Net/Wire`, `Net/Mesh`, `Driving/Puppet`, `UI/CrewView`, the page Friends in `UI/Menu`: plain C++; `Game/RideLine`, `Game/RideParty`, `Game/RideCrew`: the Unreal side) | Rooms for five, by a code of six letters or a Steam invitation, without a server: every computer talks to every other. Shared: cars with all they wear, doors, people on foot and in each other's cars, traffic, police (chases, arrests, being rammed), map, weather, how much traffic, voices, names over cars. The host's computer runs traffic and police; when the host leaves, whoever has been there longest goes on with the same cars on the road. Everybody follows the host to another map. The plain part is tested by `unreal/Tests/Party.cpp`: four players on two maps over slow lines that lose 6 of 100 messages. Friends' cars are within .3 m at 75 mph, traffic and police likewise, about 85 kB/s from the host. **Never tried between two real computers, nor compiled in Unreal**; `Game/RideLine.cpp` was held against Valve's own headers. Steam takes the number 480, which is for trying things out, so friends seem to play Spacewar; `-RideUdp` goes without Steam. What friends hold is there too: their computer tells what their hands do five times a second, and `Foot/Habits` goes on with it here. Not there yet: their music, a word when somebody waves |
| Thunder, lightning and the sound of rain (`Sound/Storm`: plain C++; `Game/RideStorm`, `M_Bolt`) | In the weather Rain only (`rain` and `storm` in `Moods.json`). A bolt between clouds and hills, the sky lit up, thunder as late as it is far, rain on the road and drumming on the roof. Everybody in a room sees the same strike. Tested by `unreal/Tests/Storm.cpp`; never compiled in Unreal |
| The player's own person (the page You in `UI/Menu`, `Game/RidePerson`; `unreal_humans.py`, `humans.json`) | Guy or girl, each with six faces, eight kinds of hair, colours, beard or make-up, clothes, shoes, height; kept, sent to friends, shown beside the car while one chooses. The page is tested, and `Tests/People.cpp` checks stance and limbs. Seen in Unreal: people, hair, clothes by Epic from Fab (`outfits.py`, `HOME.md` step 5), a soft light on whoever poses. A new player starts as somebody drawn by lot. Make-up needs skins (`skin ...` in `Data/people.txt`) that the script does not make yet |
| The launcher (`tools/launcher`, Go; `tools/unreal/release.mjs`) | Friends get one small program that fetches the game and afterwards only the parts that have changed. Tested here from cutting to starting, over a line that breaks, with damaged files and with the power gone in the middle (`go test`). **Never tried: packing the game with Unreal, and the launcher on Windows** |
| Running in Unreal 5.8.4 on the RTX 3080 | The forest is built whole and can be driven. At 1920x1080 (the owner's screen) a minute's lap from point 600 past Timberline Gas makes 80 frames a second on average and 64 in the slowest hundredth, 0.1% late, with traffic and the car's lights on (29 December 2026), resolution chosen by the engine to hold 13 ms. The same lap made 95 and 87 the evening before, and the canyon 126 instead of 95 from point 1500: on some occasions the whole frame takes a fifth less time on this PC, with the same game. It is not heat, traffic, lamps, or which window is in front; the cause is not known, so compare settings only within one run (`r.Nanite.MaxPixelsPerEdge` is 1.3 since: the forest went from 74 to 80, the canyon from 95 to 103). The road was scanned for white lines at seven places: none. Round Lake Pier, West Shore and Pass Summit the mist thins so that the view is seen (`Air` of `RideForest`). DLSS is not used yet; DLSS 5 does not run on this card |
| The forest's stops: `fetch_props.py`, `stop_parts.py`, `more_parts.py`, `forest_stops.py`, then `unreal_stops.py` in the editor. `forest_stops.py` reads the map without stops (a copy kept as `unreal/Import/forest_plain.ride`) and writes `unreal/Data/forest.ride` | All nine stand, each with a photo spot (`photos` in `forest_stops.json`: where the car and the camera go). The orders `park x z yaw` and `eye x z h x z h` in `unreal/Saved/Do.txt` go there |
| Inside the gas stations (`Shop/`, `Foot/Habits`, `People/Rig`: plain C++; `Game/RideStore`, `Game/RideBody`: the Unreal side; things: `goods.py`, `fetch_people.py`, `make_people.py`, `make_brands.py`, `make_notes.py`, `make_store.py`, `fill_shops.py`, `unreal_store.py`) | Sliding doors, coolers that open, beer to take, pay for (or not) and drink, cigarettes, joints, a cash machine, money to show off. The rules are walked through in all three shops by `unreal/Tests/Shop.cpp` (690,000 checks). The Unreal side was only checked against stand-in headers. About 9,700 scanned products stand in a big shop, put there when one is near. The two men are MetaHumans and have to be made once (HOME.md). Who made what: [STORE_CREDITS.md](STORE_CREDITS.md). All of it, the two people as well, is loaded when the map opens: on the way to a shop it stopped the picture for 0.8 s. The clerk and the dealer wear every mesh `<Name>_Outfits*` there is: their blueprints keep only as many places for clothes as their first outfit had. Both are made once with the map, behind the black picture (`Welcome`), and only shown, moved and hidden after that: making them while one drives up cost up to 0.1 s |
| Traffic (`Driving/Traffic`, `World/RideTraffic`, `unreal_traffic.py`), stations, meetups, the canyon's town and the highway's city | In Unreal; `match_traffic.mjs` holds the traffic against the browser game's. No sound of other cars yet |
| Music (`Sound/Radio`, `UI/SongView`: plain C++; `RideCar::Tunes`, `Game/RideCrew`: the Unreal side; `Sound/minimp3.h` reads the files) | The browser game's twelve songs and the player's own MP3s (Documents/For a Ride/Music). K plays, J and ; change the song, - and = the loudness, O the driver's window; cross down on a controller. Friends hear it as it comes **out of that car**: one place in the world, bass through the metal, the rest through its windows, later and duller at the far ear, pitch bending as it goes by, some of it back from the road, and muffled by one's own closed car. Tested by `unreal/Tests/Radio.cpp` and `Tests/Party.cpp`; never compiled in Unreal, and never seen: the window going down into the door |

## Everything from the browser game

The player's rule (29 December 2026): **everything goes over to Unreal.** Looked through file by file on that day (`claude/brave-carson-oni6j4` at 930d770). All eight groups are written; **none of it has been compiled or seen in Unreal.** Look again whenever the browser game has changed.

| What | Where it is now | Checked here by |
|---|---|---|
| 1. The cabin: touchscreen with all its pages, buttons, lamps, ambient strips, stars, music | `Cabin/`, `Sound/Jukebox`; Unreal: `Game/RideInside` (hand, keys, music, sounds), `Game/RideCabin` (what one sees), `Game/RidePaint`; pieces cut out by `export_car.cjs`, materials in `unreal_cars.py` | `match_cabin.mjs` (1500 pages the same), `Tests/Cabin, Screen, Dash, Inside` |
| 2. From the seat: somebody at the wheel, paddles, real dials, wipers and rain on glass, mirrors, the driver's window | `People/AtWheel` (hands on the rim, feet on the pedals; the player's own person instead of the race driver and their suit), `Cabin/Dials` | `match_hands.mjs`, `Tests/AtWheel` |
| 3. Garage: engine tunes, eight bolt-on parts, twelve finishes, second colour, stripes, underglow, cabin colour, exhaust pops; new: forty paints, a colour mixer | `UI/Menu` (`Bench`, `Extra`, `Dress`), `RideCar::Wear`, `Shaders/RidePaint.ush` | `Tests/Hud`, `check_materials.py` |
| 4. Smoke, skid marks, fire, underglow, hazard lights, cones | `Effects/`, `Game/RideEffects`, `unreal_effects.py` | `match_effects.mjs`, `Tests/Effects` |
| 5. Echo, cars going by, the city's air, open window, the cabin's speakers | `Sound/Echo, Passing, Air, CarSpeakers` | `match_ambient.mjs`, `Tests/Ambient` |
| 6. Clock, sun, moon, stars, clouds, fog, rain, storm, snow, the full map | `World/Weather`, `RideMood::Sky`, `Game/RideFall`, `UI/MapView`, `unreal_weather.py`; the card Living on the page Drive | `match_weather.mjs`, `Tests/Weather, MapView` |
| 7. Every key and button can be changed, Forza layout, look back, start, next car, mute | `UI/Binds`, the page Controls | `Tests/Binds` |
| 8. YouTube on the car's screen, what is new, voice to cars nearby and five radio channels | `Game/RideTube` (Unreal's own browser), `UI/News` with `Config/News.txt`, `Sound/VoiceAir` | `Tests/Hud, Radio, Party` |

Left out on purpose or still open: the Mustang's other engine sound (`voice`); snow that settles on cars; the race driver's suit and helmet; the video shows only while one leans over to the screen.

Testers of the browser game said (29 December 2026): Easy and Medium police too easy, police on the hard shoulder, wind that sounds like hiss. Changed here and, for the browser game, on `claude/brave-carson-oni6j4` since 193979a (`src/police`, `src/audio.js`). `unreal/Reference/police` has the new version; one staged chase of 72 differs from it for a moment in how fast the second car may go.

The handling joins the newest work of both other branches (`unreal/Reference/README.md`). The Mustang GTD's model is on `claude/eager-thompson-csekv4`; the race driver and cabin lights are on `claude/brave-carson-oni6j4`.

[HOME.md](HOME.md) has the steps for the home PC. `node tools/unreal/prepare.mjs` makes all the files that are too big to keep here (maps, sounds, pictures, cars), and `unreal_all.py` builds everything inside Unreal from them.

Other people work on this game too. Before starting and before every push, look at what is new on this branch and on the branches of the browser game. On 28 December 2026 `claude/eager-thompson-csekv4` (734aed2) had gained tyre kinds, rims, wheel fitment and set-ups. With the standard wheels its cars drive exactly as the C++ does; `tires.js`, `wheelFit.js`, `rimKit.js` and the per-axle sizes in `vehicle.js` are still to be brought over, once that work has settled.

Things to know when importing:

- Cars: wheels spin about their own side axis for now; in the car's json `axle` says how they really lean, a little. Many unnamed materials are only `other`; look at paint, glass and rims first. Wipers, mirror glass and the driver's window are still part of the body.
- Sound: start all loops of a car at the same moment and keep them running while silent, or the blends drift apart. Loops go beyond the usual limits for pitch, and gain reaches 5.8 on the tuned Trackhawk, so scale all gains down together. The fixed filters of each view are listed as `eq` in `sounds.json` and are not in the recordings.
- Materials, before baking any land: `python tools/unreal/make_surfaces.py unreal/Import/Surfaces`, then in the editor's Output Log `py "<repository>/tools/unreal/unreal_materials.py"`. `Wet` in `MPC_Ride` wets the whole world: 0 dry, .42 damp as in the target pictures, 1 streaming; keep the grip (`SetWetness`) in step with it. `Age` on the asphalt goes from new to falling apart. First thing to check on screen: the wheel tracks shine a little more than the rest, and the light on the grain moves the right way when the sun does. A road is flat: `make_surfaces.py` takes the slow slope out of the asphalt scan's normals, or headlights draw a stripe across the road every 2 m.
- Land: place a `RideWorld`, leave Reach at 400 and press Bake; Reach 0 does the whole map and will take long. In the materials, U and V on asphalt are metres from the middle and along the road, and the second pair's U is metres outside the asphalt (below 0 on it), for gravel, dirt and moss. The finer bumps of soil and tarmac are the materials' job.
- Plants: place a `RideForest` and give each kind its Nanite models, foot at 0: `Old` is a tall trunk that is bare for its lower third, as in the target pictures; `Needles`, `Twig` and `Pebbles` fill themselves when MakeLitter is pressed. The ground's material has to be needles too: the patches cover about four fifths of it close to the road and nothing further than 14 m off. If the frame rate is short, lower `MostTrees` first: that thins what is far off, never what is close.
- Maps: `OnRoad` takes a lane, 1 next to the middle, below 0 the other way.

What the cars can do is worked out from the car as it is driven (`Wheels/Rating`, `unreal/Tests/Rating.cpp`), so the menu's power, weight, top speed, 0 to 60 and class follow every tune and part; there is no written-down table any more. The cars' figures in `unreal/Reference/cars.js` are the makers' (30 December 2026) and differ from the browser game's. So do two things in `vehicle.js`, marked there: downforce acts square to the way the car moves, and the rear has a firmer second spring; without them a wing made some cars faster and cost others 25 mph.

Run these after any change to the driving code or the maps (they need g++ or clang++; `unreal/Tests/Tour.cpp` drives every road of a map with one car):

```bash
node tools/unreal/match_driving.mjs
node tools/unreal/match_map.mjs unreal/Data
node tools/unreal/match_sound.mjs
node tools/unreal/check_world.mjs unreal/Data        # the road and land shapes, where everything stands, the needles, and the materials
python tools/unreal/check_materials.py               # after any change to the materials
```

## Speed

The target is 60 frames a second at 1440p on the RTX 3080 with DLSS Quality or Balanced, checked with `stat unit` and `ProfileGPU` at every step, never left for the end.

- The driving model takes about 0.3 ms for each second of driving, so it costs next to nothing. The road under the wheels comes from `RideMap`, not from collision meshes: leave collision off on land and trees.
- Close trees and rocks are Nanite; far ones too, with `Preserve Area` on for needles. Prefer real needle geometry to cut-out cards, which are slow in Nanite and in virtual shadow maps.
- If it is too slow, give up in this order: volumetric fog's grid size, virtual shadow map resolution, Lumen final gather quality, then the reach of ray-traced reflections. Keep the needles at the road's edge and the light in the air: they are what the player asked for.

## 1. One road and one car

- The forest road: `export_stretch.mjs 9705 270`, scans from `fetch_scans.py`, light, fog, needles and wet asphalt as listed in `README.md`. Nanite, Lumen with hardware ray tracing, volumetric fog, DLSS with Ray Reconstruction. A 3080 has no DLSS frame generation. This stretch lies on the canyon map near point 9748, so set `MapName` to `canyon` and `StartPoint` to about 9720.
- The black GT2 RS from `export_car.cjs gt2rs 0b0c0e`, clear-coat paint, turning wheels.
- Driving: open the project, let it compile, place a `RideCar`, give it the meshes and drive. Check on screen that the wheels roll and steer the right way.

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

`forest.ride` holds 35 miles of road with bridges, rails and lean. All nine cars have driven every road both ways in the C++ model without touching a barrier. Build what is seen from the same file, so that wheels and road always agree: the road from `Points()`, the land from `Land()`, finest near the road. `map_view.py` shows how the land, rock, trees and lake looked in Blender. Three gas stations and six meetup spots are marked in `spots.json` (from `forest_map.py`); The Lookout is built.

## 4. The canyon and the highway

- Canyon: `canyon.ride` holds its roads, tunnels, bridges, barriers and land; what grows where comes from `cover()` in `src/canyon.js` and from `src/digger.js`. The town's buildings and their walls still have to be added.
- Highway: `highway.ride` holds the 33 mile loop with its lanes, middle barrier, openings and rest area. What stands along it is in `src/highway.js` and `src/city.js`.
- Rebuild both with the forest map's materials, trees and light.

## 5. Traffic, weather and friends

**After pulling (30 December 2026): the traffic's cars have to be brought in again.** The coupe was built 4.5 degrees askew, so it drove at an angle and its wheels wobbled; the taxi and the service truck drove backwards. `src/scenery/traffic.bin` is right now: run `python tools/unreal/traffic_parts.py src/scenery/traffic.bin unreal/Import/City`, then `unreal_traffic.py` in the editor for those that drive and `unreal_city.py` for those that stand parked. It also throws away the two axles the coupe no longer has; without that they would go on being drawn.

- Traffic: `traffic.js`, `trafficModel.js`. Weather, time of day and clouds: `weather.js`, `scene.js`, `clouds.js`.
- Rooms, voices and music are there, see Playing together and Music above. **The player's rule (29 December 2026): this is a multiplayer game at its core.** Everything new has to work with several players: the host decides about traffic and police, each computer works out its own wheel's forces. YouTube in the dash needs its own answer.

## Money

`Money/Skills` (plain C++, `unreal/Tests/Money.cpp`), `UI/MoneyView`; stepped and shown by `Game/RideCar`. Near misses, drifts and jumps fill a pot with a multiplier; three seconds without a new one pay it out, a crash loses it. Fast driving pays a little by itself. Getting away from the police pays 1,000, 2,500 or 6,000 dollars, an arrest costs 1,000 and a quarter of the rest of the cash; the bank is safe, and the cash machines take cash now. Every number stands in `Pays`. A robot that never crashes makes 5,000 to 11,000 dollars an hour, so that racing can pay more. Not compiled in Unreal yet. To look at there: is the pot readable at speed, does it stay clear of the names of friends, does a push by the police not cost it too easily.

## The engine bay and the dyno

`Tune/Engine` (plain C++, `unreal/Tests/Engine.cpp`), `UI/DynoView` (the menu's page Dyno), kept in `Choices::Bays`. Twelve kinds of parts and a map (ignition at four places, boost, mixture, rev limit). Power is worked out from air, fuel, heat, knock and losses, for any car: `MotorOf` holds the nine engines and guesses a new one from its note and torque. As it came, an engine makes exactly what `Cars.inc` says, so nothing changes until a part goes on; the garage's tunes stay for whoever wants one press. After a change of parts the shop puts a safe map in, on purpose far from the best; every mix of car and parts wants slightly different ignition and mixture, so one has to measure. The chart shows only what has been measured. In the test the same M4 with the same parts runs the quarter mile in 9.85 s instead of 10.50 after an evening of tuning. Prices are shown, but everything is free for now, as the player decided on 30 December 2026. Not compiled in Unreal yet.

### Launch and drag strip

`CarSpec::Strip`, filled by `Bay::Finish`; without those parts it is neutral and `match_driving.mjs` still agrees with the browser game. Revs held on the line and a converter that lets a big turbo wake up, boost by gear, nitrous that flows by itself in its window, rear tires that want 95 °C (a burnout: gas and brake together) and the right pressure, a nose that comes up as far as the wheelie bar allows, a road that can be sticky (`Ground::Sticky`). `Race/DragStrip`: beams, pro and full tree, red lights, clocks at 60, 330, 660, 1000 and 1320 feet, a driver for the other lane, and strangers with random cars and builds (`Challenger`), as quick as one asks for. `unreal/Tests/Strip.cpp` prints what each setting does: a pro mod RX-7 runs 7.07 s with 30 % boost in first gear and 7.78 with all of it. Factory cars: M4 11.7 s, SVJ 10.2, Trackhawk 11.9, GT2 RS 10.0, 400R 11.9. Quickest so far about 7.0 s at 215 mph.

Still to do: the place itself, the tree and the slip on the screen, the parts to look at (slicks, wheelie bar, parachute), sound of the two-step, and everything in Unreal. Nothing of this has been compiled there yet.

## Street races

`Net/Race` (plain C++, `unreal/Tests/Race.cpp`), `UI/RaceView`, `Game/RideRace` (words, beeps, the finish line on the road), hooked into `Game/RideCar`: `Races` once a picture, `Hands` while the cars line up, `Keep` after every step. The browser game's `src/race.js` line by line: Enter (or Y / Triangle held; RB / R1 in the Forza layout) asks everybody within 300 ft, the same button joins within ten seconds; dark for a second, side by side at 60 mph, 3, 2, 1, Go; a sprint of 2, 5 or 10 miles (5 as a rule) or 1,000 ft ahead, chosen with \ or on the page Friends (`Choices::Race`); results and a rematch with the same button. On the highway everybody stays in the three lanes (`Race::Keep`): the shoulder by the barrier is closed until the finish. Every computer judges its own car and tells the others its time by the room's clock, so nobody needs to be the host.

The messages go as `Mail::Race`; older versions ignore them. `CarNow::bRaces` tells the host to leave a racer alone (`Patrol::Spare`, and `Leave` for friends); whoever is being chased cannot start or join a race. Bets are not made: `Money/Skills` and `Pockets` have the cash for them.

**Not compiled in Unreal yet.** The plain C++ is tested with up to five players over a slow line that loses messages. To look at on the PC: that it builds (`Game/RideRace.cpp` and the hooks in `RideCar.cpp` were only read and checked against stand-ins); the finish line and its banner by day and at night (`FRideRace::Show` says how bright, .45 and .03, a guess; the boards are `M_PoliceLed`); the beeps; two PCs through a whole race and a rematch.

## The race park

`tools/unreal/race_park.py` (15 seconds; `prepare.mjs racepark`) writes `unreal/Data/racepark.ride` and `racepark.json`, what stands there and where. A level quarter mile with a kilometre to stop, stands, tower, light masts and a return road; a circuit of 6.2 km with 16 corners and 44 m between its lowest and highest point: up through three fast sweepers, blind over an edge into a tight right and left, a banked bowl all the way round, a climb, flat out over a crest down to a hairpin, left-right-left and home; pits, a paddock and the road in from outside. `RideMap::DragLine`, `LaneOf`, `LapLine` and `Sticky` say where the races are. `unreal/Tests/Park.cpp` races on it and laps it: GT2 RS 2:17.7, 101 mph on average, 28 in the hairpin; careful Trackhawk 3:13. No traffic and no police there. The menu calls it Race Park and shows it once `/Game/Maps/Racepark` exists.

At home: `node tools/unreal/prepare.mjs racepark`, then `unreal_scene.py evening racepark 118 m4`, and bake as the other maps. Not seen in Unreal yet. Look first at: the strip's walls, whether road paint runs down the middle of the strip where there should be two lanes, the bowl's banking, trees that stand too close to the circuit. `racepark.json` places everything that is not built yet.

Still to build, in this order: the parts to look at (stands, tree, tower, boards, tire walls, pits); **the dyno in the paddock with the player's own car strapped on it, wheels turning, while the page Dyno is open** (the player asked for it: panels to the sides, so that one sees the car; the suspension's shaker in `Game/RideRig` shows how); racing the strip and the circuit in the game with opponents.

## Wished for next: a race park (30 December 2026)

The player and their friends want a map of its own with a drag strip and a circuit, races against computer drivers in random cars or against friends, and detailed drag builds. It is meant to be the main way to earn. Not started. A proposal:

- **The place.** One map, `racepark`: a quarter mile with burnout box, staging beams, tree, timing boards, shutdown area and return road; a circuit of about 2.5 miles with kerbs, run-off, walls and a pit lane; a paddock between them where one walks about, meets friends and picks a race. Stands, light masts and garages from scanned or modelled parts, as elsewhere.
- **Drag racing.** Pre-stage and stage by two beams, a tree with .5 and .4 s, red lights, reaction time, 60 feet, eighth mile, quarter mile and trap speed on a slip. Two lanes, best of one or three.
- **Opponents.** The driver of the police (`Police/Driver`) already knows racing lines, traffic and how well somebody drives: it becomes the racer. Cars drawn by lot from all nine with random tunes, kits, wheels and paint, some far stronger than they look; what is shown before a race is what one would see: the car, how it sounds, its last times.
- **Drag builds.** Street tire, drag radial, small tire, pro mod. Parts: slicks and narrow front wheels, wheelie bars, parachute, cage, stripped cabin, bigger engines, turbos, nitrous, transbrake, gearing. The driving model needs what makes a launch: heat in the tires, the sticky strip, side walls that wrinkle, front wheels in the air, power laid on by time or gear. All in plain C++ beside `Wheels/Rating`, held against real times slips.
- **Money.** An entry fee and a purse, side bets between friends, higher classes with bigger purses.
- **Street races are here** (30 December 2026, see "Street races" above). Bets in the game's cash can be added to them now. The race park below is ours: a place of its own, races against computer drivers, drag builds. What both need is made once: the countdown, who has won and the card with the other car's figures are in `Net/Race`; the purse is still to come.
- **Order.** 1 the launch and the strip as rules and physics, with tests; 2 the map's shape; 3 opponents; 4 the parts to look at; 5 the circuit; 6 races against friends (the host starts the tree, every computer times its own car).

## Wished for next: a casino

Asked for by the player and their friends on 30 December 2026. Not started, nothing decided yet; the player wants the game packed for friends first.

- What they asked for: a casino in the world that one drives up to, with games that are fun to play with friends, as real to look at as everything else.
- Ideas, to be agreed with the player before anything is built: on the highway map near the city, with a forecourt where friends' cars stand; blackjack, roulette and poker at tables one sits down at together, slot machines alone; bets in the game's own cash (`Has.Cash`, `Has.Bank` in `Foot/Habits`), never real money.
- What is there to build on: walking, sitting, sliding doors and counters (`Foot/`, `Shop/`), MetaHumans as dealers, notes in the hand, voices of people close by, rooms for five.
- How: the rules of every game as plain C++ with tests, as `Shop/` is. The host shuffles, spins and pays, so that everybody sees the same and nobody can bet what they do not have. `Net/Wire` needs new mail for it. The room is loaded with the map, or driving up to it stutters as the shops did.

## The casino

Its own branch until it is ready. So far the rules only: `Casino/` (plain C++, namespace `Ride::Casino`), tested by `unreal/Tests/Casino.cpp`. Nothing of it is in Unreal, on the net or on a screen yet.

- `Cards`: the cards, the shoe, and `Table`, which every game is built on. Whoever sits down turns cash into chips and gets it back when they get up (`Paid`). `Even()` says whether every dollar is accounted for. `Owed` is what somebody gets back when the host is suddenly gone, `Close` pays everything back.
- `Blackjack`: six packs, the dealer stands on 17, 3 to 2, insurance, double, split up to four hands. Played well the house keeps 0.4 %.
- `Roulette`: one zero, all 157 spots with their places on the felt. The house keeps 2.7 %.
- `Poker`: Texas Hold'em without a limit, with side pots.
- Decided by the player: bets have no maximum. It is a setting of the table that changes when somebody asks the dealer (`Table::Ask`), from the next hand on; what the dealer offers is in `Leasts`, `Mosts` and `Blinds`.
- To mind later: `FRideStore::Earn` stops at 1,000,000, so a big win would be cut off there. What is above it has to go to the bank, or the limit has to go.

## Who it is for

The game is for the player's close friends and is not sold (said on 28 December 2026), so models and scans that may not be used commercially are fine. Should that ever change: the BMW M4, Jeep Trackhawk and McLaren 765LT would need replacing (`CREDITS.md`), and real makers' names and badges need permission.

## Progress

Tuned at 1920x1080 on an RTX 3080 (the player's screen).

- White lines across the road: Nanite's own rasterizer (`r.Nanite.ComputeRasterization`) now and then leaves out a whole row of pixels where thin pieces meet, and the sky shone through. The mesh itself is closed. `RideMesh.cpp` (`Bed`) lays a second, coarse layer 2 cm under the asphalt. Anything thin with only sky behind it needs the same.
- `Pad` with round ends (`RideMap.h`): the road opens into a yard in a curve, and its paving starts at the road's own height, so it works on a slope too.
