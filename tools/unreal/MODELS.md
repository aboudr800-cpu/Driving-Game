# Which models the forest uses

## The first forest: Poly Haven (CC0, free for anything)

`plant_parts.py` fetches these and `unreal_plants.py` brings them in, without an account and without any clicking: two tall pines whose lower third is bare trunk with dead stubs, as in the target pictures, two firs, three saplings, four ferns and six mossy rocks. Every needle is a real shape: 0.4 to 5.6 million triangles a tree. They stand still in the wind.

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
