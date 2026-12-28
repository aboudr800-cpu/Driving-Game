# For a Ride

A browser driving game. Drive a 33-mile highway loop through a Tokyo-style city, mountains and tunnels.

```bash
npm install
npm run dev     # play at the address it prints
npm test        # physics checks: acceleration, braking, cornering, drifting, barriers, the full loop
npm run build   # the website: dist-web, with the big files on their own
npm run build:one   # one self-contained file: dist/index.html (without the rims, tires and body kits, which would add some 27 MB)
```

## Where things are

- `src/cars.js`: handling figures for each car, and the optional parts
- `src/vehicle.js`: car physics (suspension, tyres, engine, gearbox, driving assists)
- `src/world.js`: the highway's shape, shared by the physics and the graphics
- `src/scene.js`, `src/highway.js`, `src/city.js`, `src/effects.js`, `src/post.js`, `src/trafficModel.js`: sky and light, the camera (exposure, glow, film look), the road and hills built around the car as it drives, the city, smoke and skid marks
- `src/scenery/kit.bin`: trees, rocks, road hardware and photo textures, packed by `tools/bake_trees.py` and `tools/build_kit.py`
- `src/scenery/road`: the 4K road surfaces; `tools/sharpen_kit.py` makes them and the sharper ground and building pictures
- `src/scenery/trees`: the 3D trees seen near the car, from `tools/bake_trees3d.py` then `tools/fray_trees.py`
- `src/ambience`: city air, tyres and lorries, from `tools/build_ambience.py`
- `src/realCar.js`, `src/models`: the detailed cars, converted by `tools/build_cars.py`
- `src/carModel.js`: simple stand-in body, used when a detailed model cannot be loaded
- `src/engines`, `src/pops`: engine loops, named by car and engine speed (`-off` is for slowing down), and exhaust pops; sources in `CREDITS.md`
- `src/wipers.js`, `src/cabin.js`: wipers, rain and snow on the glass, working mirrors (parts split off by `tools/split_moving.py`, run after `build_cars.py`)
- `src/shapes.js`, `src/outlines.js`: where every vehicle's lamps and exhaust pipes are, and its outline for collisions (made by `tools/outlines.py`)
- `src/pane.js`: the driver's window (glass split off by `tools/adjust_cars.py`, run after `split_moving.py`)
- `src/overrun.js`, `src/flames.js`: when the exhaust pops, how long and how hard (sliders in the Garage), and the flames that go with it
- `src/wheel.js`: steering wheels: reading them, checking which way they push, and `Feel`, which turns the front tyres' twist (worked out in `vehicle.js`) into newton metres
- `src/rim.js`, `src/rimWorker.js`: the last step before the motor (damping, friction, the ends of the steering, safety), on a thread of its own so that drawing never holds it up
- `src/force.js`: the ways to a wheel: straight over USB, or through the wheel helper
- `src/wheelSetup.js`, `src/wheelPage.js`: the steering wheel's page in the menu: the guided setup, all settings and all buttons (first the logic and the few moments the wheel moves by itself, then the page); the photos of the cars' steering wheels in `src/steering` come from `node tools/wheel-photos/take.mjs`
- `tools/wheel-helper`: that helper, a small Windows program (`npm run helper` builds it; needs `mingw-w64`)
- `src/outfit.js`: what a car wears beyond parts and paint: rims, tires, stance, cabin colors, body kit. It is kept per car, sent to friends and worked into the handling; `src/outfit3d.js` puts it on the car, and is only fetched when a car wears something
- `src/garagePage.js`, `src/garagePage.css`: the Garage: upgrades, rims, tires, stance, paint and interior, with the card that says what they do. `src/showcase.js` is its camera, and the lamps round the car; `src/shelf.js` brings the pictures of rims, finishes and tires, and is only fetched when the Garage is opened
- `src/rimKit.js`, `src/tireKit.js`, `src/wheelFit.js`, `src/setups.js`: rims and tires in any size, what fits under each car, and the ready setups; `workshop.html` (`npm run dev`) shows them in a studio of their own, for work on them
- `tools/widebody`: where the body kits are built; `npm run kits` copies the finished ones to `src/kits`
- `src/input.js`, `src/camera.js`, `src/audio.js`, `src/main.js`: controls, views, sound, game loop
- `src/police`: the police: how they drive, think and work together, and the levels. It has a README of its own; `tools/police.sh` runs many chases without a picture to compare the levels

## Playing with friends

Up to 5 players join a private room by code or by an invite link (`?room=CODE`). There is no game server: computers find each other through public Nostr relays ([Trystero](https://github.com/dmotz/trystero), MIT) and then talk directly over WebRTC.

- `src/net.js`: the room, who is the host, and the difference between everyone's clocks
- `src/wire.js`: car and traffic updates packed small, room codes
- `src/players.js`: where a friend's car is right now, and players bumping into each other
- `src/voice.js`: voice to cars nearby, headset radio, music from friends' cars (a friend's YouTube video plays here too, in step and out of sight)
- `src/autopilot.js`: keeps the car in its lane while its driver is in the menu, because a shared game does not pause
- `src/party.js`: ties it together, with the menu and names above cars

The host's computer runs the traffic, weather and clock; the others follow it and report what they hit. If the host leaves, whoever joined next takes over. Microphone, rooms and YouTube need the game on its own https address (or `localhost`). Without a TURN server a few strict networks cannot connect directly.

## Hosting

Any static host works. Build command `npm run build`, output folder `dist-web`, Node 22 (`.node-version`). `wrangler.jsonc` tells Cloudflare Workers the same. The largest file is about 11 MB. The website starts with the chosen car's model and sounds only and fetches the others while the game runs (`src/stock.js`); `src/rehearse.js` makes tunnels, rain, mirrors and the like ready before the first picture, so that nothing stalls the first time it comes into view.

Traffic lives in `src/traffic.js` (how others drive and react to being hit) and `src/trafficModel.js` (how they look).

The clock, sun path and weather are plain numbers in `src/weather.js`. `src/scene.js` turns them into sky, sun, moon and fog, and `src/lights.js` holds what every surface shares: street lamps, headlights, lightning, wet and snow, plus lamp glows and falling rain.

Music: `src/music.js` plays the songs in `public/music`, the driver's own files (kept in the browser) and YouTube; `src/dash.js` draws the touchscreen. YouTube needs a host that allows its frames, for example `npm run dev`. Keep the `music` folder next to `index.html` when hosting the build.
