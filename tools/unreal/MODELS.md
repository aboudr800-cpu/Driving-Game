# Which models the forest uses

## The first forest: Poly Haven (CC0, free for anything)

`plant_parts.py` fetches these and `unreal_plants.py` brings them in, without an account and without any clicking: three tall pines whose lower third is bare trunk with dead stubs, as in the target pictures, five firs and pines to fill the dark between them, four young ones, four ferns, six mossy rocks, two fallen trunks and two stumps. After a change here: `node tools/unreal/prepare.mjs plants`, then `unreal_all.py` again; a level that is there already gets the new models too. Every needle is a real shape: 0.4 to 5.6 million triangles a tree. They stand still in the wind. The canyon has its own: `canyon_plants.py src/scenery/canyon unreal/Import/CanyonParts`, then `plant_parts.py unreal/Import/Plants unreal/Import/CanyonParts canyon` for the bigger bushes, then `unreal_plants.py canyon`.

The packs below are the next step up: more shapes, any age, and wind. A kind whose folder in `/Game/World/Models` holds other models is left alone by `unreal_plants.py`; take our own out of it then.

Chosen against the target pictures in `target/`. All of these are free too. The game is only for close friends, so models that forbid selling would do as well. Prices and terms were looked up on 28 December 2026: look again when adding one. Take them only from the pages below, never from copies elsewhere.

## Trees: Epic's Megaplants (Fab Standard License)

They need an Epic Games account. On each page press Add to My Library, then bring them in from Fab inside Unreal. First switch on the plugins Procedural Vegetation Editor (experimental) and Nanite Foliage, as the pages ask.

| Kind in `RideForest` | Model | How |
|---|---|---|
| `Old` | [Baltic Pine](https://www.fab.com/listings/a2b04e81-5075-479f-a9d2-4940022f330a) | The tall trunk with a bare lower stem that stands in every target picture. Make 4 or 5 old ones of 27 to 42 m without green branches on the lower third, and 1 or 2 with dead stubs |
| `Old`, a few | [Dead Pine](https://www.fab.com/listings/bc9e4e89-fcf4-4be6-b0f0-8b37395a72de) | One among eight |
| `Tree` | [Norway Spruce](https://www.fab.com/listings/f87364c9-10a2-4834-8566-a0291c717758), [Nordmann Fir](https://www.fab.com/listings/6fa638b3-ebe7-4ebb-b560-07c6d73138c7) (check that it comes without decorations) | The dark filling between the trunks, 11 to 26 m, 5 shapes |
| `Young` | [Baltic Pine Saplings](https://www.fab.com/listings/ae732b47-14db-422e-b11d-c93537cb5165), small spruces from the pack above | 1 to 5.5 m, 5 shapes |

Export each tree from the vegetation graph as a standard static mesh, foot at 0: `RideForest` draws static meshes. That gives up the wind that comes with skeletal ones; if still trees look dead, `RideForest` has to learn to draw instanced skeletal meshes, after the frame rate is known. Set Shape Preservation to Voxelize on the trees and compare with Preserve Area, for looks and for speed.

## Ferns, rocks and ground: Megascans on Fab

Epic has made the library free again since November 2026; check that a page says Free. Search Fab for sellers Quixel and the names: Bracken Fern (`Fern`), Mossy Forest Boulder, Forest Boulder, Forest Rock (`Rock`, 6 shapes), Pine Forest Floor and Fallen Pine Needles (the land's material under the trees), and a mossy cliff for the slopes that are still bare.

## Made here

`World/RideLitter` makes the needles, twigs and pebbles, since no pack fits the way they lie in the target pictures: curled bits of 2 to 9 cm that thin out towards the white line. Press MakeLitter on the `RideForest`.

## Better cars: Sketchfab, for later: the player wants the outside first (looked up on 29 December 2026)

Free downloads with a free account. Not brought in yet, and only judged by their preview pictures: open each one before choosing it. The license is what the uploader says; some of these may come from other games or shops, so they are for playing with close friends only, never for passing on or selling.

| Car | Now, triangles | Candidate | Triangles | Look out for |
|---|---|---|---|---|
| gt2rs | 243k | [6f0a24fc290a4b6c9e4f5f495dbe9208](https://sketchfab.com/3d-models/6f0a24fc290a4b6c9e4f5f495dbe9208) | 643k | the first to try: it stands in the first scene and has no body kit |
| svj | 361k | [2b841cb8212c4cfea2a05a05bda35873](https://sketchfab.com/3d-models/2b841cb8212c4cfea2a05a05bda35873) | 1275k | the Roadster, 130 pictures; the coupe 2b46e077b12b41cd96b6c57f8f54be89 (1100k) wears a livery |
| nismo | 291k | [b2f9f4aa2c7b4cd9a71471641a2dcace](https://sketchfab.com/3d-models/b2f9f4aa2c7b4cd9a71471641a2dcace) | 784k | or 9cfbe4727b7f4af0a11772687c4a1f59 (1164k, but few materials) |
| rx7 | 379k | [6ea4245c67c1438189fe37ca91516d78](https://sketchfab.com/3d-models/6ea4245c67c1438189fe37ca91516d78) | 650k | lamps stand up; not for commercial use |
| m4 | 389k | [8704e302e4214c849bc607edb294be8a](https://sketchfab.com/3d-models/8704e302e4214c849bc607edb294be8a) | 1492k | the Apex kit is cut to fit the old model and has to be fitted again |
| mclaren | 267k | [cc1876d0179b42aeb31e004c01a857da](https://sketchfab.com/3d-models/cc1876d0179b42aeb31e004c01a857da) | 1953k | the same for Updraft and Afterburner |
| trackhawk, nascar, gtd | | nothing clearly better found | | keep ours |

A new model must keep the size, wheel positions and driving of the old one (`car_parts.py` measures them), and rims, tires, paint and ride height must still work.

## Along the road

Poly Haven (CC0, fetched like the plants): `modular_electricity_poles`, `street_lamp_01`, `street_lamp_02`, `concrete_road_barrier`, `modular_chainlink_fence`, `utility_box_01`, `namaqualand_cliff_01` and `_02`, `boulder_01`, `dead_tree_trunk`, `dead_tree_trunk_02`, `tree_stump_01` and `_02`, `root_cluster_01`, `shrub_01`, `shrub_04`, `grass_medium_01`, `moss_01`, `bark_debris_01`. It has no steel guard rail and no road signs. On Fab there are packs with rails and signs (Road Essentials, Roads Props Kit), prices not checked: ask before anything that costs money.
