# Credits

## Car models

They were converted with `tools/build_cars.py`: resized, thinned out, split into moving parts, repaintable, with live gauges and
baked shading. The M4 also got new tires, and loose extras such as phones and cameras were left out of the SVJ.
They are for private, non-commercial use only.

| Car | Model | By | License |
|---|---|---|---|
| BMW M4 | [BMW M4 Widebody](https://sketchfab.com/3d-models/bmw-m4-widebody-wwwvecarzcom-a5687befab084efdba9a5c99a9a8ad4c) | vecarz | [CC BY-NC-SA 4.0](https://creativecommons.org/licenses/by-nc-sa/4.0/): the converted `m4.bin` is shared under the same license |
| Lamborghini SVJ | [Lamborghini Aventador SVJ Roadster](https://sketchfab.com/3d-models/lamborghini-aventador-svj-roadster-2b841cb8212c4cfea2a05a05bda35873) | VTDAT23 | [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) |
| Jeep Trackhawk | [2018 Jeep Grand Cherokee Trackhawk](https://sketchfab.com/3d-models/2018-jeep-grand-cherokee-trackhawk-032f67b38e7c4302b9b05b1875077186) | Ddiaz Design | [CC BY-NC-SA 4.0](https://creativecommons.org/licenses/by-nc-sa/4.0/): the converted `trackhawk.bin` is shared under the same license |
| McLaren 765LT | [Mclaren 765LT](https://sketchfab.com/3d-models/mclaren-765lt-wwwvecarzcom-2c9a88b5c2c845509cc18b2cfe631954) | vecarz | [CC BY-NC-SA 4.0](https://creativecommons.org/licenses/by-nc-sa/4.0/): changed from right-hand to left-hand drive; the converted `mclaren.bin` is shared under the same license |

## Sounds

The engine loops in `src/engines` were rebuilt from these Freesound recordings: each engine tone is
measured at a steady engine speed and played back without the background noise. Speeds with no clean
recording are estimated from the nearest one.

| Car in the game | Recording | By | License |
|---|---|---|---|
| BMW M4, idle | [BMW M4 starting and revving](https://freesound.org/people/Andreabarata/sounds/335345/) | Andreabarata | CC0 |
| BMW M4, revs | [BMWM3_01](https://freesound.org/people/ikbenraar/sounds/415276/), [BMWM3_02](https://freesound.org/people/ikbenraar/sounds/415275/) | ikbenraar | [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) |
| Lamborghini SVJ | Two recordings of one run, inside and outside the car, supplied by the project owner; their sources are not recorded here | | not stated |
| Lamborghini SVJ, idle and below 2,500 rpm | Two more recordings supplied by the project owner, one at idle and one revving at a standstill; built by `tools/build_svj_idle.py` | | not stated |
| Lamborghini SVJ, 3,000 rpm and up | Measured from two dyno pulls in [Lambo V12 makes 90 NA AWHP](https://archive.org/details/youtube-7ScsSB4NHfk) (Fluid MotorUnion); built by `tools/build_svj_dyno.py` | archived YouTube video | none stated: for private play among friends only |
| Exhaust pops, M4 and Trackhawk | [Audi R8 idling, revving, backfire](https://freesound.org/people/Jonas_Jocys/sounds/457733/) | Jonas_Jocys | [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) |
| Exhaust bangs, SVJ (`svj-*.wav`) | Single bangs cut from [Aventador SVJ shoots flames](https://archive.org/details/youtube-JFLOLORL7f8) (Chindackenese) and [Gintani twin turbo Lamborghini Aventador SVJ revving](https://archive.org/details/youtube-4jUOczdq2YA) (502 Supercars); built by `tools/build_backfires.py` | archived YouTube videos | none stated: for private play among friends only |
| Exhaust bangs, McLaren (`mclaren-*.wav`) | Cut from a clip of a 765LT supplied by the project owner; same tool | the player's own upload | not checked |
| Low boom under the pops (`boom-*.wav`) | synthesised by `tools/build_backfires.py` | this project | |
| McLaren 765LT | Two recordings, inside and outside the car, supplied by the project owner; built by `tools/build_765lt_sound.py`, which leaves the wind out | | not stated |
| Jeep Trackhawk | Two recordings, inside and outside the car, supplied by the project owner; their sources are not recorded here | | not stated |

## Scenery

Packed by `tools/bake_trees.py` and `tools/build_kit.py` into `src/scenery/kit.bin`. Everything here is CC0.

| Used for | From |
|---|---|
| Trees and bushes | [Fir Tree 01](https://polyhaven.com/a/fir_tree_01), [Fir Sapling Medium](https://polyhaven.com/a/fir_sapling_medium), [Tree Small 02](https://polyhaven.com/a/tree_small_02), [Shrub 04](https://polyhaven.com/a/shrub_04), Poly Haven |
| Road blocks, rocks | [Concrete Road Barrier](https://polyhaven.com/a/concrete_road_barrier), [Concrete Road Barrier 02](https://polyhaven.com/a/concrete_road_barrier_02), [Rock Face 02](https://polyhaven.com/a/rock_face_02), [Namaqualand Boulder 05](https://polyhaven.com/a/namaqualand_boulder_05), Poly Haven |
| Ground, road, concrete | [Asphalt 04](https://polyhaven.com/a/asphalt_04), [Leafy Grass](https://polyhaven.com/a/leafy_grass), [Forest Ground 04](https://polyhaven.com/a/forest_ground_04), [Aerial Rocks 02](https://polyhaven.com/a/aerial_rocks_02), [Concrete Layers 02](https://polyhaven.com/a/concrete_layers_02), Poly Haven |
| Building fronts | Facade [001](https://ambientcg.com/view?id=Facade001), [006](https://ambientcg.com/view?id=Facade006), [018A](https://ambientcg.com/view?id=Facade018A), [019A](https://ambientcg.com/view?id=Facade019A), [020A](https://ambientcg.com/view?id=Facade020A), [021A](https://ambientcg.com/view?id=Facade021A), [023A](https://ambientcg.com/view?id=Facade023A), [025A](https://ambientcg.com/view?id=Facade025A), ambientCG |

Lamp posts, guardrail posts, sign gantries, jet fans, tunnel mouths and bridge piers were modeled for this game in Blender.

## Traffic

The sedan, hatchback, SUV, pickup and van, and the cab, axles and wheels of the semi, are adapted from the vehicles in
[gazebo_models](https://github.com/osrf/gazebo_models) by Nathan Koenig, Ian Chen and Open Robotics,
[CC BY 3.0](https://creativecommons.org/licenses/by/3.0/). They were recolored and repainted (the van was an ambulance, the
semi's cab came from a fire truck), interiors were removed, and the trailer was made for this game. See `tools/build_traffic.py`.

## Music

All from [OpenGameArt](https://opengameart.org), all [CC0](https://creativecommons.org/publicdomain/zero/1.0/), evened out in loudness by `tools/build_music.py`:
We Drove All Night (Holizna), Midnight Drive (Pro Sensory), Space City (MrAmogus), Synth Wave (Hitctrl), Midnight Cruiser (Ragnar Random),
Wednesday Night [Funk Fusion] (Pro Sensory), Funked Up (Joth), Down to Business (Zane Little Music), Rainy Forest and Cat Caffe (Snabisch), Since 2 A.M. (TAD), Chill Lofi (isaiah658).


The on-screen dash uses the typeface [Michroma](https://fonts.google.com/specimen/Michroma) (SIL Open Font License, `src/fonts/MICHROMA-LICENSE.txt`), after a drawing by the project owner.