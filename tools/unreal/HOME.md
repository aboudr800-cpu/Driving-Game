# On the home PC, from nothing to driving

What Claude can do through Remote Control is marked with a star. The rest needs the player.

1. Install, if they are missing: the Epic Games Launcher with Unreal Engine 5.8 (not 5.9: in December 2026 NVIDIA had DLSS for it only as a trial version for a preview; "Engine source" and "Templates" ticked), Visual Studio 2022 17.14 or newer with "Game development with C++", git, Node, and Python 3 (tick "Add to PATH"). About 150 GB of free disk space.
2. Get the project: `git clone https://github.com/aboudr800-cpu/driving-game.git` (in a short path outside OneDrive, such as `C:\Dev`), then in it `git checkout claude/dazzling-tesla-3mexac`. In the Claude app on this PC, share that folder under Settings, Claude Code, Remote Control.
3. ★ `node tools/unreal/prepare.mjs` makes the maps, sounds, pictures, cars, trees and plants. About an hour, once.
4. ★ Open `unreal/ForARide.uproject` and let it compile. This code has never been compiled in Unreal, so expect some errors the first time; they are fixed here one by one.
5. ★ In the Output Log, set to Cmd: `py "<the folder>/tools/unreal/unreal_all.py"`. For the other cars and the body kits name them all behind it, such as `... unreal_all.py gt2rs m4 m4_apex mclaren mclaren_updraft mclaren_afterburner`. It makes the materials, the wheels, the GT2 RS, the pictures of the menu, a first forest of scanned pines, firs, ferns and mossy rocks, and a level at the bend that looks most like the target pictures. The trees have millions of triangles, so Unreal is busy for a while the first time.
6. Press Play. W A S D or a controller to drive, C to change the view (behind, hood, seat), L for the lights, M for the menu (Esc too, but in the editor Esc stops the game), P for the photo view, F9 for a test lap of a minute that measures the frame rate (also kept in `unreal/Saved/Laps.txt`). Measure in a Standalone Game window at 1440p, not in the editor's own view: only there does the resolution follow the graphics card.
7. Later, if the first forest falls short of the target pictures: the free tree packs of [MODELS.md](MODELS.md). They need the player's Epic account.

Taking over from another chat? [HANDOFF.md](HANDOFF.md) first.

## Build it with one command (1 January 2027): start here

For the player's PC and for a friend's. Everything further down explains single parts; `build.mjs` does their commands in the right order, and knows what is done already. Tried in the cloud with two pretended PCs; **never yet with the real Unreal**.

Double-click `Build For a Ride.cmd` in the project's folder, or in PowerShell: `node tools/unreal/build.mjs check | build | pack "..." | send "..."`.

**The PC that has the maps (last built at 5c17dad).**

1. Close Unreal. `git status`: commit what is really one's own. Settings that Unreal changed by itself (`DefaultEngine.ini`, `DefaultInput.ini`, `package-lock.json`): copy them aside, then `git checkout -- <file>`; the three lines this PC needed are in git now. From the next time on `build` does this by itself. Then `git fetch origin` and `git checkout claude/focused-archimedes-cjxkjy`: it holds everything of `claude/dazzling-tesla-3mexac`, and from now on both PCs and the cloud use this one branch.
2. Copy `unreal/Content/Maps` and `unreal/Data` somewhere safe.
3. `check`, then `build --all`. It fetches the code, compiles, and does 19 steps; some hours, most of it without anybody. 69 changes have never been compiled in Unreal: the first red line goes to Claude, is mended and pushed, and `build` goes on where it stopped. It stops once after the ground of the big map, for a look; `build` again makes the rest. `build --plan` only lists what would be done, `--only cars,wheels` does those, `--from world-start` from there on. Each step's log: `unreal/Saved/Build`.

   **Quicker since 3 January 2027** (tried with a pretended Unreal and its list of names only): a script of materials or pictures touches only those that are different from last time (a note inside the asset, `RideMade` and `RideFrom`), so Unreal neither works out their shaders again nor packs what wears them; **the first run of each script still makes its materials once, to leave that note**. Small steps share one Unreal. The houses' models are made beside the other preparations, their pictures on three cores. Shaders for DirectX 11 are no longer made (`DefaultEngine.ini`, two lines with a minus): the log of `pack` must not name `PCD3D_SM5` any more; if a friend's game no longer starts and says something of a shader cache or DX11, take the two lines out. The next `pack` is a full one (the settings and a saved field changed); those after it are quick by themselves. Do not touch `PackageCompressionLevel` or the size of the launcher's parts: everything would count as new and go up again, all 10 GB.
4. Play, with "What to look at in this version" below. Then, if the version is to have only the big map: "The next pack" below (`pack_size.py`).
5. `pack "What is new"`, play the packed game, `send "What is new"`. It goes where it went before (`GoliathsS/ride-game`). Three parts of 128 MB are uploaded at a time (one that breaks off starts again from nothing).

**A friend's PC, once.** Windows, about 150 GB free, and a graphics card that runs the game.

1. Install: Unreal Engine 5.8 from the Epic Games Launcher (not 5.9; "Engine source" ticked), Visual Studio 2022 with "Game development with C++". Then in PowerShell: `winget install Git.Git OpenJS.NodeJS.LTS Python.Python.3.13 GitHub.cli GoLang.Go`, a new window, `gh auth login`, `py -3.13 -m pip install numpy scipy numba pillow bpy`.
2. `git clone https://github.com/aboudr800-cpu/driving-game.git C:\Dev\driving-game`, in it `git checkout claude/focused-archimedes-cjxkjy`. The friend's GitHub name must be invited to this project, and to the one the game is sent to.
3. `check` says what is still missing.
4. The finished maps, models and people (24 GB and more; not in git). Either a drive: copy `Content`, `Data` and `Import` out of `unreal` on the PC that has them, then `build.mjs join E:/thatfolder`. Or over the internet: "Building it together" below, then `build.mjs join <owner>/ride-files`. At 0.9 MB a second the first upload takes some eight hours, so a drive is far quicker if they can meet.
5. `build`. What the other PC has made is not made again.

**From then on, either PC**: `build`, play, `pack`, play, `send`; then `share "What is new"`, so that the other has the same models (the other: `join <owner>/ride-files` first). Only one person builds at a time: tell each other. Each `build` merges the other's code; commit and push one's own.

### What to look at in this version (2 January 2027)

**The workshop: the update after the one sent on 2 January (written 3 January 2027, none of it compiled or tried in Unreal).** `build` runs what is needed: the C++, all cars (`car_parts.py` and `unreal_cars.py` changed, about 20 minutes), the menu's pictures, the map's data (a house moved, about 10 minutes) and only the squares of ground that came out different. Then look at:

- **Wheels on eight cars (new, C++ only, no content to rebuild).** `Wheels/Fit.inc` listed the cars in another order than the garage, since the Huracan came in: Trackhawk, McLaren, GT2 RS, 400R, RX-7, NASCAR, GTD and Huracan used another car's measurements for rims, offset and ride height. Put other rims on each of them, push them out, lower the car: do they fill their arches? Sets saved earlier may sit a little differently. The slot machines' jackpot starts at $100,000, from a bet of $500.
1. Any car but the GT3 R: Garage, Interior. Cards show that car's cabin. Choose a ready set, then single parts: do seats, dash, carpet, roof, belts and stitching change where they should, and nothing outside the car? Is leather leather and carbon carbon up close? "As it came" must look exactly as before. Too dark or too bright in there: `Ride.CabinLamp` (.6).
2. The cameras inside: seats, dash, floor, roof. None of them in the seat's back or the headliner; if so, the numbers stand in `ARideCar::Peep`.
3. The same at home on the lift, and seen by a friend from outside.
4. Free camera on Cars, Garage, Dyno, Suspension: right stick and triggers; right mouse button and wheel; R3 or the middle button goes back. Never into the car or under the ground. The mouse wheel over the cards still goes along them.
5. Driving: the right stick looks around in all three views. With an Xbox, a PlayStation and, if there is one, another pad: each button once, and no button counted twice. The menu names the pad's own buttons.
6. Rain on a red and on a white car, from outside, by day and by night: drops like water, without the paint's colour.
7. Canyon, Bluff Point: no house in the view. The glass house now at world (-8405, 5107): does it stand well, road and drive without a step?
8. Frames per second with a trimmed cabin from the seat against "As it came": `M_CarCabin` must cost next to nothing.

**The player's seven photos and the pool (2 January 2027, none of it tried in Unreal).** `build` runs what is needed by itself, and since today only that ("Only what has changed" below): about 400 of 7000 squares of ground, not the map. Then look at:

