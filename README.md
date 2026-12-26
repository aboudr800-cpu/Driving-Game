# For a Ride

A browser driving game. This first version is a test track for the car physics.

```bash
npm install
npm run dev     # play at the address it prints
npm test        # physics checks: acceleration, braking, cornering, drifting, guardrails, a full lap
npm run build   # one self-contained file: dist/index.html
```

## Where things are

- `src/cars.js`: handling figures for each car, and the optional parts
- `src/vehicle.js`: car physics (suspension, tyres, engine, gearbox, driving assists)
- `src/world.js`: track shape, shared by the physics and the graphics
- `src/scene.js`: graphics
- `src/realCar.js`, `src/models`: the detailed M4 and SVJ, converted by `tools/build_cars.py`
- `src/carModel.js`: simple stand-in body, still used by the Trackhawk
- `src/engines`, `src/pops`: engine loops, named by car and engine speed (`-off` is for slowing down), and exhaust pops; sources in `CREDITS.md`
- `src/input.js`, `src/camera.js`, `src/audio.js`, `src/main.js`: controls, views, sound, game loop

## Planned

1. Car physics and optional parts (this version)
2. A 30-minute highway loop: Tokyo-style city, big mountains, tunnels with echo, adjustable traffic
3. Trackhawk model, and YouTube on the dash screens
4. Private rooms for 4 to 5 players, proximity voice, headset channels, hearing nearby players' music
5. Weather and time of day controlled by the host, paint, wheels and engine upgrades
