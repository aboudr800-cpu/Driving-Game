# Getting out of the car, and pictures with the phone

A plan; only the M4's door has been tried. Asked for on 28 December 2026: open the door, get out, walk with natural movements, take out the phone and take pictures at the planned picture spots, "done very high quality", with Unreal in mind.

## Where: in Unreal

- The picture spots are planned for the forest map (`spots.json`, The Lookout first), which only exists there.
- Walking that looks natural needs hundreds of recorded movements and something that picks the right one from moment to moment. Unreal has both for free: the [Game Animation Sample](https://www.unrealengine.com/tech-blog/download-the-latest-game-animation-sample-project-now-updated-for-ue-5-8), brought up to 5.8 in August 2026, with motion matching. Building that for the browser would take months and look worse.
- What is made here for it (driver, doors) is made as plain shapes, bones and numbers, so nothing is done twice.

The browser game could get the pictures alone, without walking: a phone held up in front of a free camera, close to the car. That is a small job if it is wanted sooner.

## What there is, and what is missing

| Piece | Now | Needed |
|---|---|---|
| The driver | Sits, holds the wheel, works pedals and paddles. 51 bones with all fingers, but arms and legs were made to be seen seated; the body under the seat belt line has never been seen standing | Moved to the standard skeleton of Unreal, a check of hips, knees, shoulders and suit when standing and walking, and a way to take the helmet off or a head under it |
| Doors | Better than first thought: tried on the M4 on 28 December (`tools/doors/look.py`). Under one skin the door is there in pieces of its own: outer panel, whole inner panel, handle, glass, latch, with frame, seal and sill behind it. The same outer and inner panels are there in the Mustang, RX-7, McLaren and SVJ. The GT2 RS and the Trackhawk have the outer panel but no inner one of their own was found; in the 400R the outer panel hangs together with the body. The NASCAR has no door, and is climbed out of through the window | For each car: a list of which pieces belong to the door, mirror and window trim cut free, the hinge, and whatever is missing modelled: hinges, edges, inner panels where there are none. The McLaren's and the SVJ's swing upwards |
| Getting in and out | Nothing | Recorded movements for a low car, a normal one, a tall one and the NASCAR, bent to fit each car's door (Unreal's [motion warping](https://dev.epicgames.com/documentation/unreal-engine/motion-warping-in-unreal-engine)). Whether Epic's City Sample has usable ones has to be looked at in the editor; packs that have them are sold on Fab, ask before buying |
| Walking about | Nothing | The free sample above, slowed to a stroll, with the ground, slopes and steps under the feet |
| The phone | Nothing | The phone itself, the arm that raises it, and its screen: live picture, zoom, 0.5x and 3x lenses, tall or wide, focus by touch, a flash, self-timer and front camera, a roll of the pictures taken, saving to disk |
| Friends | See the car and its driver | See each other out of the car, and the phone's light |

## In which order

1. One car, one door, one person: the M4. The door opens and shuts with a real frame behind it; the driver gets out, stands, gets back in. Nothing else until this looks right, as it decides everything after it.
2. Walking round the car at the first picture spot, on real ground.
3. The phone and its pictures.
4. Doors for the other cars, in groups: normal doors (GT2 RS, Mustang, 400R, Trackhawk, RX-7), then upward ones (McLaren, SVJ), then the NASCAR.
5. Friends.

The way in and out is the largest part, now that the doors turned out to be there. Step 1 needs the home PC with Unreal; the M4's door can be cut and modelled before that, here.