1. Glass house, pool: clear water, tiles and lights to be seen? If it is still black, look at the `Opacity` of `M_HomeWater` first: it must come from `Cover` = 0. Jump in at the deep end and walk at each side: one climbs out after a quarter of a second, or at once with the jump key. Not over the side above the cliff.
2. Bedroom by day and by night, and the garage's stairs by night: neither murky nor glaring? To turn: `Ride.HomeEvLow` (4.5, smaller is brighter), `Ride.HomeEvHigh` (6.6, by night), `Ride.HomeEvDay` (4.5, larger is brighter by day). Write back the best numbers. Walk in and out: no jump in the light.
3. Lounge chairs, plants, coffee tables, statues, rocks in the gardens: their own pictures on them, no scraps.
4. Garage: tool board still, no flicker, with every choice of walls. The race simulators.
6. Huracan and 911 GT3 R, cockpit view, wheel turned: the bull, and the Porsche's buttons, knobs, paddles and crest, turn with it. Both were left in the body (`prize_cars.py`, `car_parts.py`); needs `cars huracan huracan_twin` and `prize gt3r` made again, which `build` does.
7. The custom shop, on Workshop Street near the casino (map and garage menu, page House, fourth place): walk to its door, `Open your custom shop: $50,000`, cash and bank together. Then: glass doors slide, the three roll doors open for your car, both lifts work, a car stands on the turntable, the dyno, in the booth; stair to the office; frames inside beside those of the glass house. Tower Street and Workshop Street are drawn now (asphalt, pavement, yellow line, lamps): any flicker where a lot's drive lies on them? Needs: `houses` (new: `shop`), the map's data, ground squares that differ, the city.
9. Casino: press K inside, or menu, page Music, and pick a song; try a YouTube playlist too. Is it as loud as it should be, does the house's own music step back, does a friend in there hear the same, does it stop at the door? Is the car's music outside left alone until play is pressed?
10. Shop customers and sign (new; C++, `cars` for the plates, `houses` for the logos, the menu's pictures; none of it tried in Unreal). Open the shop. Then:
   - The first customer stands before the reception desk, their car outside. F on them opens the page Shop with them chosen; the picture stays at one's own eyes. Say yes: their car is on a lift.
   - E at their car, or `Work on it`: garage and dyno for that car, with a panel of what they want. Close: back at the desk with the price; `Put it on` takes the money. Your own car of the same kind must be as it was.
   - F in the driver's seat of their car: test drive. Crash it: repairs on the page. Park it on a free place inside and get out: after a moment your own car is back where you left it, and theirs stays. Does anything blink or jump there?
   - Hand it over: they say something, pay, and their car stands outside for four minutes. With a friend: do they see customers, cars, the car on the lift and the test drive?
   - Page Shop, tab Name and logo: steel or neon sign with the logo on the building (`Sign` in the page House), frames on the plates of ten cars (sp3, gt2rs, m4, trackhawk, gtd, huracan, mclaren, rx7, nismo, svj), which all have a real plate now. Plate straight, nothing through the bumper?
11. Huracan with the turbo kit, lift off above 6000 rpm: the long flame ends in torn orange scraps, no upright blue lines behind it. Needs: C++ and `effects`.
8. Traffic with a friend: when the host pauses or loads, nobody shoots past. It was reproduced in a test (432 mph seen by the friend, now 108 at most).
5. Canyon: Bluff Point's wall all round, and the rail on Lookout Road half way up (world -10430, -9262): ground under all of it.

**The speed test that drives itself (3 January 2027, written in the cloud, not compiled in Unreal).** Key F7 in the game, outside a room, or without anybody: `ForARide.exe -RideDo="15 speedtest quit"`, which closes the game at the end. Nine places at fixed hours and weather (city by day, in night rain and night snow, highway at 110 mph, canyon, forest, coast, the city again), then, standing still at the slowest of them, one dear thing after the other left out: mirrors, ray tracing, bounced light, reflections, shadows, mist, clouds, hair, plants, smoke, traffic. Nine minutes; F7 or the menu stops it. `Saved/SpeedTest.txt` begins with what it found, `Saved/SpeedTests.txt` has a line for each test, to compare versions. In the packed game with Unreal closed, the window in front, nobody at the computer.
- Look the first time: does it start after loading, is the sky as the name says, does the car keep its lane, is everything as it was afterwards (hour, weather, view, place)? A setting it calls unknown: put right its name in `Costs` in `UI/Trial.h`.
- "The graphics card itself ran slow" comes from the card (`Force/CardHealth.cpp`, NVIDIA's own library): the 18 fps below. The minute lines in `Speed.txt` now have its clock, heat and watts too, so an ordinary evening answers it as well.
- It does not go into the casino or a house: `Ride.CasinoTest 1` for that.
- **Before each upload from now on**: this test, and its numbers beside those of the version before.

**18 fps: the card, and not only its memory (2 January 2027).** Same spot, `r.Streaming.PoolSize 2000`: 9.57 of 8.80 GB, 54 ms. Then `r.Lumen.HardwareRayTracing 0` too: 8.19 of 9.07 GB, so it fits, and still 50.5 ms at 1152x648 with 1186 draws. A while later, by itself, in the same spot with the same work (1187 draws, 2006K triangles, 1152x648, 8.17 of 8.69 GB): **12.6 ms, 73 fps**. So it is not what is drawn: the card itself was four times slower. Either what had been pushed out of its memory came back late, or the card ran at low clocks (heat, power), or another program used it; not known which. When it is slow, run `nvidia-smi --query-gpu=pstate,clocks.gr,clocks.mem,utilization.gpu,power.draw,temperature.gpu,memory.used --format=csv -l 2` and compare with a fast moment. Only if the card runs at full clocks, look at `Ride.Mirrors 0`, hair (`r.HairStrands.Enable 0`), `r.VolumetricCloud 0`, `r.VolumetricFog 0`, `r.Shadow.Virtual.Enable 0`, one at a time (and `stat gpu`). First numbers: `stat unit` on the RTX 3080 in the city, snow, night: GPU 54.7 ms at only 1152x648, game 15 ms, memory 9.82 of 8.79 GB. Textures now get 2.8 GB (was 4) and resident ray tracing geometry 1.2 (was 2), and the game gives up more at once when it is far over. Measure the same place again, first: `stat unit`, `stat streaming`, `rhi.DumpResourceMemory`, and `Saved/Speed.txt`. It has to stay below 8.3 GB. Half the textures had freed only .25 GB in the player's test, ray tracing 1.4, so where it is still too full at 2000 MB of textures the game switches `r.Lumen.HardwareRayTracing` off by itself until the next start (`Pool::bNoRays`; `Speed.txt` says so). Check that reflections still look right then, and that nothing blinks at the change. With `nvidia-smi` the card was healthy while the game was slow: 1905 MHz, 95 %, 70 degrees, 9.2 to 9.5 GB, with 280 W falling to 235 as memory filled: no heat, no low clocks. If it does and the card is still slow, the next suspect is `r.Lumen.HardwareRayTracing`.

**Nine things the players reported (2 January 2027).** Plain C++ tested, nothing compiled or tried in Unreal. No Python needed for them.
- Get out with the lights and the engine off: no tail lamp burns. Garage, Tail lights: red and clear look different, with the headlights on too.
- Rain: wipers go by themselves; the key says the mode. Off lasts until the glass is dry.
- Selfie, upright and across: no hand in the picture, in the preview and in the photo; a friend sees the arm reach the phone.
- Turn a character with long hair quickly (`r.HairStrands.Simulation=0` in DefaultEngine.ini): the hair stays on the head.
- Rims between 5 and 25 mph, SVJ first: spokes you can follow up to about 9 mph, smeared from 22.
- Park on a turntable in a house, sit in it, get out: it goes round, once a minute, without shaking or sinking.
- Two PCs: ride in the back of `m4`, `trackhawk`, `nismo` (both rear doors' sides, Space to change seats). Do knees or heads go through seats or roof? The friend's gauges and screen must work from there; look at the frame rate while riding along.

**Frame rate on the road: do this first (1 January 2027).** The player reports very large drops while driving, with an overlay that shows the card at 0%. Nothing below was compiled or tried in Unreal. New files: `UI/Pace.h`, `Force/CardMemory.*` (links `dxgi.lib`), `Game/RideSpeed.*`.
- Settings, Frame rate, On: a line at the top with fps, milliseconds of the card, the game and the drawing thread, the card's memory and `held up by`. Drive the big map for three minutes: from the seat, from outside, through the city, and fast. Then read `Saved/Speed.txt`: a line a minute, and one for every picture over 40 ms with the place. In the packed game it lies in the game's own `Saved` folder.
- `graphics memory`: the textures' share (`r.Streaming.PoolSize`, 4000) goes down by itself, 500 at a time; find what fills the card (`stat rhi`, `rhi.DumpResourceMemory`) and lower the cause. This would fit "0%" best, but is a guess until measured. `processor, game`: the line names which part; `processor, drawing`: `stat scenerendering`, try `Ride.Mirrors 0`. `graphics card`: the saver (`Ride.Thrift`, 0 switches it off) gives way in four steps. `waiting`: loading from the disk, shaders being made, or a frame limit. The line also says so when a processor's own weak chip draws.
- **Settings, Graphics** (Best looks, Balanced, Fast; table `Levels` in `UI/Pace.h`). Fast switches the card's own ray tracing off (`r.Lumen.HardwareRayTracing 0`), which also holds 2 GB. Drive the same minute in each (F9) and compare fps and pictures. Check that Fast does not look broken: bounced light then comes from the distance fields, so look at tunnels, the cabin, paint, and a house. If the cure is large and the loss small, make it the default.
- Then try, one at a time, and measure: NVIDIA's DLSS plugin for 5.8 instead of Unreal's own upscaler (free, needs an NVIDIA card, so TSR stays for friends with others); shaders gathered from a packed run so that none is made while one drives (`r.PSOPrecaching`, `stat psoprecache`); `stat unitgraph` and Unreal Insights for what the long pictures in `Speed.txt` hold.
- Send the numbers back, and the name of the card at the top of the file.

**Clear tail lights on every car (1 January 2027).** `unreal_cars.py` has to run again. `CLEARS` are red and orange pieces the models have as plain parts (SVJ, RX-7, 765LT), `REDS` glass and lamps that were so pale that clear changed nothing (Huracan, Jeep); the stock car has Tail light tint and Tail lights too now. Seen in `tools/unreal/check_tails.py` (red and clear beside each other, all cars), not in Unreal: look at all thirteen, unlit and braking, and that the SVJ's headlights and the RX-7's front indicators are as they were.

**A friend saw nobody any more (1 January 2027), cause not known.** In "noclip" (photo mode, or the engine's own flying camera on the `;` key), and after leaving it he walked about without friends, cars or dealers. `Config/DefaultInput.ini` takes the engine's debug keys away. Try to repeat it with two players in the casino: photo mode on foot and back, then `ToggleDebugCamera` twice from the console. Look whether `Room()` is still there, where `Camera` is against the eyes (people are made within 45 m of it, `RideCasino.cpp`), and whether the view target is still the car. His `Saved/Logs` would help.

**Lag while somebody does up a car, lost car sound, wrong flames (1 January 2027): nothing of it compiled in Unreal yet.** Two players in one room. One pulls a paint slider, goes through the rims and along the page Cars; the other drives and watches `stat unit` and the worst picture in `Saved/Speed.txt`, before and after. Another car appears a moment after one stops at its card. Look for: paint, stripes, glass, badge and plate still right after many changes (materials are wiped and used again in `Wear`); wheels that arrive (`RideWheels.cpp`, one mesh a picture); cars in the houses and the casino's prize. Sound: leave the window for ten seconds and come back, set Sound to 0 and up again, take an engine swap: the car must be heard each time; the log says "The car's sound had stopped" where it had to be started again. GTD with Turbo control "anti-lag" and its own blower: short flames.
Still open: friends say their cars drive differently. Nothing found; ask whether it rained in the host's world (their grip is the host's), and for their `Saved/Ride.txt` (`<car>.bay`). And 28 frames a second, seen in version 2 as packed (bb1fe0f): it has no Graphics or Frame rate setting and no `Speed.txt`. Measure it there with the console: `stat unit`, then `Ride.Mirrors 0`, then `r.Lumen.HardwareRayTracing 0`, one after the other, and note the milliseconds of each. Its mirrors go by the clock, 45 drawings a second: the slower the game, the nearer that comes to one more drawing of the whole world in every picture. From this version on every line of `Saved/Speed.txt` also says what the player was doing, how many friends, the car's build, grip, the road, where the camera is and whether the sound runs: read it for all the open questions, from each player.

**Rims and sound (1 January 2027).** Drive fast, open the Garage, Rims: the wheels stand and have spokes. At speed the spokes now stay, with the smeared sheet over them, because in the game the sheet was not to be seen and the rims were empty. Find out why: `Ride.WheelSheets 2` takes the spokes away again; look whether `M_RimSpin` was built with instancing-free use and shows at all. Then, with a friend: Sound at 30% must quieten their car as well; Engines at 0 leaves music and nature.

**Smoked lights and clear tail lights (1 January 2027).** Menu, Garage: Headlight tint and Tail light tint (a slider each), Tail lights (red or clear). Seen on all eleven cars that have them, off, lit and braking, by day and by night; the stock car's lamps are printed on, so it has no such rows. Needs `unreal_cars.py` (all cars, 14 minutes, most of it the shared materials). Film on the windows no longer darkens the lamps' glass. Brake lights burn six times as hard in the sun as by night (`RideMood::Brakes`): one could not see them by day. The GT3 R's steering wheel no longer floats over its roof (`prize_cars.py`), and the M4's exhaust tips no longer light up when it brakes.

**Flames and creeping shadows (1 January 2027).** The light of a backfire has no shadows, so it went through the bodywork and lit the whole cabin: now a spotlight throws it away from the car, and a small glow of 90 cm is left for the bumper (`RideEffects.cpp`; hazard lamps too). The sun turned in steps of a twentieth of a degree, five a second with a day of 24 minutes, and the shade of trees crept along in jumps: below 8 m/s it now takes steps of 0.015 degrees (`Ride.SunStep`), at speed the old ones, because each step draws all shadows anew. With every picture it would cost up to 2 ms. While driving, the shade of trees sweeping over dashboard and road was sharp and jumped half a metre a picture, which looks like a slide show at any frame rate: its edges now get softer with speed (`Ride.ShadeSmear`, 0 switches it off; no measurable cost).

**The dyno, and the houses' rooms (1 January 2027).** Menu, Dyno: the page Builds shows ready builds with their power; put in Stage 3, pull, then an engine swap and listen whether it sounds like another car at once, and whether changing parts quickly makes the sound stutter. The garage has no row Engine any more; a car that had one of its tunes should have a build of about the same power. Then the track estate: living room and bedroom have much more light, its bedroom and the glass house's new furniture; walk round it. Look up at the penthouse's tower at night: its lit windows are rooms now. The houses must be built again for that: `node tools/unreal/prepare.mjs --again houses`, then `unreal_homes.py`.

- **Casino**: slot machines (polished frame, reels as a streak while they run), cash machine, chairs; cards, chips and the fan of money sharp while one moves; the waiter comes to the table, a drink stands before one while one plays, ashtray and smoke; roulette standing, walking over to the wheel. No rain to be heard inside, and none falling through the roof.
- **Casino, speed**: the log says `The casino saves: step 2 of 4` when the card cannot keep up (`Ride.CasinoThrift 0` switches that off). `Ride.CasinoTest 1` measures what costs how much; send `unreal/Saved/CasinoTest.txt`.
- **Gas stations**: two rows of low shelves, two metres clear from the door to the cold beer. Goods lie on the boards and not in the air (otherwise `unreal/Data/goods.txt` is the old one: `build --only prepare-goods`). No old shelf stands in the way (then the map was not made again: `--from world-all`).
- **Road connections on the big map**: rounded corners with the white line going round them, stop lines, a paved wedge where a ramp leaves the highway, the highway's edge line swinging out beside a ramp. Drive slowly from one road onto another: no step. Look at the asphalt in a corner: it must have the same colour and grain as the road beside it, and no flicker where two roads lie on each other. Good places: Harbor Avenue onto Coast Road West, the Downtown ramps, Coast Road West where it leaves the canyon road.
- **765LT**: both wipers wipe. **Buttons at 60 mph and more**: the screen's and the car's own, with the mouse held still and moving.
- **Getting out**: a tap leaves the engine off, held it goes on running. **Small map**: friends as arrows in the colour of their car, at the rim when far away.

## First: the casino is rough and the picture is grainy (31 December 2026)

Only C++, `DefaultEngine.ini` and nothing to build again on the maps. What was changed and why: "Speed" in PORT.md.

1. Pull, compile, play. Likeliest to need mending: `Game/RideCasinoLamps.cpp` (`GGameThreadTime`, `GRenderThreadTime` and the header they come from), `Thrift` in `Game/RidePerson.cpp`.
2. Is the motion blur gone (turn the camera fast, look at the roadside at speed), and do the wheels look right at speed without it? Is the grain gone, by day, at night, and in the casino? Specks that stay in dark corners and shiny floors are from drawing few pixels, not film: `stat unit` shows how many (`DynRes`).
3. In the packed game or after the first minute in the editor: stand in the middle of the casino, facing the tables, type `Ride.CasinoTest 1` in the console and do not touch anything for a minute and a half. `unreal/Saved/CasinoTest.txt` then says in milliseconds what guests, shadows, lamps, mist, mirrors and bounced light cost. Do it once more seated across from a dealer.
4. Act on the largest line, not on a guess: guests: `ride.Guests` (11); shadows: `Ride.CasinoShades` (5); the ceiling: fewer and larger lamps (`ceiling` in `casino_parts.py`); MegaLights better than "as it is" and not noisier: switch it on for the hall. If the game's own share is above 10, it is the processor, and lamps will not help: `stat game`, people first.
5. Does the room still look right: people with soft shadows at the tables, bottles behind the bar, the front of the house at night from the road.

## Fast wheels (31 December 2026)

1. Pull, compile. New: `World/RideSpin.cpp`, `Wheels/WheelBlur.cpp`; likeliest to need mending: `FRideSheet::Mesh` and its pictures.
2. ★ `node tools/unreal/prepare.mjs wheels spins` (some ten minutes; the tires' pictures are made afresh because each now has a fast one).
3. ★ In the Output Log (Cmd): `unreal_wheels.py`, `unreal_cars.py`, `unreal_traffic.py`. No map has to be built again.
4. Look, on a sunny day from the side and from behind, with a rim of the workshop, a car's own, police and traffic: from standing to 100 mph the spokes should run together without a jump and never stand still or turn backwards; the brakes should show through. A sheet that is not there: is it facing the wrong way (`FRideSheet::Mesh`, the order of the corners)? Too bright in the shade of the fender: `r.TranslucencyLightingVolumeDim`, or darken `Color` in `M_RimSpin`.

## Only what has changed (2 January 2027)

The player: an update must never mean the whole map again. `build` now looks at what came out, not at what ran (tested with a pretended PC, `node tools/unreal/build_test.mjs`; not yet with Unreal):

- **Cars**: only those whose own folder in `Import/CarParts` came out different. Only a change of `unreal_cars.py` itself makes all of them.
- **Houses**: a model or picture that comes out as it was keeps its old date, and `unreal_homes.py` passes it over.
- **The map's data**: from the first script on that has changed (`all.py --since`), if `work/world` is still there. Keep that folder.
- **The map's ground**: `tools/world/changed.py` compares the new map with the one whose ground stands in Unreal (`Import/ground.ride`), and `unreal_ground.py` makes only the squares that differ. All of it only if roads, towns or meetings were added or taken away, or more than 2000 squares differ. A change in `World/RideMesh.cpp` is not noticed by this, as before.
- **Stops, city, race park with casino**: each by itself, only if its own script or what it reads is different. New materials no longer make the map again.

`--have` and `--plan` only read and write notes: no fetching, compiling or settings files. Before code is pushed from anywhere: `python tools/unreal/check_names.py` (two things of one name, names that are gone; it finds both mistakes of 2 January).

First time on this PC: `build --plan`. If it wants things that are made already ("not done yet", or a whole map), because steps were run by hand before: `build --have <commit>` with the commit that everything here was really made from (version 2: bb1fe0f), then `build --plan` again. **Never let it make the whole map without asking the player**: `world-start` in the list, or `world-land` with anything but "... of some 7000 squares", means that.

## Quick builds (31 December 2026)

`node tools/unreal/release.mjs "What is new" --quick --dry` compiles, but prepares (cooks) maps, cars and people only as far as they changed; when only code or data did, not at all. It says at the start what it does and why, and at the end how long it took. New settings, shaders, modules, another Unreal, or code that changes what is saved inside maps (`UPROPERTY` and the like) make a full build by themselves, and so does a quick one that fails. Rules in `quick.mjs`, tested by `quick_test.mjs`; **never run with Unreal.**

- The first build must be a full one, without `--quick`: it writes down (`Saved/Release/prepared.json`) what the next ones may go on from.
- The first quick one: write the minutes down here, against those of a full one. Then play it: garage, one drive, house, casino. `skip` relies on Unreal's `-skipcook`, `some` on `-cookincremental`, which Epic still calls beta: for a version with new maps or models do a full one before sending.
- Never empty `unreal/Saved/Cooked`.

## Wheels, rain, buttons, smoking (1 January 2027)

Reported by the players, mended in the cloud, never tried in Unreal. Do it with the first compile, before the pack.

1. Compile. ★ `python tools/unreal/car_parts.py unreal/Import/Cars unreal/Import/CarParts`, then `node tools/unreal/prepare.mjs spins` (the tires must have been made: `prepare.mjs wheels`).
2. ★ In the Output Log (Cmd), in this order: `unreal_materials.py` (first: it adds the number `Rain` the others ask for), `unreal_effects.py`, `unreal_weather.py`, `unreal_wheels.py`, `unreal_cars.py`, `unreal_store.py`. No map has to be built again.
3. Wheels: every car, stock, on the spot and at speed, from the side and from behind. No wobble (SVJ), dark rubber with readable letters on both sides, slicks on the NASCAR and the GT3 R, size on the wall, tires bulge where they stand.
4. Rain: the card Rain, then the weather Rain in a shared world. Falling rain near and far, splashes, rings in puddles, drops on the windscreen from inside and outside, beads on the paint that go back along the car above 30 mph, dry paint in the house's garage, dry inside. `stat gpu` with and without: more than 1.5 ms for the rain means fewer cards (`FallMany` in `RideFall.cpp`) or beads from nearer only (`Sharp` in `unreal_cars.py`).
5. Buttons: drive 60 mph and more, point at the screen's buttons and the car's own ones. What lights up must be what is under the mouse, in every car.
6. Smoking and drinking by a short and a tall person: the tip at the lips. Smoke thin and round from the side. Beards in the evening with a lamp behind the head: no bright edge. The McLaren's doors: no streaks.

## Mirrors, hair and motion blur (31 December 2026)

Reported by the players in version 1, mended in the cloud, never tried in Unreal. Do it with the first compile, before the pack.

1. Compile. ★ In the Output Log (Cmd): `py "<repository>/tools/unreal/unreal_cars.py"` (the mirrors' new glass; "Cars mended" below asks for the same script, once is enough) and `py "<repository>/tools/unreal/unreal_humans.py" finish Clerk`.
2. Mirrors: sit in the SVJ on a road with traffic behind. All three show the road behind, upright, a car that comes up on the left is in the left one, as bright as the world around it; by day, at dusk, in a tunnel. Then every other car. `stat gpu` with `Ride.Mirrors 45` and `0`: if it costs more than 2 ms, lower the number.
3. Hair: look for `Ride hair:` in the log; it must say `dye found`. Menu, page You: all eleven colours, on hair, eyebrows and beard, in daylight and in the casino. No orange eyebrows. The player's photo of a blond woman outdoors (sun from behind) also had the shaded half nearly black, with single white strands: look there again from the phone's camera. If it is still so, try one at a time in the console `r.HairStrands.SkyLighting.IntegrationType 1` (may be grainy: the player does not want grain) and `r.HairStrands.SkyLighting.ScreenTraceOcclusion 1`, look at hair by hair and at hair cards, and keep what helps in `DefaultEngine.ini`.
4. Settings, "Motion blur": pull the slider while driving; 0 is quite sharp.

## The Huracan, rims, menu camera, dyno, controllers (31 December 2026)

Never tried in Unreal. Do it with the first compile, before the pack.

1. Compile. New: `Force/PadLoop`, `Game/RidePads`; likeliest to need mending: the calls to `FSlateApplication::OnController...` and `IPlatformInputDeviceMapper` in `RidePads.cpp`.
2. ★ `node tools/unreal/prepare.mjs --again cars sounds wheels spins`, then `node tools/unreal/prepare.mjs --again ambience`: `sounds` empties the folder the ambience lies in.
3. ★ In the Output Log (Cmd): `unreal_wheels.py` (the brushing), `unreal_cars.py` (all; for this alone `unreal_cars.py huracan huracan_twin`), `unreal_ui.py` (its three pictures in the menu). Sounds need no import; if there are none, see how the other cars' got in.
4. The Huracan: Cars, it stands before the two prize cars. Body: "Twin turbo" off and on. Do both doors open whole, without a strip left standing; do both lenses of each headlight shine and the white strips by day; do the flames last about two seconds after letting go at high revs; do its dials read right.
5. Garage, Rims, any of ours, finish "Brushed Clear": no patches; close up fine lines along the spokes and round the lip.
6. Cars: is every car whole between its name and its figures? In a narrow place a wall may stand before the camera: say so.
7. Dyno with the 765LT: only the rear wheels turn. With the SVJ: all four.
8. Controllers: Menu, Controls, first row. Try an Xbox pad and a PS5 or PS4 pad, by cable and Bluetooth, with Steam open and closed. Each press must count once. "No controller found" with a PS pad in hand: is it in Windows' `joy.cpl`?

## The next pack: the big map and houses only, as small as it goes (31 December 2026)

The player wants one map with the houses in the next version, not the single maps. Order:

1. Everything new first: "Fast wheels", "Cars mended", the houses, "The big map". None of the last two has ever run in Unreal. Do not go on until the big map and the houses can be driven through and hold 60 frames.
2. ★ Commit nothing, but copy `unreal/Content` somewhere safe (or at least `Maps` and `World`): the way back.
3. ★ In the Output Log (Cmd): `py "<repository>/tools/unreal/pack_size.py" --world`. It only looks, and writes `tools/unreal/pack_size.txt`: what is big, and what the game never uses. Read the list with the player. If something is on it that the game does use, tell the script's `patterns`, do not go on.
4. ★ With the player's yes, Unreal shut, in PowerShell: `python tools/unreal/pack_size.py --move`. It takes the files of the old maps and of everything unused out of `unreal/Content`, to `unreal/Saved/NotPacked`; nothing is deleted and no model is written anew. `--back` undoes it: do that before the next `build`. What is used is also read from `unreal/Data` (who wears what is only in `people.txt`).
5. ★ `node tools/unreal/release.mjs "What is new" --dry`. By itself it now starts the game on the big map, leaves out the `.ride` files of maps that are gone, packs at Oodle's highest level (slower to pack, same picture, same speed) and presses maps and sounds in the upload. Compare the size with version 1. Play the packed game: every car, shop, house, casino, race park, people. What is missing there was moved wrongly.
6. ★ With the player's yes: the same with `--packed`. **Friends need the new "For a Ride.exe"** from `For friends`: the one that came with version 1 cannot read the pressed parts.

Without `--world` the script only finds what nobody uses and keeps all maps.

After people have been built anew (`unreal_humans.py`): `unreal_slim.py` in the Output Log (Cmd), before packing. It halves the skin pictures of the bodies, 8192 dots wide as they come, 1.7 GB in the pack.

Room on the disk: `pack` first takes away what it makes anew anyway (`Saved/StagedBuilds`, some 12 GB, and the packs of the last upload), says how much is free and stops before it begins if that is under 28 GB (40 where nothing has been prepared yet). Not measured on the PC yet. Never delete `unreal/Content`, `unreal/Data` or `unreal/Import` to make room: the maps and models are only there.

How long it takes (1 January 2027, this PC): a full pack 36 minutes the first time, 14 when most is prepared already; about 31 GB of free disk. Version 2 is 10.8 GB to upload (version 1: 13.2), the game on the disk some 12.5. Its upload took 2 hours 58 minutes (12:07 to 15:05, 0.9 to 1.0 MB a second); GitHub hung up about 50 times (HTTP 408), which packs of 128 MB made harmless. Checked afterwards: all 83 files on GitHub have the same SHA-256 as here. Version 2 still takes parts out of the packs of version 1: never delete the release `game-1`.

## Cars mended, and new traffic (31 December 2026)

1. ★ `python tools/unreal/car_parts.py unreal/Import/Cars unreal/Import/CarParts`, then `node tools/unreal/prepare.mjs spins`, then in the Output Log (Cmd) `unreal_cars.py`. No export, no maps. If "Fast wheels" above is still to be done, do the first command before it and its steps cover the rest.
2. Look: no black patches on wheels and tires from any side; the Nismo's red stripe and "400R" whole; at speed the brake disc and caliper show through the spokes of the McLaren, SVJ and Trackhawk.
3. ★ Only the player can do this, with their own Epic account: on fab.com get "City Sample Vehicles" (free, Epic Games; may only be used in Unreal) and add it to this project. It is large.
4. In the Output Log (Cmd): `py "<repository>/tools/unreal/list_vehicles.py" /Game/<the folder it came in>`; commit and push `tools/unreal/vehicles.txt` (names and sizes only; never the pack itself). It says whether the cars have cabins and wheels of their own, and the traffic is fitted from that. Not tried in Unreal.

## Tonight: this PC, which last built 63b3a77 (30 December 2026)

For Claude on the player's PC. All work is merged on `claude/dazzling-tesla-3mexac`; the casino's branch is no longer needed. Keep the order, work alone, keep tokens low, mend errors one by one, commit and push what was mended. Never delete `unreal/Content`; upload nothing before the player says so. After every part tell the player in a sentence what works.

**Part 1, about an hour, mostly waiting: last night's version for friends.** So that there is something to play, and packing is known to work before anything new comes in.

1. Close Unreal. `git status` and `git log -1`. Is this 63b3a77 with nothing unsaved? If not, stop and tell the player.
2. `git fetch origin`, then `git checkout origin/claude/dazzling-tesla-3mexac -- tools/unreal/release.mjs unreal/Config/DefaultGame.ini`: only the two files that pack.
3. Not `release.mjs` alone: it fetches the newest code first. Copy the files it copies, run its `RunUAT` command by hand, then `node tools/unreal/release.mjs "The first version" --packed --dry`. What it needs once (Go, `gh`): "Giving the game to friends".
4. The player plays `unreal/Saved/Release/Windows/ForARide.exe`: all three maps, cars, sound, shops.
5. `git restore --staged --worktree tools/unreal/release.mjs unreal/Config/DefaultGame.ini`.

**Part 2: the new code.**

6. A copy of `unreal/Data/highway.ride`, `unreal/Content/Maps` and `unreal/Import/City` outside the project: the way back if the highway goes wrong.
7. `git pull`, then compile. Never compiled in Unreal: about 180 files, most of them plain C++ that is tested. Errors are likeliest in `Game/RideCasino`, `Game/RideCasinoFolk`, `Game/RideStands`, `URideMouth` in `Game/RidePerson`, `World/RideCrowd`, `Game/RideDyno`, `Game/RideTrack`, `Game/RideChute`.
8. Start the game on the forest before going on: does everything of yesterday still work?

**Part 3: models and maps.** Outside Unreal:

9. `node tools/unreal/prepare.mjs prize racepark wheels store ambience`, then `python tools/unreal/car_parts.py unreal/Import/Cars unreal/Import/CarParts` (the shift lights), `python tools/unreal/traffic_parts.py src/scenery/traffic.bin unreal/Import/City` (the coupe that stood crooked).
10. `node tools/unreal/prepare.mjs casino`: needs Blender as a Python package, see step 2 of "The casino". If it cannot be had, leave out everything about the casino and go on: the game runs without it as long as there is no `unreal/Data/casino.txt`.
11. The casino's ground: step 3 of "The casino". It reads `unreal/Import/highway_plain.ride`. Not there? `node tools/unreal/export_map.mjs work/plain`, `python tools/unreal/mountains.py work/plain/highway.ride`, and copy that to it. Then the test on the finished map, which found the valet driving into parked cars: `unreal/Tests/House.cpp` with `unreal/Data/highway.ride unreal/Data/casino.txt`, 0 wrong.

In Unreal's Output Log (Cmd). **Not `unreal_all.py`**: that is for a new PC, does hours of work again and sets the forest's level anew.

12. `unreal_wheels.py`, `unreal_cars.py` (all, with `sp3` and `gt3r`), `unreal_store.py`, `unreal_traffic.py`, `unreal_park.py parts`. The dyno, drag tires and the parachute can be tried now, on any map.
13. The race park: `unreal_scene.py evening racepark 118 m4`, bake as the other maps, `unreal_park.py`. Then `unreal_crowd.py 3` for one person, and if they look right `unreal_crowd.py` for all.
14. The highway: `unreal_city.py highway`, bake again (the land has changed round the casino), `unreal_casino.py`.

**Part 4: play, then pack.**

15. The player tries, F9 for the frame rate on each map: dyno, a run down the strip, a race against somebody, the circuit, the parachute; then the casino. What to look at stands under "Everything at once", "The casino" and "New: the race park, the dyno, money" below.
16. `node tools/unreal/release.mjs "Race park, casino and prize cars" --dry`, play the packed game, and look above all whether race park, casino, voices and crowd are in it. Upload when the player says so.

It is long for one evening. Good places to stop, with a game that works: after 5, after 12, after 13.

## Everything at once: the whole list in order (30 December 2026)

For a PC on which nothing has been made yet; the player's own has the list above. **None of these has been tried in Unreal.** Each step says what it needs from the ones before, so keep the order. Where something goes wrong, stop there and send the red lines.

1. ★ `git checkout claude/dazzling-tesla-3mexac`, `git pull`.
2. ★ `python -m pip install bpy` (Python 3.13, see the casino below), then `node tools/unreal/prepare.mjs`. About an hour the first time. If much is there already: `node tools/unreal/prepare.mjs prize casino racepark wheels ambience`.
3. ★ The casino's ground, step 3 of "The casino" below.
4. ★ Open `unreal/ForARide.uproject` and let it compile. Most of the errors to expect are here.
5. ★ In the Output Log (Cmd): `unreal_all.py gt2rs m4 svj trackhawk mclaren nismo rx7 nascar gtd sp3 gt3r`. It also makes the race park's parts and its asphalt, kerbs and gravel, which must be there before that map is baked.
6. The people (`unreal_humans.py`: `look`, `build`, `dress`, `note`), as under "phone, doors, gas stations" below. The player signs in to Epic. Without them the casino has no dealers and the race park no crowd.
7. ★ The highway with the city and the casino: step 4 of "The casino". It also brings in the town's cars, which stand parked at the race park.
8. ★ The race park: `unreal_scene.py evening racepark 118 m4`, bake as the other maps, `unreal_park.py`.
9. ★ The crowd: `unreal_crowd.py 3` first, which makes one person in eight poses; look at `/Game/World/Crowd`. If that is somebody in the right clothes, sitting and standing: `unreal_crowd.py` for all sixteen. The stands are full the next time one plays.
10. Look at the park: do the signs read from left to right; does the wire of the fences look like wire up close and like a veil from afar; do the flags hang on their poles; do people sit on the benches and not in them; does a cap sit on the head; do people nearby change without a jump from model to living body. Frame rate at the start of the strip with `stat unit`: at least 60. Too slow: `ride.CrowdAlive 0`, then `ride.CrowdShadows 0` and open the map again; say which of the two helped.

## The houses (31 December 2026)

Nothing of it has been tried in Unreal. `Game/RideHomes` was only checked against stand-ins for Unreal's types, `unreal_homes.py` against the stand-in for its editor.

1. ★ Build the C++. New: `Game/RideHomes`, `Homes/Place`, `Homes/Neighbors`, `Homes/Dress`; small hooks in `RideFoot`, `RideCar`, `RideScreen`, `RideMapSubsystem`.
2. ★ `node tools/unreal/prepare.mjs houses`: fetches the scans (1.8 GB), then makes the models. Needs Blender as a Python package, as the casino does. Without this step the game has no houses to look at.
3. ★ The lots, on each map's file before `city_layout.py`, from a map as it was before the town: `python tools/unreal/home_lots.py canyon unreal/Import/canyon_stops.ride unreal/Import/canyon_homes.ride` and `... highway unreal/Import/highway_casino.ride unreal/Import/highway_homes.ride`; then `city_layout.py` and `road_layout.py` read those instead. The race park has its lots from `prepare.mjs racepark`. All three write into `unreal/Data/homes.txt`; without it a map has no houses. Friends need the same map files.
4. ★ Bake the ground of the three maps again, then in the Output Log (Cmd) `unreal_homes.py`, after `unreal_materials.py`. It also puts `home_parts.txt` into `unreal/Data`.
5. Look at, in this order:
   - Drive to a lot on the canyon's coast road, stop before the garage. Does the ground meet the house without a step or a gap, does the garage door open for you (once you have walked up and chosen "Move in"), do walls stand where one sees them.
   - Which way round: is the front of the house towards the road, do doors and lifts move where their frames are. If everything is mirrored, `In` in `RideHomes.cpp` and `Standing` in `Homes/Dress.cpp` are the two places.
   - Lamps too bright or too dim: `HomeLevel` in `RideHomes.cpp`, the same number as `LEVEL` in `ride_rooms.py`, by which materials glow; change both together.
   - Stairs, the garden's paths, the elevator of the penthouse with a car on it, the lifts (F beside them), a second car below one.
   - **The frame rate** in the garage with twelve cars, in the living room with the aquarium, and in the penthouses' street. `stat unit`, `stat gpu`. `stat unit` says whether the processor (Game) or the graphics card (GPU) is the slow one. Too slow, in this order: `r.MegaLights.EnableForProject 1` in the console, to see whether it does the lamps for less; `LampsShade`, then `LampsLit` in `RideHomes.cpp`; the number of parked cars (`Most`); triangles (`MOST` in `houses/house_looks.py`, then `prepare.mjs --again houses`).
   - With a friend: do both see the same house, colors and cars, does the car one is lent wear its owner's paint, and does one's own look come back afterwards.
   - A change on the page House in the menu shows within a second or so while one stands in the house.
   - Work on a car at home: E beside one of one's own. Does the camera go round it without a wall or a neighbor in the way, does new paint show at once.
   - The trophy wall: win a race, or type nothing and just drive 180 mph; is the trophy on its shelf at home, does its plate read well from a step away.
   - A party: F in the living room with music on. Is it clear inside and dull outside, do the guests stand on the floor with their glasses in their hands and not in the furniture, are faces still well lit, `stat unit` with nine guests (`ride.PartyGuests 4` for fewer). With a friend: do they hear it, may they come in.
   - A car show with a friend: open it, vote, is the money there.

## The big map (31 December 2026)

Forest, canyon, highway, city, race park, casino and neighborhoods as one map of 36 by 21 km, 190 miles of road. Nothing of it has been tried in Unreal. The separate maps stay beside it until it is proven; do them first, because it uses what they bring in (models, houses, plants).

1. ★ Build the C++. New: `Driving/Lands.h`; changed for it: `RideWorld`, `RideForest`, `RidePlants`, `RideMesh`, `RideMap`, `RideEditor`, `MapView`, small lines in `RideCasino`, `RideTrack`, `RideStands`, `RideFoot`, `RideCar.h`, `RideScreen`, `RideMood`.
2. ★ `node tools/unreal/prepare.mjs stops world`: the first makes the models of the gas stations and views, the second makes everything about the map afresh in `work/world`, without touching the maps there are. Some ten minutes. It writes `unreal/Data/world.ride`, `.lands`, `.names`, `.shops`, `casino_world.*`, and the lots of the big map in `homes.txt`. A step that fails says its number; go on from there with `python tools/world/all.py work/world <number>`. Friends need the same files.
3. ★ The plants of both countries must be there: `unreal_plants.py` and `unreal_plants.py canyon`; also `unreal_materials.py` once more (the ground between canyon and forest is new), `unreal_traffic.py`, `unreal_homes.py`.
4. ★ In the Output Log (Cmd): `unreal_world.py gt2rs 1 2`. Press Play: does one stand on the road, does the ground look right. Then `unreal_world.py gt2rs 3` for everything else: some 7,000 pieces of ground, an hour or more.
5. Look at, in this order:
   - **The frame rate** (`stat unit`, `stat gpu`, F9): downtown on both sides of the bay, on the bay bridge, on Summit Road looking down. Too slow: is it Game or GPU? The land lies in blocks (`Square` in `RideWorld.cpp`), houses in squares of 2 km and small things have a distance at which they go (`many` in `unreal_city.py`).
   - Memory and how long the level takes to load. If it is too much, the next step is World Partition: every actor already belongs to one place, none spans the map.
   - Shaking far from the middle (14 km and more): the wheels, the dashboard, plants. Unreal counts in doubles, but a material that works with world positions may not.
   - Where countries meet (Canyon Link, Ridge Road, Forest Link): does the ground change softly, do the right plants stand on either side.
   - The water: sea and lakes at their shores, and whether the sea goes on to the horizon.
   - Interchanges: up and down every ramp, no step where it leaves the highway; signs before exits can be read in time.
   - The houses' street of towers, the lots of the glass houses and the estates.
   - The map screen (G): names, lakes, going to a place puts you on its car park.
   - The race park: crowd, lights and race cars where the track is. The casino: doors and tables.
   - A chase from the highway onto a small road and back; traffic on the ramps.

## The casino (30 December 2026)

Merged on 30 December 2026. Nothing of it has been tried in Unreal: the C++ in `Game/RideCasino` was checked against stand-ins for Unreal's types, the script against the stand-in for its editor.

1. ★ Build the C++. New: `Game/RideCasino`, `Casino/`, `Net/Tables`, `Net/Felt`, `Net/House`, `Net/Floor`, `Net/Crowd`, `Net/Valet`, `Game/RideCasinoFolk`; small hooks in `RideFoot`, `RideCar`, `RideCrew`, `RideStore`.
2. ★ `node tools/unreal/prepare.mjs --again casino` (textures and models, a minute). It needs Blender as a Python package (`pip install bpy`), tried with 5.3.1, which exists for Python 3.13 only. If this PC has another Python: `py -3.13 -m pip install bpy numpy pillow`, then `py -3.13 tools/unreal/casino_surfaces.py unreal/Import/Casino` and `py -3.13 tools/unreal/casino_parts.py write unreal/Import/Casino`.
3. ★ The place, beside the rest area where everybody starts. From the map as it was before the city (`unreal/Import/highway_plain.ride`):
   `python tools/unreal/casino_lot.py unreal/Import/highway_plain.ride unreal/Import/highway_casino.ride`, then `python tools/unreal/city_layout.py unreal/Import/highway_casino.ride unreal/Data/highway.ride unreal/Import/City highway`, then `road_layout.py` from `highway_casino.ride`. The first also writes `unreal/Data/casino.json` and `casino.txt`, without which the game has no casino. Friends need the same map file. The house became larger and stands elsewhere on its ground since the first version: whoever has made the map with the older one makes it again from `highway_plain.ride`.
   Then `node tools/unreal/make_ambience.mjs`: the room's own sound (`ambience_casino.wav`).
4. ★ In the Output Log (Cmd), with the highway's level open: `unreal_city.py highway`, bake as before, then `unreal_casino.py`.
   For the drinks in tumblers: `node tools/unreal/prepare.mjs --again store`, then `unreal_store.py`.
5. Look at, in this order:
   - Outside: does the forecourt lie on the land without a step or a gap, do cars stop at the house, do the doors slide as you come near, does the picture get used to the light inside.
   - The room: are lamps too bright or too dim (`LEVEL` in `unreal_casino.py` is the one number for all of them), do wood, leather, marble and felt look like themselves, are cards sharp and the right way round. If a card shows the wrong face, look at `which` in `M_CasinoCardFace`.
   - **The frame rate**, with guests and without (`ride.Guests 0`, then `ride.Guests 11` in the console): `stat unit` and `stat gpu` just inside the doors, on the slot machines' side and at the poker table. At least 60 with some to spare. Too slow: `lamps` in `casino_parts.json` are counted when it is written; try fewer shadows, then the 35 lights of the ceiling (`ceiling` in `casino_parts.py`), or MegaLights for this room.
   - The guests: do hands hold the glass, does the tray lie on the waiter's hand, do they sit on the chairs and not in them, do feet slide when they walk.
   - A big win: `WinCheered` in `Casino/Club.h` set to 1000 for a moment makes it quick to try. Are the lights strong enough, does nobody find them annoying.
   - The valet: stop under the roof along the house, walk to the desk, F. Then the same with a friend looking on.
   - Craps: do the dice stop with the right number on top (`Placed` in `RideCasino.cpp` turns them), is ON up on the puck, do friends stand and not sit.
   - The rope: shut without a gold card, open with one, the prompt before it.
   - The drinks in tumblers, in the first person: does the drink stay level, is the orange where it should be.
   - The board of wins and the cash machine by the doors: is the board's writing in its rows.
   - The voices: does everybody have one that suits them, are they loud enough over the room and not too loud (`VoiceSound::Loud`), do they speak too often (`Net/Banter`), does the croupier call the number when the ball lies and not before. Do lips move, downwards, without the face coming off the neck; if anything about a face is wrong, take the `Talk` calls out of `RideCasino*.cpp` and the rest still works.
   - The phone's casino page (T, then B): can it be read in the hand, and with the right mouse button held.
   - The slot machines: do the reels show whole signs with the winning one on the line, do they run downwards, are they the right way round (`M_CasinoReels`); does the jackpot over them read from left to right.
   - The big wheel: does it turn clockwise, does the arrow stand on what one is told. If it turns the wrong way, the sign of the roll in `FRideCasino::Turning`.
   - The steps to the raised floors, walked up and down; the bar (a beer lands in the hand); the sound of the room, inside and as the doors open.
   - Sit down with F: is the chair under you, are the eyes as high as somebody's who sits, does Space get you up again beside the chair.
   - Do dealers face the table, do their hands go to the cards, do their arms go through the table.
   - Cash: note it before, play, get up, compare. Then stop the game in the middle of a hand and start it again: nothing may be missing.
   - Two windows, as for playing together: do both see the same cards on the table, does one see the other sit, and nobody else's own cards.

## New: the race park, the dyno, money (30 December 2026)

1. ★ `git pull`, build the C++. New and never compiled in Unreal: `Game/RideDyno`, `Game/RideTrack`, and hooks in `Game/RideCar`.
2. ★ `node tools/unreal/prepare.mjs --again racepark wheels`, then in the Output Log (Cmd) `unreal_wheels.py` (the slicks) and `unreal_park.py parts`. The dyno works on every map from here on: menu, Dyno, Enter.
3. ★ `unreal_scene.py evening racepark 118 m4`, then `unreal_park.py`, then bake as the other maps.
4. Try, in this order: the dyno with every car; a run alone down the strip; somebody who asks for a race; the circuit alone, then a race with others; the Times page. What to look at stands in [PORT.md](PORT.md) under "The race park".
5. With a second PC and the same build: the strip against each other, then the circuit together.

## New since the forest first ran: phone, doors, gas stations

With a star: Claude, through Remote Control. In this order, from the project's folder:

1. ★ `git pull`, then `node tools/unreal/prepare.mjs --again cars phone store`. The cars again because their doors are separate parts now. About 900 MB is downloaded, once.
2. ★ `python tools/unreal/more_parts.py unreal/Import/Props unreal/Import/StopParts ShopTimberline ShopNorthwoods ShopShoulder SlideLeaf CoolerDoor skins`, then the same with what stands inside them (`tools/unreal/shop_inside.py` draws it, in parts, because one big mesh gets no light thrown back inside: `Shop…_Ceiling`, `_Room`, `_Signs`, `_Cooler`, `_Counter`, `_Cash`, `_Behind`, `_Back`, `_Shelf0` to `5`; without any names it makes everything), then `python tools/unreal/forest_stops.py` as it was run for the stops: it also writes `unreal/Data/forest.shops` now, without which nobody can go in.
3. ★ Build the C++. `Game/RideStore`, `Game/RideBody`, `Game/RideFoot` and the doors in `Game/RideCar` have never been compiled in Unreal: mend what the compiler finds.
4. ★ In the Output Log (Cmd): `unreal_cars.py` with all cars, `unreal_phone.py`, `unreal_store.py`, `unreal_stops.py`.
5. The people. Built by script from Epic's MetaHumans; it works in 5.8.4 (needs the MetaHuman content that comes with the engine, and the player signed in to Epic).
   - The player, once: sign in to Epic in the editor when it asks.
   - ★ `unreal_humans.py look`: lists all ready-made people and things to wear, with pictures in `unreal/Saved/People`. Show the player the pictures. They have chosen the kind of clerk and dealer already (see `wish` in `tools/unreal/humans.json`): propose the two or three closest for each. For the menu's page You propose six guys and six girls who differ clearly. Write the names into `from`. Look too whether the words under `styles` and `wear` find the right hair and clothes among what there is.
   - ★ `unreal_humans.py build Clerk` first, alone. If that works, `build Dealer`, then `build` for all: some minutes each, on Epic's servers. `finish` afterwards changes hair, beard and the colours of hair and clothes in a moment, as `tint` and `cloth` in humans.json say. One editor for each person: it keeps gigabytes of memory otherwise.
   - Clothes: Unreal itself only brings a white T-shirt and shorts. The free pieces by Epic Games named under `fab` in humans.json go into the player's own library on Fab (they do that, or say yes to it) and are downloaded in the launcher; then, with Unreal closed, `python tools/unreal/outfits.py` links them into the project and says what is missing. `wardrobe` in humans.json says who can wear what: eight outfits for guys and eight for girls, in the order of `GuyWears` and `GirlWears` in `UI/Menu.cpp`. `build` dresses each person in all of them (`dress Guy1 4 5` only in some), three quarters of a minute each: a body of its own for each, without the skin that is under the clothes, in `MetaHumans/Worn`.
   - Figures: `body` in humans.json, in centimetres (`height`, `waist`, `hip`, and every other measure Unreal shows). Hair has to be bound with Epic's own head as the source, or it sits ten centimetres too low.
   - Look at: menu, You. Does the person stand beside the car and look at you; does every choice change something; does the hair sit on the head; do the clothes fit without skin coming through; are the colours those of the menu? What has no counterpart is said in the Output Log. Take a choice out of `PersonRows` in `UI/Menu.cpp` rather than leave one that does nothing.
   - If the script cannot be made to work: right-click in the Content Browser, MetaHuman, MetaHuman Character, choose somebody, Assemble (UE Optimized, High), and call them Clerk, Dealer and Friend.
6. Try it at Timberline Gas (the garage's place, or the order `park` in `unreal/Saved/Do.txt`): F out of the car, in through the sliding door, F opens a cooler, F again takes a bottle, F at the counter pays, the mouse wheel chooses cigarettes. The cash machine gives hundreds. The shady one stands round the right-hand corner and has nothing to sell while police are about.
   - Hands: 1 a beer, 2 a cigarette, 3 a joint, 4 the money fan, 4 again the whole arm, 4 again away. Hold the left mouse button to drink or draw; V throws it away; T the phone.
   - Look at: do bottles, cigarette and notes sit in the fingers and not beside them; does the beer stay level when the bottle tips; is the glass clear, green and brown; does smoke face the eye; do labels read the right way round.
   - Without the money: walk out with a bottle and see the clerk call it in.
7. The police: ★ `unreal_cars.py viper charger explorer` (it also makes `M_PoliceLed`). Under Settings, Police chooses how hard they are. Look at: do the light bars flash on the glass and not beside it, do red and blue sweep over trees and mist without costing frames (their two lamps a car are in `World/RidePolice.cpp`), is the siren behind you when the car is, and does the picture go round the car when they catch you.
8. The suspension: ★ `node tools/unreal/prepare.mjs --again chassis`, then `unreal_chassis.py` in the Output Log (Cmd); `Game/RideRig` is new too. Open the garage, then Suspension. Look at: do the coilovers stand between the lower arm and the body on all four corners, do they shorten and lengthen as the posts move, do the springs' coils close up when a ride-height or spring dial moves, is the see-through body clear and not milky (`Edge` in `M_XRay`), and does the car come back solid when you leave the page. Then drive the same bend with Comfort and with Track: the difference should be plain.
9. Playing together. ★ `Game/RideLine`, `RideParty` and `RideCrew` are new. If the compiler does not know `SteamSharedModule.h` or `steam_api.h`, set `bSteam` to false in `ForARide.Build.cs` for now and tell the player.
   - ★ First alone, two windows on this PC: start the game twice with `-game -windowed -ResX=1280 -ResY=720 -RideUdp`. In one Menu, Friends, Open a room; type its code in the other. Look at: does the other car stand on the road and not in it, do its wheels turn, do its lights, brakes, doors and paint follow, is the traffic the same in both windows, does the name stand over the car. Then get in beside the other one (F at the right-hand door) and be driven: does the picture stay still in the seat? Close the first window: the second must go on with the same traffic.
   - Then with a friend, both with Steam running: open a room and read out the code, or Invite from Steam. Both need the same version of the game. Steam will say you play Spacewar: that is Valve's number for trying things out.
   - Voice: hold N. Settings for it are on the page Friends.
   - People on foot look the way each friend has chosen on the page You.
10. Newer still, no work of its own: ★ `node tools/unreal/prepare.mjs --again sounds` (police engines, thunder) and `unreal_materials.py` once more (`M_Bolt`). Choose the weather Rain and wait half a minute: does the bolt stand behind the trees and not before them, does the sky light up without the picture stumbling, does the thunder come later? With a friend on foot: is the bottle in their hand, and does it reach the mouth?
11. Music: ★ `node tools/unreal/prepare.mjs music`, once. In the car K plays, J and ; change the song, - and = the loudness, O the driver's window (on a controller the cross, down: tap to play, hold for the next). Own MP3s go into Documents/For a Ride/Music. To check: does the window go down into the door without poking through it; and with a friend, headphones on, let them drive by with music and the window open: it has to come from their car, one ear after the other, not from inside one's own head.

## Newest: everything from the browser game (29 December 2026)

About a hundred new or changed C++ files that no Unreal has seen. Build first, before anything else, and mend error by error.

1. ★ `git pull`, then `node tools/unreal/prepare.mjs --again cars sounds ambience effects music`. The cars again: buttons, screens, wipers, mirrors, paddles, lights and the garage's parts are pieces of their own now, and they come from another branch than before.
2. ★ Build. New in `ForARide.Build.cs`: `ApplicationCore`, `WebBrowser`. Names most likely to need mending: `Game/RideInside`, `RideCabin`, `RidePaint`, `RideEffects`, `RideFall`, `RideTube`, `RideMood::Sky`, `RideCar`.
3. ★ Output Log (Cmd): `unreal_materials.py`, `unreal_effects.py`, `unreal_weather.py`, `unreal_cars.py` with all cars and kits, `unreal_ui.py`, then `unreal_plants.py`, `unreal_stops.py`, `unreal_city.py` for snow on them. Or all at once: `unreal_all.py` with the names of the cars.
4. Look at, in this order, one at a time:
   - From the seat (C): are the eyes where a driver's are; do screen and dials show the right way up, sharp and not glaring by night; do the needles stand above the dial and move; does the mouse find the buttons, and V lean over to the screen; End looks up at the lamps.
   - The person at the wheel: do the fingers close round the rim, do the feet reach the pedals, is there no head in the picture from the seat. Settings, Yourself at the wheel, takes them away.
   - Wipers and rain: does the blade lie on the glass; do drops run up it at speed. Mirrors: do they show the road behind, and what do they cost (`stat gpu`)?
   - Garage: each of the twelve finishes close up, stripes that go on across an open door, a carbon hood that ends at its gaps, wing and splitter that sit on the car, underglow.
   - A burnout, a slide, lifting off at high revs: smoke that is lit and not flat, marks on the road and not over it (`M_TyreMark` is the riskiest), flames with their light.
   - Page Drive, card Living; Settings, Time of day and Weather. One day in 12 minutes: does the light change without jumps, is it dark enough to need headlights but not black, what do clouds cost (`Thick` in `M_Heaps`)?
   - Tab: the map; Enter goes there. YouTube: copy a link, then +, on the page Music of the car's screen. If it stays black or says 153, the page's address in `Game/RideTube.cpp` is what YouTube does not like. New on 31 December 2026, not compiled yet: the video is drawn onto the car's own screen (`FRideTube::Draw`, `UMG` in `ForARide.Build.cs`) and no longer over the whole picture. Look at: does it move and not stand still or stay black, do hands and wheel stand before it, are its colours right, does the sound go on when one looks away.
   - Headphones: a car that overtakes on the right has to go by the right ear; the canyon answers the exhaust; wind is a rush, not a hiss.
5. The frame rate again with F9. What is new and costs most, first to be cut: mirrors, clouds, ray-traced smoke light, the number of lamps in the cabin.

## Giving the game to friends

Only once the game runs well here. Friends need Windows, Steam and nothing else.

1. ★ Once: `winget install GoLang.Go` and, if `gh` is missing, `winget install GitHub.cli` and `gh auth login`.
2. ★ A good screenshot of the game as `unreal/Saved/cover.jpg`, 1920 wide or so: it is the picture of the launcher.
3. ★ `node tools/unreal/release.mjs "What is new" --dry`: builds and packs (an hour the first time) and uploads nothing. Then start `unreal/Saved/Release/Windows/ForARide.exe` and play. What works in the editor and not here was not packed: see `DirectoriesToAlwaysCook` and `DirectoriesToAlwaysStageAsNonUFS` in `unreal/Config/DefaultGame.ini`. Look above all whether the race park, the city and the dyno are in it: they are not in `MapsToCook` and come in only through `-CookAll` and `/Game` under `DirectoriesToAlwaysCook`.
4. The game gets a project of its own on the player's account, apart from the code. The player is fine with everybody being able to see it (31 December 2026), so friends need no key: `gh auth login` (the player signs in), then `gh repo create ride-game --public --add-readme`.
5. ★ With the player's go: `node tools/unreal/release.mjs "What is new" --packed --public --to github:<the player's account>/ride-game`. It tries again by itself when the line breaks; if it stops all the same, the same command goes on where it was. It remembers the place from then on.
   - A private project works too: without `--public`, and with a read-only key for that project alone in `key.txt` beside the launcher.
6. Send friends the folder `For friends`. Windows warns about a program it does not know: More info, Run anyway.
7. From then on: `release.mjs "What is new"`, and everybody has it the next time they start. By itself, whenever there is something new on GitHub and this PC is on: a task in Windows' Task Scheduler that runs `node tools/unreal/release.mjs --if-new` every hour. Models and materials still have to be brought into Unreal by hand first.

## Building it together: two PCs that can both make an update

The player wants this to be a group's project. Code goes through git as always. The finished maps, models and people (`unreal/Content`, `Data`, `Import`) are too large for git: `tools/unreal/share.mjs` puts them into the releases of a second project, `ride-files`, and only what is new travels. Tried with two pretended PCs and a pretended GitHub, not yet with the real one.

**That project is private, and the script insists on it.** The game itself may be seen by everybody; single models of Epic's and the scans may not be handed out to everybody. Whoever builds along is invited and needs no key.

On the PC that has the maps, once, after the game itself is up (24 GB and more: hours):

1. `gh repo create ride-files --private --add-readme`, then invite the friend to both: `gh api -X PUT repos/<player>/ride-files/collaborators/<friend> -f permission=push`, the same for `ride-game`. They accept by mail or on GitHub.
2. Close Unreal. `node tools/unreal/share.mjs push "Everything" --to <player>/ride-files`. If it stops, the same command goes on.

On the friend's PC, once: step 1 and 2 at the top of this page, Go and `gh auth login`, then `node tools/unreal/share.mjs pull --to <player>/ride-files` instead of `prepare.mjs` and all scripts inside Unreal; then open the project and let it compile. `prepare.mjs cars` only when a script needs `unreal/Import/ride-cars`, which is not shared because it is in git.

Every time, on either PC, Unreal closed:

- Before work: `git pull` and `share.mjs pull`. After work on maps or models: `share.mjs push "What is new"`, and code by git. Both together, always: code and models belong to each other.
- An update for players: both pulls first, then `release.mjs "What is new" --dry`, play, and `release.mjs "What is new" --packed` (the friend's first time with `--public --to github:<player>/ride-game`). Tell the other before.
- Two versions of one map cannot be put together. `pull` stops and names files that both have changed: ask both people whose is to stay. Never choose `--theirs` or `--mine` for them.

## What to check first, in this order

1. Does the car face forwards, do its wheels turn and steer the right way, and does the steering wheel follow?
2. Do land and road meet without gaps, and is the road's grain lit from the right side?
3. Are the needles brown and lying flat, and the trees standing on the ground?
4. The frame rate of a test lap, with trees and without. The floor is 60; the goal is 77 and more.
5. The menu: are its colours as strong as the photos of the cars in `tools/unreal/pictures`? If it is washed out or nearly black, type `Ride.MenuLinear 0` in the console (key next to 1) and keep what looks right as the default in `RideOverlay.cpp`. The pictures of places and weather (`T_Scene_*`) are stand-ins: once the forest looks right, replace them with screenshots of the game, 640 x 300. Do the car photos and paint samples show, does the camera glide to the wheel for Rims, and does each paint show on the car?
   - Rims: pick one in the garage. It must sit in the arch, turn the right way when driving, and the letters on the tire must read the right way round on both sides. The tire must be flat on the road, and with the Show stance it must go up behind the fender, not through it. Count the time from picking a rim to seeing it; if it is more than half a second, build the meshes with fewer round segments in `WheelShape.cpp` (`Seg`).
   - Body kits: the car changes to `/Game/Cars/m4_apex` and so on. If it does not, that car has not been brought in yet.
6. Then the look, with target picture 1 beside the screen: brightness of the sky (`unreal/Config/Moods.json`), thickness of the mist, sheen of the road (`Wet` in `MPC_Ride`), darkness between the trunks.
