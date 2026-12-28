# The kit toolbox

Makes body kits for any of the game's cars out of parts that are already finished. The first kit (Apex, M4) took a day; what was learned there and on the two 765LT drafts is kept here as functions, tests and measurements, so that the next kit starts as a whole car after two minutes.

    export KITLAB_WORK=/some/scratch/folder          # kept there: fair panels, the lab's cache
    python new_kit.py rx7 Tempest --from race --draft     # folder ../tempest: recipe.py, own.py, build.py, and a first draft
    python view.py ../tempest/kit/tempest.bin look.jpg       # nine views without a browser, half a minute

Python: numpy, scipy, bpy (for its triangulation), embreex, pypardiso, meshoptimizer, matplotlib, pillow.

## What is in the folder

| File | What it does |
|---|---|
| `measure.py`, `cars/*.json`, `cars/*.jpg` | Measures a car and writes its sheet, with a picture to check it by eye. `cars/fixes.json` holds what a person corrected; it always wins. All nine cars are done. |
| `arch.py` | Bolted over-fenders: flange, bead, crest, rolled lip, shut line, carbon feet, bolts, gills, wheel house from the tire's sweep, a cut for doors that swing up. |
| `grow.py` | Arches that grow out of the car's own fenders, with all their lines, vents and lamps. |
| `aero.py` | Splitter with end plate, lip, dive planes, skirt, sill, vane, tray, bumper corner, exhaust panel, pipes, two kinds of diffuser, rain light, blade in the intake. |
| `vents.py` | Vent behind the front wheel, louvres over the wheel, blades that close the hollow behind a rear wheel. |
| `wing.py` | Wing, end plates, swan necks with fitted feet, low wing with bent tips on stands, painted ducktail. |
| `catalogue.py`, `catalogue.jpg` | A picture of every part, with the recipe its numbers can be copied from. |
| `kit.py` | Runs a recipe: draws the parts, cuts the car's panels, takes out what tires would touch and nobody sees, bakes the shade, writes the near and the far file. |
| `surf.py`, `skin.py`, `pack.py`, `shapes.py`, `body.py` | Smooth surfaces and panels cut from them; the car's own panels made fair; the file; small helpers; reading a car. |
| `check.py` | Tests a finished file and shows the worst places close up. |
| `view.py` | Quick pictures without a browser: `first` (nine small ones), `all`, or by name; `--mode zebra` for lumps. |
| `shoot.mjs`, `lab.js`, `kit.js`, `dress.js` | The same views as the game itself draws them. |
| `game.mjs` | The kit in the running game: day, evening, rain, driving. |
| `recipes/` | `apex.py`: the M4 kit in plain numbers. `drafts765.py`: numbers of the 765LT parts. A whole race kit made only from this toolbox: `../afterburner/recipe.py`. |
| `prove.py`, `proof.jpg` | Measures the library against the finished M4 kit. Run it after changing a part: `python prove.py ../apex/kit/apex.bin --pictures proof.jpg`. Half of all points lie within .06 mm (the vent within .35), 95% within .7 mm; only the corner behind the rear wheel (3 mm) and the front over-fender's foot at the door (1.5 mm) are further off, as that kit reshapes the car there. |

## How long the next car takes

An honest guess, from one kit that took a day by hand (M4) and one made from this toolbox (Afterburner, 50 minutes for the first complete version, about 45 more to mend what a close look found): a **draft** in 2 to 5 minutes, a kit that is **right from a few metres** in about an hour, and one that **stands a close look** in 2 to 3 hours, where a car's panels are clean and its fenders are of an ordinary shape. Add an hour or two for grown arches, for parts special to the car, or for a model with broken directions. No car but the M4 and the 765LT has been taken past the draft yet.

## A new kit, step by step

Times are for a machine with four busy cores and no graphics card.

