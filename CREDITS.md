# Credits

## Car models

They were converted with `tools/build_cars.py`: resized, thinned out, split into moving parts, repaintable, with live gauges and
baked shading. The M4 also got new tires, and loose extras such as phones and cameras were left out of the SVJ.
They are for private, non-commercial use only.

| Car | Model | By | License |
|---|---|---|---|
| BMW M4 | [BMW M4 Widebody](https://sketchfab.com/3d-models/bmw-m4-widebody-wwwvecarzcom-a5687befab084efdba9a5c99a9a8ad4c) | vecarz | [CC BY-NC-SA 4.0](https://creativecommons.org/licenses/by-nc-sa/4.0/): the converted `m4.bin` is shared under the same license |
| Lamborghini SVJ | [Lamborghini Aventador SVJ Roadster](https://sketchfab.com/3d-models/lamborghini-aventador-svj-roadster-2b841cb8212c4cfea2a05a05bda35873) | VTDAT23 | [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) |
| Lamborghini Huracan EVO | [2019 Lamborghini Huracan Evo](https://sketchfab.com/3d-models/2019-lamborghini-huracan-evo-1e01bcc6aac94b6194979a542f7acd05), converted with `tools/build_huracan.py`; its twin-turbo kit was made for this project, and its doors are cut free by `tools/cars/huracan/doors.json` | Ddiaz Design | [CC BY-NC-SA 4.0](https://creativecommons.org/licenses/by-nc-sa/4.0/): the converted `huracan.bin` is shared under the same license |
| Jeep Trackhawk | [2018 Jeep Grand Cherokee Trackhawk](https://sketchfab.com/3d-models/2018-jeep-grand-cherokee-trackhawk-032f67b38e7c4302b9b05b1875077186) | Ddiaz Design | [CC BY-NC-SA 4.0](https://creativecommons.org/licenses/by-nc-sa/4.0/): the converted `trackhawk.bin` is shared under the same license |
| Ferrari Daytona SP3 (casino prize) | [Ferrari Daytona SP3](https://sketchfab.com/3d-models/ferrari-daytona-sp3-wwwvecarzcom-0e2db7979f52452f8705e3ae2068e99d) | vecarz | [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) |
| Porsche 911 GT3 R "Rexy" (casino prize) | [Porsche 992 GT3 R Rexy Skeleton](https://sketchfab.com/3d-models/porsche-992-gt3-r-rexy-skeleton-75bf8a8871c146048e5b42154e56cc8b) | VTX | [CC BY-NC-SA 4.0](https://creativecommons.org/licenses/by-nc-sa/4.0/): the converted parts are shared under the same license |
| McLaren 765LT | [Mclaren 765LT](https://sketchfab.com/3d-models/mclaren-765lt-wwwvecarzcom-2c9a88b5c2c845509cc18b2cfe631954) | vecarz | [CC BY-NC-SA 4.0](https://creativecommons.org/licenses/by-nc-sa/4.0/): changed from right-hand to left-hand drive; the converted `mclaren.bin` is shared under the same license |
| Porsche 911 GT2 RS | [Porsche 911 GT2 RS With Angle Eyes](https://sketchfab.com/3d-models/porsche-911-gt2-rs-with-angle-eyes-41419345868e406eaec8a271e33de3c1) | COOL601 | [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) |
| Nismo 400R, body and wheels | [1997 Nissan Skyline GT-R Nismo 400R (R33)](https://sketchfab.com/3d-models/1997-nissan-skyline-gt-r-nismo-400r-r33-48f158eaf3514ea7ab63030e50b033a3) | DisneyCars | [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) |
| Nismo 400R, cabin | Built by `tools/nismo.py`; its bucket seats are from the Porsche model above | this project, COOL601 | [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) (seats) |
| Mazda RX-7 VeilSide Fortune | [1997 VeilSide Fortune Mazda RX-7 FD Tokyo Drift](https://sketchfab.com/3d-models/1997-veilside-fortune-mazda-rx-7-fd-tokyo-drift-25c8f83edab0404db891436c537d7087) | VTDAT23 | [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) |
| 2018 NASCAR Camaro | [Nascar Camaro 2018, www.vecarz.com](https://sketchfab.com/3d-models/nascar-camaro-2018-wwwvecarzcom-449ad2cd67d14a688ec02e924b3a9101) | vecarz | [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) |

## Sounds

Steps, cards, chips, coins, glass, paper, clicks, claps and crashes (`unreal/Sounds`; `tools/unreal/sounds/list.txt` says which file is which) come from the npm package
[game-sound-effects](https://www.npmjs.com/package/game-sound-effects) 0.2.6, all [CC0](https://creativecommons.org/publicdomain/zero/1.0/): recordings by [Kenney](https://kenney.nl)
(casino, impact, RPG and UI audio) and by authors of [OpenGameArt](https://opengameart.org) and [Freesound](https://freesound.org) (through FSD50K).

The engine loops in `src/engines` were rebuilt from these Freesound recordings: each engine tone is
measured at a steady engine speed and played back without the background noise. Speeds with no clean
recording are estimated from the nearest one.

| Car in the game | Recording | By | License |
|---|---|---|---|
| BMW M4, engine and pops | Two recordings from outside the car supplied by the project owner; built by `tools/build_turns.py` | the player's own upload | not stated |
| Lamborghini SVJ, engine and pops | Two recordings from outside the car supplied by the project owner; same tool | the player's own upload | not stated |
| Lamborghini Huracan, engine and pops | Two recordings from outside the car supplied by the project owner; same tool | the player's own upload | not stated |
| Porsche 911 GT2 RS, engine and pops | Two recordings supplied by the project owner; same tool | the player's own upload | not stated |
| Nismo 400R, engine and pops | Two recordings supplied by the project owner; same tool | the player's own upload | not stated |
| Mazda RX-7, engine and pops | Two recordings supplied by the project owner; same tool | the player's own upload | not stated |
| NASCAR Camaro, engine and pops | Two recordings supplied by the project owner; same tool | the player's own upload | not stated |
| Nismo 400R, turbo and blow-off | [RB26 turbo flutter stututu](https://www.myinstants.com/en/instant/rb26-turbo-flutter-stututu-33089/), chosen by the player; cut up by `tools/build_flutter.py` and `tools/build_spool.py` | not stated | not stated |
| Exhaust pops, Trackhawk | [Audi R8 idling, revving, backfire](https://freesound.org/people/Jonas_Jocys/sounds/457733/) | Jonas_Jocys | [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) |
| City in the car park | [Ambience City Quiet Night Air Tone](https://freesound.org/s/427841/) | leonelmail | [CC0](https://creativecommons.org/publicdomain/zero/1.0/) |
| Tyres of passing traffic | [Traffic passing by on freeway](https://freesound.org/s/795499/) | nickeverest69 | [CC0](https://creativecommons.org/publicdomain/zero/1.0/) |
| Lorries and buses | [Orion VII bus engine idle](https://freesound.org/s/733370/) | chungus43A | [CC0](https://creativecommons.org/publicdomain/zero/1.0/) |
| Exhaust bangs, McLaren (`mclaren-*.wav`) | Cut from a clip of a 765LT supplied by the project owner; same tool | the player's own upload | not checked |
| Low boom under the pops (`boom-*.wav`) | synthesised by `tools/build_backfires.py` | this project | |
| McLaren 765LT | Two recordings, inside and outside the car, supplied by the project owner; built by `tools/build_765lt_sound.py`, which leaves the wind out | | not stated |
| Jeep Trackhawk | Two recordings, inside and outside the car, supplied by the project owner; their sources are not recorded here | | not stated |

## Scenery

Packed by `tools/bake_trees.py` and `tools/build_kit.py` into `src/scenery/kit.bin`. Everything here is CC0.

| Used for | From |
|---|---|
| Trees close to the road | Made from the same Fir Tree 01, Fir Sapling Medium and Tree Small 02 scans with `tools/grow_trees.py` and `tools/twig_sheets.py`, Poly Haven |
| Trees and bushes | [Fir Tree 01](https://polyhaven.com/a/fir_tree_01), [Fir Sapling Medium](https://polyhaven.com/a/fir_sapling_medium), [Tree Small 02](https://polyhaven.com/a/tree_small_02), [Shrub 04](https://polyhaven.com/a/shrub_04), Poly Haven |
| Canyon map: rock, soil and stone walls | [Rock Face 03](https://polyhaven.com/a/rock_face_03), [Cliff Side](https://polyhaven.com/a/cliff_side), [Rocks Ground 08](https://polyhaven.com/a/rocks_ground_08), [Dry Ground Rocks](https://polyhaven.com/a/dry_ground_rocks), [Rocky Trail](https://polyhaven.com/a/rocky_trail), [Broken Wall](https://polyhaven.com/a/broken_wall), Poly Haven (`src/scenery/canyon`) |
| Canyon map: gas stations | [Stacked Stone Wall](https://polyhaven.com/a/stacked_stone_wall), [White Stucco 02](https://polyhaven.com/a/white_stucco_02), [Floor Tiles 06](https://polyhaven.com/a/floor_tiles_06), [Box Profile Metal Sheet](https://polyhaven.com/a/box_profile_metal_sheet), [Concrete Floor Worn 001](https://polyhaven.com/a/concrete_floor_worn_001), [Cash Register 01](https://polyhaven.com/a/CashRegister_01), [Exterior Aircon Unit](https://polyhaven.com/a/exterior_aircon_unit), [Small LPG Tank](https://polyhaven.com/a/small_lpg_tank), [Korean Fire Extinguisher 01](https://polyhaven.com/a/korean_fire_extinguisher_01), [Security Camera 01](https://polyhaven.com/a/security_camera_01), [Wet Floor Sign 01](https://polyhaven.com/a/WetFloorSign_01), [Plastic Crate 01](https://polyhaven.com/a/plastic_crate_01), [Planter Box 01](https://polyhaven.com/a/planter_box_01), Poly Haven (`src/scenery/canyon/station.bin`) |
| Canyon map: rock faces | [Namaqualand Cliff 01](https://polyhaven.com/a/namaqualand_cliff_01), [Namaqualand Cliff 02](https://polyhaven.com/a/namaqualand_cliff_02), Poly Haven, packed by `tools/build_crags.py` |
| Canyon map: plants and boulders | [Shrub 02](https://polyhaven.com/a/shrub_02), [Shrub 03](https://polyhaven.com/a/shrub_03), [Wild Rooibos Bush](https://polyhaven.com/a/wild_rooibos_bush), [Searsia Lucida](https://polyhaven.com/a/searsia_lucida), [Grass Medium 01](https://polyhaven.com/a/grass_medium_01), [Namaqualand Boulder 02](https://polyhaven.com/a/namaqualand_boulder_02), [Namaqualand Boulder 03](https://polyhaven.com/a/namaqualand_boulder_03), [Namaqualand Boulder 06](https://polyhaven.com/a/namaqualand_boulder_06), [Dead Tree Trunk](https://polyhaven.com/a/dead_tree_trunk), Poly Haven |
| Road blocks, rocks | [Concrete Road Barrier](https://polyhaven.com/a/concrete_road_barrier), [Concrete Road Barrier 02](https://polyhaven.com/a/concrete_road_barrier_02), [Rock Face 02](https://polyhaven.com/a/rock_face_02), [Namaqualand Boulder 05](https://polyhaven.com/a/namaqualand_boulder_05), Poly Haven |
| Ground, road, concrete | [Asphalt 04](https://polyhaven.com/a/asphalt_04) and [Asphalt 02](https://polyhaven.com/a/asphalt_02) (4K, `src/scenery/road`), [Leafy Grass](https://polyhaven.com/a/leafy_grass), [Forest Ground 04](https://polyhaven.com/a/forest_ground_04), [Marble Cliff 05](https://polyhaven.com/a/marble_cliff_05), [Concrete Layers 02](https://polyhaven.com/a/concrete_layers_02), Poly Haven |
| Building fronts | Facade [001](https://ambientcg.com/view?id=Facade001), [006](https://ambientcg.com/view?id=Facade006), [018A](https://ambientcg.com/view?id=Facade018A), [019A](https://ambientcg.com/view?id=Facade019A), [020A](https://ambientcg.com/view?id=Facade020A), [021A](https://ambientcg.com/view?id=Facade021A), [023A](https://ambientcg.com/view?id=Facade023A), [025A](https://ambientcg.com/view?id=Facade025A), ambientCG |

Lamp posts, guardrail posts, sign gantries, jet fans, tunnel mouths and bridge piers were modeled for this game in Blender.

## Traffic

The cars, vans, buses and trucks come from two packs by [Comrade1280](https://sketchfab.com/comrade1280), both
[CC BY 4.0](https://creativecommons.org/licenses/by/4.0/):
[Generic passenger car pack](https://sketchfab.com/3d-models/generic-passenger-car-pack-20f9af9b8a404d5cb022ac6fe87f21f5) and
[Generic civil service vehicles pack](https://sketchfab.com/3d-models/generic-civil-service-vehicles-pack-8ff2a13f30914932a70c7950cfa58465).
The cars and the postal van were made paintable in any colour, pictures were made smaller, and simpler versions were made for
the distance. See `tools/build_fleet.py`.

The cab, axles and wheels of the semi are adapted from the fire truck in [gazebo_models](https://github.com/osrf/gazebo_models)
by Nathan Koenig, Ian Chen and Open Robotics, [CC BY 3.0](https://creativecommons.org/licenses/by/3.0/), recoloured and
repainted; the trailer was made for this game. See `tools/build_traffic.py`.

## Music

All from [OpenGameArt](https://opengameart.org), all [CC0](https://creativecommons.org/publicdomain/zero/1.0/), evened out in loudness by `tools/build_music.py`:
We Drove All Night (Holizna), Midnight Drive (Pro Sensory), Space City (MrAmogus), Synth Wave (Hitctrl), Midnight Cruiser (Ragnar Random),
Wednesday Night [Funk Fusion] (Pro Sensory), Funked Up (Joth), Down to Business (Zane Little Music), Rainy Forest and Cat Caffe (Snabisch), Since 2 A.M. (TAD), Chill Lofi (isaiah658).


The on-screen dash uses the typeface [Michroma](https://fonts.google.com/specimen/Michroma) (SIL Open Font License, `src/fonts/MICHROMA-LICENSE.txt`), after a drawing by the project owner. The menu uses [Barlow Condensed](https://github.com/jpt/barlow) (SIL Open Font License, `src/fonts/BARLOW-LICENSE.txt`).

The big map's road signs use [Overpass](https://github.com/RedHatOfficial/Overpass) Bold (SIL Open Font License, `tools/world/fonts/OVERPASS-LICENSE.txt`), made after the letters of real American road signs. The signs themselves are our own.

## Casino

The playing cards are Chris Aguilar's [Vectorized Playing Cards 1.3](https://totalnonsense.com/open-source-vector-playing-cards/) (LGPL 3.0), through the npm package [cardsJS](https://www.npmjs.com/package/cardsJS). The quiet music in the room is Cat Caffe by Snabisch (CC0), see Music. Everything else in the casino is made by `tools/unreal/casino_*`.

The voices of the dealers, the bartender, the cashier, the valet, the guards and the waiter are computer voices, no real people: [Kokoro-82M v1.0](https://huggingface.co/hexgrad/Kokoro-82M) by hexgrad (Apache 2.0), through the npm packages [kokoro-q8-shards](https://www.npmjs.com/package/kokoro-q8-shards) and [kokoro-js](https://www.npmjs.com/package/kokoro-js) (both Apache 2.0). What they say is our own: `tools/unreal/voices/lines.txt`.

## Houses

The houses are our own design, made by `tools/unreal/houses/`. Their furniture, plants, rocks, wood, concrete, cloth and skies are scans from [Poly Haven](https://polyhaven.com) (all CC0); the list of them is in `tools/unreal/houses/fetch.py`. The travertine slabs are drawn by our own script. The aquarium (`aquarium.py`): stones, ferns and bark are Poly Haven scans, the big silver fish is [Barramundi Fish](https://github.com/KhronosGroup/glTF-Sample-Assets/tree/main/Models/BarramundiFish) by Microsoft from the Khronos sample models (CC0); the neon tetras, angelfish, discus, driftwood and water plants are made by our own script.

## Steering wheels

The message formats in `src/force.js` were learned from the open Linux drivers for these wheels: hid-lg4ff, hid-logitech-hidpp and hid-pidff in the Linux kernel, [hid-fanatecff](https://github.com/gotzl/hid-fanatecff) and [hid-tmff2](https://github.com/Kimplul/hid-tmff2). No code was copied.
