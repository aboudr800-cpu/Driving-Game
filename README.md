# For a Ride

A browser driving game. Drive a 33-mile highway loop through a Tokyo-style city, mountains and tunnels.

```bash
npm install
npm run dev     # play at the address it prints
npm test        # physics checks: acceleration, braking, cornering, drifting, barriers, the full loop
npm run build   # one self-contained file: dist/index.html
```

## Where things are

- `src/cars.js`: handling figures for each car, and the optional parts
- `src/vehicle.js`: car physics (suspension, tyres, engine, gearbox, driving assists)
- `src/world.js`: the highway's shape, shared by the physics and the graphics
- `src/scene.js`, `src/highway.js`, `src/city.js`, `src/effects.js`, `src/post.js`, `src/trafficModel.js`: sky and light, the camera (exposure, glow, film look), the road and hills built around the car as it drives, the city, smoke and skid marks
- `src/scenery/kit.bin`: trees, rocks, road hardware and photo textures, packed by `tools/bake_trees.py` and `tools/build_kit.py`
- `src/realCar.js`, `src/models`: the detailed cars, converted by `tools/build_cars.py`
- `src/carModel.js`: simple stand-in body, used when a detailed model cannot be loaded
- `src/engines`, `src/pops`: engine loops, named by car and engine speed (`-off` is for slowing down), and exhaust pops; sources in `CREDITS.md`
- `src/wipers.js`, `src/cabin.js`: wipers, rain and snow on the glass, working mirrors (parts split off by `tools/split_moving.py`, run after `build_cars.py`)
- `src/input.js`, `src/camera.js`, `src/audio.js`, `src/main.js`: controls, views, sound, game loop

## Planned

1. Car physics and optional parts (done)
2. A 30-minute highway loop: Tokyo-style city, big mountains, tunnels with echo (first version done), adjustable traffic (next)
3. YouTube on the dash screens once hosted
4. Private rooms for 4 to 5 players, proximity voice, headset channels, hearing nearby players' music
5. Weather and time of day controlled by the host, paint, wheels and engine upgrades

Traffic lives in `src/traffic.js` (how others drive and react to being hit) and `src/trafficModel.js` (how they look).

The clock, sun path and weather are plain numbers in `src/weather.js`. `src/scene.js` turns them into sky, sun, moon and fog, and `src/lights.js` holds what every surface shares: street lamps, headlights, lightning, wet and snow, plus lamp glows and falling rain.

Music: `src/music.js` plays the songs in `public/music`, the driver's own files (kept in the browser) and YouTube; `src/dash.js` draws the touchscreen. YouTube needs a host that allows its frames, for example `npm run dev`. Keep the `music` folder next to `index.html` when hosting the build.
