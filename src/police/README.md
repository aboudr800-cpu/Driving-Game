# The police

Police cars that chase the player at three levels. Everything that thinks or drives is pure numbers, without three.js scenes or the page, so it runs in the tests and can be written again in C++.

| File | What it does |
|---|---|
| `levels.js` | Every difference between Easy, Medium and Hard, as one table of numbers with an explanation of each |
| `cars.js` | The three police cars and their figures: Ford Explorer (Easy), Charger Hellcat (Medium), Viper (Hard, with a Charger to help). Which level drives what is `fleet` in `levels.js` |
| `roads.js` | The roads as strips, the best line through every bend, the way from here to there, the route ahead |
| `driver.js` | One driver: looks ahead at many paths through traffic, picks one, works wheel and pedals; turning round and getting unstuck |
| `sight.js` | What a driver can see |
| `touch.js` | Two driven cars hitting each other |
| `chase.js` | The chase: what the police know, who does what, searching, calling for more, how it ends |
| `menu.js`, `patrol.js`, `police.css` | The game's side: menu, cars on the screen, state at the top, the arrest. `patrol.js` is only fetched when a level is chosen |
| `policeCar.js` | **The police cars' models, paint and light bar lenses: change them here** |
| `lightbar.js` | The lights: the modules of the Charger's and the Viper's own bars, or a bar of 26 LED modules for a car without one, flash patterns, grille and rear lamps, and their light on road, cars and tunnel walls |
| `siren.js` | **The siren: change it here** |

## Fair play

- A police car is a `Vehicle` with the same physics as the player's, moved by the same four inputs. Nothing else ever moves it once it is on the road (a test watches this).
- Each keeps its own weight, drive, gears and manners. At every level its power for its weight, the hold of its tyres and its top speed follow the player's car (`dispatch` in `chase.js`): top speed is the player's plus 3, 7 or 12 per cent (`top`), whatever the player has fitted. One that has fallen behind gets up to 70, 80 or 90 per cent more power until it is back (`lift`, `lag`): without it nobody ever got near a fast player on the highway.
- One gets in front and brakes the player (`slow`), one goes to each side, the others stay behind and keep a gap. Nobody drives into the player's back: that only pushed them along. Medium and Hard lean on the rear quarter to turn the player round (`nudge`, `ram`). When the last car is wrecked another one comes, as long as calls are left.
- What one sees all know, by radio, but late by the level's reaction time. Out of sight they really do not know where the player is.
- A car that joins appears out of sight at the speed of the road, and how many may join is limited. One that crashes hard is out for good.
- They do know about traffic round the next bend within the distance they plan for.

## The police car and the siren

- All three have models of their own (the Charger is heard with the Trackhawk's engine, the Viper and the Explorer with their own). For another: GLB or FBX in metres with the four wheels as separate parts, and the red and blue lenses of the light bar as separate materials or parts with names of their own. Then the steps at the top of `policeCar.js`; whoever made it is credited in `CREDITS.md`.
- Siren: `wail.mp3` and `yelp.mp3` (or wav, ogg, m4a) in this folder; nothing else has to change. Mono, siren only, 5 to 20 seconds that loop without a seam.

## In a room with friends

They are off there. It would take: the host runs the `Chase`, as it does the traffic; the police cars are sent to the others with `packCar` as if they were friends, plus a bit for the siren; everyone reports bumps with police cars to the host as they do for traffic; and `Chase` learns to choose between several players, where it now has one.

## Checking and tuning

```bash
node --test test/police.test.js test/policeChase.test.js
tools/police.sh "highway canyon" "easy medium hard" "calm quick reckless tricky" 4 120   # maps, levels, runaways, chases of each, seconds
node tools/police_trace.mjs canyon hard 9900 20 > trace.jsonl                            # one police car alone on a road, step by step
```

## Writing it again in C++

Order: `levels`, `roads` (`best`, `spot`, `trip`, `lay`), `driver`, `sight`, `touch`, `chase`. Units are metres, seconds and radians; right is positive; `way` is 1 along a road's points and -1 against them. The trace above holds the four inputs and the place of the car 60 times a second, from a random generator with a fixed seed (`random` in `test/police/run.js`), so both versions can be laid side by side.
