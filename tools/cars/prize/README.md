# The casino's prize cars

Sent by the player on 30 December 2026, for the casino. Both are in the game since then (`prize_cars.py`, `Casino/Prize`, figures looked up in `Driving/Cars.inc`). The player sends the engine sounds later; until then they borrow others'. Not checked in Unreal.

| File | Car | From | Triangles | Size, metres (width, height, length) |
|---|---|---|---|---|
| `ferrari_daytona_sp3.glb` | Ferrari Daytona SP3 | [vecarz, Sketchfab](https://sketchfab.com/3d-models/ferrari-daytona-sp3-wwwvecarzcom-0e2db7979f52452f8705e3ae2068e99d), CC BY 4.0 | 2,208,492 | 2.38 with mirrors, 1.14, 4.68 |
| `porsche_992_gt3_r_rexy.glb` | Porsche 911 GT3 R (992), number 77, "Rexy Skeleton" | [VTX, Sketchfab](https://sketchfab.com/3d-models/porsche-992-gt3-r-rexy-skeleton-75bf8a8871c146048e5b42154e56cc8b), CC BY-NC-SA 4.0 | 469,988 | 2.06, 1.25 with the wing, 4.77 |

The same shapes, materials and pictures as in the files the player sent (243 and 80 MB), only packed with Draco because GitHub takes no file over 100 MB. Positions are kept to a twenty-fifth of a millimetre. `unpack.mjs` makes plain files again.

**Which one is on the stage** (the player's wish, 30 December 2026): one at a time, drawn at random anew each day.

- Drawn from the date alone, so that friends in one casino see the same car and starting the game again changes nothing. It changes when the wheel's own day does (`Pockets::WheelDay`).
- Proposed, not asked for: never the same car more than three days running; whoever has today's car already gets `CarAsMoney` for its field instead.

What to know before working on them:

- Both: metres, wheels on the ground at y = 0, the nose towards +z (our cars look to -z: turn them round). Names say nothing (`Object_123`): go by materials and places. A cabin and four wheels of their own are there. Whether the doors can be opened has not been looked at.
- The Ferrari: `Carpaint` is the paint (white in the file) and can be painted; roof and lower parts are carbon (`Carbon_EXT`). Heavy: about five times the other cars. For Nanite in Unreal that is fine, for the browser it has to be made much lighter.
- The Porsche: **the file says that `Body`, `Chassis` and `Interior` are see-through (BLEND). They are not:** draw them solid, with cut-outs where the picture's alpha is 0, or one looks through the whole car. Only `Glass` is glass. The skeleton is one picture over the whole body: no other paints, no stripes. A race car: no road tires, one seat.
- Real figures, from memory, **to be looked up before they go into `cars.js`/`Cars.inc`**: SP3: 6.5 V12 in the middle, 840 PS at 9,250, 697 Nm at 7,250, 9,500 redline, seven gears, rear drive, 1,485 kg dry, wheelbase 2.651. GT3 R: 4.2 flat six, up to 565 PS, six gears, rear drive, about 1,250 kg, wheelbase 2.507.