1. **Measure** (5 s a car; done for the nine). `python measure.py <car>`, then look at `cars/<car>.jpg`: arch edges on the metal (light blue), sill (pink), door gap (thick green), openings (yellow), lamps, exhausts, the car's own wing. Put corrections into `cars/fixes.json` and run it again.
2. **First draft** (1 to 2 s for the recipe; 105 s for the first build of the RX-7, as its panels are made fair, 40 to 60 s for every later one; `first-draft-rx7.jpg` is what came out, as the lab shows it, `first-drafts.jpg` shows one for each of the nine cars, untouched). `new_kit.py <car> <name> --from race` (bolted, tall wing) or `--from long` (grown arches, low wing). It prints what it is not sure about, and writes that under the recipe.
3. **Look** (30 s). `view.py ... first`. Judge the stance and the big shapes only.
4. **Give it a character** (this is the real work: hours, not minutes). Change numbers in `recipe.py`; `build.py --draft --only wing,endplates,necks` draws a few parts for a quick look. What no other car has goes into `own.py` as a function and is named in the list of parts like any other. If a second kit needs it, move it into the library.
5. **Check** (30 to 60 s). `check.py <file>`: read the list, look at `...-check.jpg`, mend, repeat. It also names small faults of the finished M4 kit, so a short list with small numbers is a good result; tires, parts that come through and insides that show have to be understood one by one. A few places are the car's own (the RX-7's mirrors).
6. **Finish** (70 to 230 s). `build.py` without `--draft`: shade, thinning, near and far file. `--fine` writes `<name>-fine.bin` for Unreal: denser, nothing thinned.
7. **The game's own eyes** (1 to 2 min a set). `node shoot.mjs <file> out`, `--mode zebra`, `--views all`; at the end `ONLY=0,1 node game.mjs <file> out` (5 min for two pictures without a graphics card; `first-draft-rx7-game.jpg`).

## How a recipe works

A list of `(function, numbers)`, drawn from top to bottom; arches first, as everything else leans on them. Metres; x out from the middle, y up, z back. Heights are the body's own: a car lowered by 35 mm has the road at y = .035. Angles round a wheel: 0 forward, 90 up, 180 back.

A number that changes along a part is `[start, (how much more, from, to), ...]`. A line is a list of places; with `bends` they are corners with those radii, without them a smooth line runs through them.

A part says itself what it takes the place of (`k.cut`), so taking it out of the list gives the car its own bumper back. `off` takes whole pieces off the car (material, box); `clear` takes only the car's own carbon and plastic away and leaves the paint. A name in `choices` (`wing`, `tail`) is a part the player can choose.

`wear` says which wheels the pictures use, and how far out the lips are (`edge`): the game's fitment needs the same numbers. The build adds `arch` to the file: for each end how much higher the opening's middle stands than the wheel's at the factory's height, and its radius. The fitment code has to use these instead of the car's own arch, or it warns about the kit's own wheels.

## The same, a number, or special?

What the three examples showed when laid side by side:

