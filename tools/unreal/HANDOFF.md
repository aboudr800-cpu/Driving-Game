# For the Claude who takes over on the player's PC

Written 31 December 2026 in the cloud, by the Claude of `claude/focused-archimedes-cjxkjy`. That machine cannot run Unreal and cannot see the PC, so what only the last chat on the PC knew stands in its own note, `tools/unreal/HANDOFF_PC.md`, if it managed to write one. **Where the two disagree about the PC, believe that note, and what you find on the disk before either.**

**1 January 2027: the quickest way is now one command, `build.mjs`. "Build it with one command" at the top of [HOME.md](HOME.md) replaces the order below, and both PCs use the branch `claude/focused-archimedes-cjxkjy`.**

## What this is

"For a Ride", a driving game in Unreal Engine 5.8, for the player and close friends. It must look real, never like a cartoon, and run at 60 pictures a second or more on an RTX 3080 (the screen is 1920x1080). There are two Claudes: you, on the PC, build, look and mend in Unreal; the one in the cloud writes rules in plain C++, makes models by scripts and tests both, and has never seen the game run.

- [HOME.md](HOME.md): what to do on the PC, step by step. [PORT.md](PORT.md): how everything works and why; search it, do not read it whole. [MODELS.md](MODELS.md) and `CREDITS.md`: where things come from.
- Code: `unreal/Source/ForARide`. Everything but `Game/` and `World/` is plain C++ with tests in `unreal/Tests` (how to build each stands in its first lines). Scripts: `tools/unreal`, `tools/world`.

## Where the code stands

- `claude/dazzling-tesla-3mexac`, the PC's branch: 21ab266 (drifts) when this was written. Its last commits from the PC itself: 75931c8 on 31 December, 12:48; the two after it (YouTube on the car's screen, drifts) came from the cloud, so perhaps they were never compiled.
- `claude/focused-archimedes-cjxkjy`, the cloud's: holds all of that, and 47 or more commits that the PC does not have: the houses, neighbors, parties, car shows, trophies, one sky for everybody, the big map, and the newest: no film grain and a cheaper casino.
- Not in git, only on this PC: `unreal/Content`, `unreal/Data`, `unreal/Import` (finished maps, models, people; 24 GB and more, days of work). **Never delete them, never run `git clean`.** To hand them to a second PC: "Building it together" in HOME.md.

## First, before anything else

1. `git status`, `git log -3 --oneline`, `git stash list`. Anything not saved is the last chat's work: read it with `git diff`, commit it on `claude/dazzling-tesla-3mexac` and push. Throw nothing away. Never `git add -A` before you have seen what it would take: `unreal/Content` was not in `.gitignore` until the cloud's merge brings that line.
   One file to look at closely: `unreal/Config/DefaultEngine.ini`. Commit 75931c8 took three settings out of git as "this PC's": `r.Lumen.Reflections.DownsampleFactor=1`, `r.Lumen.HeightFog.MinDistanceForFoggingSky=2500`, `r.EyeAdaptation.CachedLightingPreExposure=6`. They may still stand in the PC's own copy, unsaved. Write them down before the merge, which changes the same file, and have them in afterwards, together with the cloud's `MaxScreenPercentage=88`.
2. Read `HANDOFF_PC.md` if it is there. Is Unreal open, or a bake, a script or a packing still running? Let it finish. One thing at a time: Unreal has to be closed to compile, and to pack.
3. Copy `unreal/Data` and `unreal/Content/Maps` to a folder outside the project, with the date in its name.
4. Start the game as it is and see that it runs. That is the state to come back to.
5. Tell the player in a few sentences what you found, and ask whether to go on with the list below.

## Then, in this order

Each part leaves a game that works. Do not begin the next before the player has seen the last one.

1. **Bring in the cloud's work.** `git fetch origin`, `git merge origin/claude/focused-archimedes-cjxkjy`, compile. The houses, the big map and the casino's savings have never been compiled in Unreal: expect errors, mend them one by one, likeliest in `Game/RideHomes`, `Game/RideCasinoLamps`, `Game/RidePerson`, `World/RideWorld`, `World/RideForest`. The maps there are go on working; houses and big map stay away until their steps are done.
2. **The casino and the grain.** If those three settings are gone from the PC, put them back first: with reflections at half resolution paint and shiny floors are grainy, which may be part of it. The casino and the grain are what the player complained about last: "really rough in the casino" and "a weird film graininess". "First" at the top of HOME.md. No map has to be built again. `Ride.CasinoTest 1` tells what costs how much. Nobody has measured it yet: the reasons in PORT.md are the cloud's reading of the code, not a finding.
   Then "Fast wheels" in HOME.md: two commands and three scripts, no maps.
3. **The houses.** "The houses" in HOME.md, on the maps there are. If `home_lots.py` was ever run on this PC before, run it again for the highway: an older one spoiled roads there.
4. **The big map.** "The big map" in HOME.md. The longest part: ten minutes of scripts, then an hour or more in Unreal. First only its steps 1 and 2 and a look. It comes last because it uses what the others bring in.
5. **Pack it for friends** (`release.mjs`, "Giving the game to friends"), only when the player says so.

"Tonight" in HOME.md is the list from 30 December. The casino, the crowd's code and packing were done from it; ask the player or look on the disk whether the race park stands (`unreal/Content/Maps`).

## How the player wants it

- Short messages in plain words, no jargon. Low token use: work alone, no helpers, short output. Commit and push as you go, and write what you learn into PORT.md.
- Quality before speed of work: photo-real, as eyes see it and not as a film camera does (no grain, no motion blur), details, realistic sounds. No brick walls. The speedometer stays as it is. Lettering on the screen: Barlow Condensed.
- Say plainly what was not tried. Never call something finished that nobody has seen running.
- Bets with the game's own cash only, never real money, no upper limit; the table's limits change by asking the dealer. The prize cars are the SP3 and the GT3 R, not the Viper. Houses and cars cost nothing for now.
- At least ten players in a room. Friends may look at one's cars at home, and drive them only if the owner allows it.
- Free models are fine, also "not for sale" ones; each goes into `CREDITS.md`. Single models may not be handed out in public: `ride-files` stays private.
- Nothing is uploaded, packed for friends or made public before the player says so. No pull request unless asked. Never force a push.
- Friends push too: fetch before you begin, merge, never overwrite.

## Working beside the cloud

You push to `claude/dazzling-tesla-3mexac`, the cloud to `claude/focused-archimedes-cjxkjy`; each merges the other's now and then. Tell the player what the cloud should know: errors that needed another way, numbers of `CasinoTest.txt` and F9, what looks wrong (a screenshot helps most). After changes to driving or maps: `node tools/unreal/match_driving.mjs 6` and `node tools/unreal/match_map.mjs unreal/Data`, before and after.

What the player still owes: engine sounds of the two prize cars, and the zip of recordings from BigSoundBank (list: `tools/unreal/sounds/WANTED.md`), which the cloud builds in.
