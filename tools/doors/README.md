# Doors that open

One source for the browser and for Unreal: `tools/doors/<car>.json` says in plain numbers what belongs to a car's doors and how they move. `build.py` turns it into `src/doors/<car>.bin` and the car's line in `src/doors/list.json`; the car's own model, interior and kit files are not changed. The game (`src/doors.js`, movement in `src/doorMotion.js`) cuts the car along that list the first time a door is opened, and puts it together again once both are shut.

```
python tools/doors/find.py pieces <car>          what loose pieces lie near the doors, on both sides
python tools/doors/build.py <car>                about half a minute, a minute with two kits
python tools/doors/look.py <car> 64 64 out q,IN,edge,back,Rq,RIN [kit]     pictures from the built files: degrees left, right; views in VIEWS or eye>target@angle
python tools/doors/look.py <car> 0 0 out shut                              shut
python tools/doors/look.py <car> 64 64 out <view> ask=510,300              what is at that spot of that picture
python tools/doors/look.py <car> 64 64 out <views> holes                   grey, with the backs of panels in red: where one looks into nothing
node --test test/doors.test.js                   every car in the list, and with each of its kits: nothing lost, all back when shut
```

`build.py` calls `gt2rs.py` or `up.py` by itself for the GT2 RS, the McLaren and the SVJ, which need a step of their own first. `nismo.py` and `rx7.py` write shapes into their car's .json: change those there and run them before building.

(python with bpy, numpy, scipy, pillow. `find.py edges` and `find.py wire` help with cuts and new panels.)

## Adding a car

1. `find.py pieces` and `move`, `frame`, one rule for the whole door. Build, look at `q,IN,edge,back` at about 64 degrees. Everything that swings out and should not, or stays and should not: `ask=`, then a rule for it.
2. `holes`, then `made` for what is missing: the ends of a door, the frame behind it.
3. The passenger's side by itself: the rules are mirrored, but models differ. Give a rule `"side": "R"` where they do.
4. Shut, from the seat, with every kit. Then the test.

With the panels there, that is one to two hours of a person's time; where edges or an inner panel are missing, a day.

## The file

Metres, in the car's coordinates: x to the right, y up, z back, for the LEFT side; the right one is the mirror picture. `null` is no limit.

| | |
|---|---|
| `move` | `hinge`: a point on the line of hinges; `axis`: its direction, so that the door opens with a positive angle (upright, left door: `[0, -1, 0]`); `open`: degrees; `slide`: how far the door moves along meanwhile. A door that swings up is only another axis. Take the line from the model's own hinge pins where it has any: a line that leans in at the top lifts the door a little, as in life. `moveR`, `handleR`: where the right side differs |
| `time` | how much longer it takes than a normal door, 1 if left out |
| `handle` | the inside handle that is clicked from the seat: `at`, `n` (which way it faces), `wide` |
| `strap` | a check strap: `pin` at the pillar, `hole` in the door it runs through, `axis` |
| `frame` | the box round one door opening, sill and pillars included. Used for daylight on the frame and for what a kit left out |
| `pieces` | rules for loose pieces, the last that fits wins. `door`: true, false or `"strap"`. Which: `part`, `mat`, `group` (patterns), `kit` (only for kits), `tris` [from, to], and boxes: `in` (the whole piece inside), `hit` (touches), `mid` (its middle inside) |
| `cuts` | where door and body are one piece: triangles with all corners `in` a box and on the near side of all `planes` [nx, ny, nz, d] (n.p < d) go with the door and are cut at the planes; without planes the whole box goes, with `"door": false` it stays |
| `made` | new shapes, see `shapes.py`: `loft`, `cap`, `plate`, `bar`; `to` door or body, `mat` one of the car's materials |

`build.py` works out by itself: which buttons sit on a door; which panels of a body kit go with it (they lie on the car's own), and which of the car's own insides have to come back under a kit; and how much daylight falls on door and frame once it is open, as the models are baked with the doors shut.

## For Unreal

In the game's scene the doors are groups named `doorL` and `doorR`, hung at `hinge`, with `strapL` / `strapR` beside them, but only while a door is open: `ride.model.doors.set({ L: true, R: true })`, then wait for `ride.model.doors.groups`. `carried()` in `src/doorMotion.js` says where any spot of a door is at any opening, `moved()` how it swings; both are plain numbers without three.js, with a test.

## Where a hinge line comes from

From the model's own pins where it has them. The McLaren's was measured from two photographs of the real car with its doors open (front and side): find each camera from spots on the closed parts of the car, then the one turn that puts mirror, roof corners and door edges where both pictures show them. A line chosen only so that nothing collides looks wrong.
