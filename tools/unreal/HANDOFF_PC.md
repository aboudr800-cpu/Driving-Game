# Handover from the home PC (31 December 2026)

Nothing is running: no editor, bake, script, packing or upload. Nothing was left half done.

**Last compiled and working: `5c17dad`** (editor and game, 31 December, 1 am). It was packed and driven on all four maps. `a57db5f` is the same game code plus launcher and release scripts. **Not compiled in Unreal yet:** `84368ea` (YouTube on the car's screen) and `21ab266` (drifts). Compile these first; the game that is online does not have them.

**Online:** version 1, public, `GoliathsS/ride-game`, all 10 files checked. To send: `C:\Dev\driving-game\unreal\Saved\Release\For friends`. No friend has installed it through the launcher yet.

## Finished in Unreal (`unreal/Content`, only on this PC)
- Maps, baked: Forest, Canyon, Highway (with city and casino), Racepark.
- Cars: gt2rs, gt3r, sp3, m4, m4_apex, mclaren, mclaren_updraft, mclaren_afterburner, svj, trackhawk, nismo, rx7, nascar, gtd; police: charger, explorer, viper.
- People: 12 with 8 outfits each, casino dealers and guests, own body and hands, race park crowd (simple on purpose: the player said basic is fine).

## Steps of HOME.md
- "Tonight: this PC": 1 to 14 and 16 done. 15 in part: the player drove the strip, casino and forest and reported faults, which were mended; the full list under "What to look at" was not gone through.
- "Giving the game to friends": 1 to 5 done. Not done: 6 (sending the folder), 7 (hourly task; no task was set up).
- "Building it together": **not done.** No `ride-files` project, nothing pushed with `share.mjs`. Until then maps, models and people have no copy online.
- Not done: NVIDIA's DLSS plugin (not in the project), a test with two players and passengers, listening to all sounds.

## Known faults
- Short dips under 60: slowest hundredth in the packed game forest 47, highway 54 (averages 78 and 90); canyon 82, race park 77.
- A spot of skin shows through a dealer's sleeve.
- `unreal/Tests/Felt.cpp`: 2 of 342 checks wrong, because Double and Fold never came up in the random hands.
- Not looked at: the mended click on Hit in the packed game (its test passes), the GT3 R's mirrors (checked by numbers only).
- Trees need Nanite `ShapePreservation = Voxelize`, or crowns get dark slabs from afar (PORT.md).

## Only on this PC
- `unreal/Config/DefaultEngine.ini`, never commit this copy: Unreal wrote an Android block with a `SecurityToken` into it. Three wanted lines are also only here (they were in `5c17dad` and are in the packed game). Another PC needs them under `[/Script/Engine.RendererSettings]`:
  `r.Lumen.Reflections.DownsampleFactor=1`, `r.Lumen.HeightFog.MinDistanceForFoggingSky=2500`, `r.EyeAdaptation.CachedLightingPreExposure=6`
- Not in git: `unreal/Content`, `unreal/Data`, `unreal/Import`, `unreal/Saved`. Never delete them.
- Uncommitted, made by tools: `unreal/Config/DefaultInput.ini`, `unreal/Build`, `package-lock.json` (two `peer` lines), `last.png`.
- Helper scripts: `C:\Dev\driving-game\unreal\Saved\PCTools`.

## Compile, start, pack
Never the editor and the game at once; close Unreal before compiling. Unreal 5.8.4: `C:\Users\Cole\Epic Games\UE_5.8`. PowerShell:

```powershell
& "C:\Users\Cole\Epic Games\UE_5.8\Engine\Build\BatchFiles\Build.bat" ForARideEditor Win64 Development -Project="C:\Dev\driving-game\unreal\ForARide.uproject" -WaitMutex -NoHotReload
& "C:\Users\Cole\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe" "C:\Dev\driving-game\unreal\ForARide.uproject" /Game/Maps/Forest -game -windowed -ResX=1920 -ResY=1080 -ForceRes
& "C:\Dev\driving-game\unreal\Saved\Release\Windows\ForARide.exe"
```

- Other maps: Canyon, Highway, Racepark. From Git Bash `/Game/...` gets garbled and the game crashes at once: use PowerShell.
- Scripts and bakes inside Unreal (Git Bash; compiles, opens the editor, runs, closes): `bash C:/Dev/driving-game/unreal/Saved/PCTools/chain.sh "<script> <words>" ...`. Bakes: `bake_all.py` (forest), `bake_canyon.py`, `bake_highway.py`, `bake_park.py`, with full paths. Not `unreal_all.py`: it sets the forest anew.
- Pack without upload, about 25 minutes, in `C:\Dev\driving-game`: `node tools/unreal/release.mjs "What is new" --dry`. Play it, then, with the player's yes, `node tools/unreal/release.mjs "What is new" --packed`; it remembers where to upload. This line sends about 0.9 MB a second. `go` and `gh` must be in PATH (`C:\Program Files\Go\bin`, `C:\Program Files\GitHub CLI`).
