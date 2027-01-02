"""The whole big map from nothing, in one go: unreal/Data/world.ride, .lands, .names, .shops, casino_world.* and what stands on it (unreal/Import/City, StopParts). Ten minutes or so, and 8 GB of memory.
    python tools/world/all.py [work folder, else work/world] [from which step on]
The maps there are now are made afresh in the work folder, without their towns; those in unreal/Data stay as they are. A step that fails can be tried again from its number."""
import os, shutil, subprocess, sys, time
W = sys.argv[1] if len(sys.argv) > 1 else 'work/world'; FROM = int(sys.argv[2]) if len(sys.argv) > 2 else 1; os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..')); U, CITY, STOPS, DATA = 'tools/unreal', 'unreal/Import/City', 'unreal/Import/StopParts', 'unreal/Data'; os.environ['PYTHONUTF8'] = '1'
for d in ('plain', 'forest', 'stops', 'old'): os.makedirs(f'{W}/{d}', exist_ok=True)
for d in (CITY, STOPS, DATA): os.makedirs(d, exist_ok=True)
def py(*a): return [sys.executable, *a]
OLD = [f'{W}/old/{n}.ride' for n in ('canyon', 'forest', 'racepark')]; LINES = f'{W}/lines.pkl'; step = lambda k: f'{W}/world{k}.ride'
STEPS = [
    ('the maps there are', ['node', f'{U}/export_map.mjs', f'{W}/plain']), ('the race park', py(f'{U}/race_park.py', f'{W}/plain')), ('the houses\' plans', py(f'{U}/houses/plan.py', DATA)),
    ('the forest: land', py('tools/forest_land.py', f'{W}/forest')), ('the forest: roads', py('tools/forest_roads.py', f'{W}/forest')), ('the forest: map', py('tools/forest_ride.py', f'{W}/forest', f'{W}/forest')),
    ('the canyon\'s stops', py(f'{U}/canyon_stops.py', f'{W}/plain/canyon.ride', f'{W}/old/canyon_stops.ride', f'{W}/stops/canyon_stops.json')), ('the forest\'s stops', py(f'{U}/forest_stops.py', f'{W}/forest/forest.ride', OLD[1], f'{W}/stops/forest_stops.json')),
    ('house lots in the canyon', py(f'{U}/home_lots.py', 'canyon', f'{W}/old/canyon_stops.ride', OLD[0])), ('house lots at the race park', py(f'{U}/home_lots.py', 'racepark', f'{W}/plain/racepark.ride', OLD[2])),
    ('heights', py('tools/world/old_maps.py', W, f'{W}/plain')), ('the land', py('tools/world/land.py', W)), ('the roads', py('tools/world/lines.py', W, *OLD)), ('one map of it all', py('tools/world/ride.py', W, *OLD, step(0))),
    ('stops and views', py('tools/world/stops.py', step(0), step(1), f'{STOPS}/world_stops.json', LINES, f'{W}/stops/canyon_stops.json', f'{W}/stops/forest_stops.json')), ('the casino', py(f'{U}/casino_lot.py', step(1), step(2), f'{DATA}/casino_world.json')), ('house lots', py(f'{U}/home_lots.py', 'world', step(2), step(3))),
    ('models of the city', py(f'{U}/city_parts.py', 'src/scenery/kit.bin', CITY)), ('models of the neighborhoods', py(f'{U}/family_houses.py', CITY)), ('parked cars', py(f'{U}/traffic_parts.py', 'src/scenery/traffic.bin', CITY)), ('where the canyon\'s towns are', ['node', f'{U}/export_city.mjs', CITY]),
    ('where the city is', py('tools/world/city.py', step(3), LINES, f'{CITY}/canyon_lots.json', f'{CITY}/world_lots.json')), ('streets and houses', py(f'{U}/city_layout.py', step(3), f'{DATA}/world.ride', CITY, 'world')),
    ('ground under walls and rails', py('tools/world/feet.py', f'{DATA}/world.ride', f'{STOPS}/world_stops.json')),
    ('countries, water, names', py('tools/world/regions.py', W, f'{DATA}/world.ride', f'{DATA}/world.lands', CITY)), ('signs and lamps', py('tools/world/roadside.py', f'{DATA}/world.ride', LINES, CITY))]
for k, (what, cmd) in enumerate(STEPS, 1):
    if k < FROM: continue
    t = time.time(); print(f'{k}/{len(STEPS)} {what} ...', end=' ', flush=True)
    with open(f'{W}/{k:02}.log', 'w', encoding='utf-8') as log: bad = subprocess.run(cmd, stdout=log, stderr=subprocess.STDOUT).returncode
    print(f'{time.time() - t:.0f} s', flush=True)
    if what == 'streets and houses' and not bad: shutil.copyfile(f'{W}/world1.shops', f'{DATA}/world.shops')  # the shops one can go into: stops.py has written them beside its map
    if bad: print(open(f'{W}/{k:02}.log', encoding='utf-8', errors='replace').read()[-1500:]); sys.exit(f'step {k} went wrong; after putting it right: python tools/world/all.py {W} {k}')
print('unreal/Data/world.ride is ready')
