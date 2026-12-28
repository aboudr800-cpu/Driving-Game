# Getting out of the car, and pictures with the phone

A plan; the doors are made. Asked for on 28 December 2026: open the door, get out, walk with natural movements, take out the phone and take pictures at the planned picture spots, "done very high quality", with Unreal in mind.

## Where: in Unreal

- The picture spots are planned for the forest map (`spots.json`, The Lookout first), which only exists there.
- Walking that looks natural needs hundreds of recorded movements and something that picks the right one from moment to moment. Unreal has both for free: the [Game Animation Sample](https://www.unrealengine.com/tech-blog/download-the-latest-game-animation-sample-project-now-updated-for-ue-5-8), brought up to 5.8 in August 2026, with motion matching. Building that for the browser would take months and look worse.
- What is made here for it (driver, doors) is made as plain shapes, bones and numbers, so nothing is done twice.

The browser game could get the pictures alone, without walking: a phone held up in front of a free camera, close to the car. That is a small job if it is wanted sooner.

## What there is, and what is missing

| Piece | Now | Needed |
|---|---|---|
| The driver | Sits, holds the wheel, works pedals and paddles. 51 bones with all fingers, but arms and legs were made to be seen seated; the body under the seat belt line has never been seen standing | Moved to the standard skeleton of Unreal, a check of hips, knees, shoulders and suit when standing and walking, and a way to take the helmet off or a head under it |
| Doors | Open and shut in the browser game, driver's and passenger's (`tools/doors/README.md`): each car's doors are data, cut from its own model, hung at real hinges, and Unreal gets them as groups `doorL` and `doorR`. The NASCAR has none, and is climbed out of through the window | The hand on the handle, inside and outside |
| Getting in and out | Nothing | Recorded movements for a low car, a normal one, a tall one and the NASCAR, bent to fit each car's door (Unreal's [motion warping](https://dev.epicgames.com/documentation/unreal-engine/motion-warping-in-unreal-engine)). Whether Epic's City Sample has usable ones has to be looked at in the editor; packs that have them are sold on Fab, ask before buying |
| Walking about | Nothing | The free sample above, slowed to a stroll, with the ground, slopes and steps under the feet |
| The phone | Nothing | The phone itself, the arm that raises it, and its screen: live picture, zoom, 0.5x and 3x lenses, tall or wide, focus by touch, a flash, self-timer and front camera, a roll of the pictures taken, saving to disk |
| Friends | See the car and its driver | See each other out of the car, and the phone's light |

## In which order

1. One car, one door, one person: the M4. The door opens and shuts with a real frame behind it; the driver gets out, stands, gets back in. Nothing else until this looks right, as it decides everything after it.
2. Walking round the car at the first picture spot, on real ground.
3. The phone and its pictures.
4. The same for the other cars, in groups: normal doors (GT2 RS, Mustang, 400R, Trackhawk, RX-7), then upward ones (McLaren, SVJ), then the NASCAR through its window. Their doors are made. Later, on the owner's wish: riding along in a friend's car, in through the passenger's door.
5. Friends.

The way in and out is the largest part, now that the doors turned out to be there. Step 1 needs the home PC with Unreal; the doors are already there.

## Inner door panels of the GT2 RS and the Trackhawk (the owner was right: they are there)

Found by looking for what faces the cabin beside the seats (left side; the right one looks alike). Use these; do not model new ones.

- **Trackhawk:** a whole door card as a piece of its own: part 10 `InteriorA_Material`, 3,631 triangles, x -.87 to -.65, y .41 to 1.63, z -.81 to .35. With it go part 12 `InteriorTillingColourZoneA_Material` (111, 124 and 84 triangles: trim at y .92 to 1.07 and the mirror corner), part 7 `Grille4A_Material` (speaker, 122) and part 15 `Paint_Material` (409: the painted inner frame). The rear door's card is the next piece back (3,144 triangles, z .29 to 1.21) and stays shut.
- **GT2 RS:** the card is welded to the cabin: part 22 `interior`, one piece of 18,013 triangles from door to door, of which about 2,200 face the cabin on the left between x -.84 and -.5. It has to be cut free along the door's edge and the seal. Pieces of their own that go with it: part 15 `Grille4A` (speaker), part 14 `Grille3A`, part 7 `Carbon2` (trim strip, z -.39 to .44), part 20 `color2`.