- **The same in all:** surfaces and panels (`surf.py`), fair panels (`skin.py`), the file, cutting, shade, thinning, wheel houses from the tire, bead, bolts, aerofoil, fin, plate, blade, band.
- **Only numbers:** the over-fender (M4 and 765LT race draft use one class), wing, necks, end plates, splitter, skirt, tray, diffuser.
- **Special to one car, and not in the library:** the M4's door gap closed (`shut`) and its calmed quarters (`rest`), its intakes' floor; the 765LT's side intake in the haunch, its blades that rise behind and ahead of the wheels, its open fender edge. They stay in those kits' folders as examples for an `own.py`.
- **Added by the second race kit (Afterburner, 765LT), free for every car:** `stays` (rods that hold a splitter), a second element for `wing` (`flap=`), straight fins for `diffuser` (`square=`), `screen` (mesh that closes the view into the car above a diffuser), `clear` (takes the car's carbon away but not its paint), `weave=[materials]` in a recipe (the car's own carbon gets the kit's cloth), and `rows` with `pull=2.2` under `paint.fair` in `fixes.json` (for models drawn in long rows of points: calmer doors).
- **Learned when that kit was looked at closely, and now in the library:** dive planes with a bolted flange and a turned-up edge (`canard`), openings beside a leg drawn as a carbon duct with framed mesh deep inside (`open_` of `bolted`), `corner_vanes`, a frame and uprights for `screen`, a rain light in `cells`, a diffuser edge without kinks.
- **Still missing, for the car that needs it:** spats of their own, quick latches, tow straps.

## What went wrong before, and how it is avoided now

- **Lumpy reflections on the car's own doors.** The game's models have facets up to 9 cm long. New panels beside them look better than the car. `skin.py` makes all painted panels fair and the kit's file brings them along. Places where the model's directions are wrong: `paint.fair.loose` in `fixes.json`.
- **Gaps that open and close.** A bolted part must run at one height above the body. The library eases the body by a few millimetres under each flange and prints how much; more than 10 mm means the flange follows a duct or a slot: add it to `skip`.
- **A dark band over the arch.** The wheel house came out through a low fender. It now stays below the skin. On a low fender (RX-7) the opening runs flatter over the top; `new_kit.py` says so.
- **The tire through the fender at full lock.** The game turns a wheel about the place of the car's own, so a wide one swings out. `check.py` turns it lock to lock and up on its springs.
- **Specks through the hood, dark dots along edges, hairline cracks.** Thin parts under the skin, triangles turned over by thinning, points that round to different places. All three are handled in `kit.py`, `pack.py` and `skin.joined`; `check.py` looks for them.
- **Ripples in new surfaces.** Never let a net jump from wide to narrow, and never put fullness on a straight stretch. `surf.section` spaces its points itself.
- **A hole in the fender beside the hood.** The rule that takes the car's own arch away also reached places far inside of the new panel, where the fender dips. It now goes no further in than the panel does, and `check.py` compares with the bare car: `paint gone` names every place where paint one could see is missing and nothing covers it. Openings cut on purpose are written into the file (`opened`) and left out.
- **Black shards on the bumper.** The bumper's black lining was thinned until its flat triangles cut through the round corner. Every one of them is now tested to stay below the paint.
- **Slivers and slits in plates.** Round corners wider than the side they stand on ran into each other. `soften` shares each side out between its two corners, and the build says `AN OUTLINE CROSSES ITSELF` or `AN OPENING RUNS OVER THE EDGE`, with the place.
- **Light teeth along carbon edges.** The weave's threads stood still where they turned over an edge. They now run on over it; `check.py` measures it (`cloth torn`; what it still finds is mostly the car's own steep carbon, up to 5000 cm2 on the 765LT).
- **Loose wires against the paint.** Mesh never ends on a panel: give it a frame, and set it a hand's width back.
- **Doors that still ripple.** `skin.eased` takes waves of a hand's breadth out of the directions of all painted panels and leaves creases alone (`paint.fair.calm` in `fixes.json`, .024; 0 turns it off). Thinning weighs directions six times as heavily as before: at the same number of triangles, reflections stray half as far.
- **A step in the shade below the mirror.** Things at the end of the shade's reach now fade out.
- **Leftovers of the car.** Screws, badges and old liners that sat on what was cut away go by themselves; old lips and diffusers go with `off`.
- **A wing's feet that float.** The foot is fitted to rays shot at the deck; the build prints how well (below 2 mm is good). The place is searched clear of the glass.
- **Time lost.** Judging one big picture after another. Look at `first`, then at `check.jpg`, and only then at single pictures.

## The files

`kit/<id>.bin` and `kit/<id>-far.bin`, format in `pack.py`: gzip of a JSON header and plain numbers; for every material and choice points, directions, shade, carbon threads in metres; which triangles of the car come off. The header also has the tires, axles and wheels, the car's paint and plate. Materials are named by what they are (paint, carbon, dark, mesh, rubber, metal, steel, bolt, washer, gloss, lamp). Any other name is one of the car's own; `car:paint` where the car's own name is also one of these.
