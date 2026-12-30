// Makes everything the Unreal project needs that is too big for the repository: maps, sounds, pictures of road and ground, skies, cars, trees and plants. About an hour the first time; what is there already is skipped.
//   node tools/unreal/prepare.mjs            all of it, on the home PC. Needs git, Node and Python 3.
//   node tools/unreal/prepare.mjs --again    even what is there already; or name parts: maps sounds music surfaces cars prize wheels phone store chassis casino plants
import { execSync, spawn } from 'node:child_process';
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
process.chdir(path.join(path.dirname(fileURLToPath(import.meta.url)), '../..')); const said = process.argv.slice(2), again = said.includes('--again'), named = said.filter(s => !s.startsWith('-')), CARS = 'claude/brave-carson-oni6j4', PORT = 5199;
process.env.PYTHONUTF8 = '1'; // Windows would read text in its own old alphabet
const run = (cmd, cwd) => { console.log('  > ' + cmd); execSync(cmd, { stdio: 'inherit', cwd }); }, works = cmd => { try { execSync(cmd, { stdio: 'ignore' }); return true; } catch { return false; } }, there = (...files) => files.every(f => fs.existsSync(f));
const python = ['python3', 'python', 'py -3'].find(p => works(`${p} -c "import sys; sys.exit(sys.version_info < (3, 10))"`)); if (!python) { console.error('Python 3.10 or newer is missing: get it from python.org and tick "Add to PATH".'); process.exit(1); } if (!works('git --version')) { console.error('git is missing: get it from git-scm.com.'); process.exit(1); }
const part = async (name, files, work) => { if (named.length ? !named.includes(name) : there(...files) && !again) { console.log(`${name}: ${named.length ? 'not asked for' : 'there already'}`); return; } const start = Date.now(); console.log(`${name}:`); await work(); const lost = files.filter(f => !fs.existsSync(f)); if (lost.length) throw Error(`${name}: ${lost.join(', ')} did not come out`); console.log(`${name}: done in ${((Date.now() - start) / 60000).toFixed(1)} minutes`); };
const all = ['m4', 'svj', 'trackhawk', 'mclaren', 'gt2rs', 'nismo', 'rx7', 'nascar', 'gtd'];
if (!there('node_modules/three')) run('npm install');
if (!works(`${python} -c "import numpy, scipy, numba, PIL"`)) run(`${python} -m pip install numpy scipy numba pillow`);
await part('maps', ['forest', 'canyon', 'highway'].map(m => `unreal/Data/${m}.ride`), () => { run('node tools/unreal/export_map.mjs unreal/Data'); fs.mkdirSync('work', { recursive: true }); run(`${python} tools/forest_land.py work`); run(`${python} tools/forest_roads.py work`); run(`${python} tools/forest_ride.py work unreal/Data`); run(`${python} tools/unreal/mountains.py unreal/Data/highway.ride`); });
await part('racepark', ['unreal/Data/racepark.ride', 'unreal/Import/ParkParts/parts.json'], () => { run(`${python} tools/unreal/race_park.py unreal/Data`); run(`${python} tools/unreal/park_parts.py unreal/Import/ParkParts`); }); // the drag strip and the circuit
await part('sounds', ['unreal/Import/Sounds/sounds.json'], () => { const old = ['cfbb123a9acdf6a76dc9dd8fdb2214ee2de96933', '0e67212b2bab46c9e781a56dcc72e26acd9deeb8', '10159678192f719ffdd2c8f4403814adbd3c296a', '329448f9b719c479cdc23cf804e29d8631a66b7f']; if (!old.every(c => works(`git cat-file -e ${c}`))) run(`git fetch origin ${CARS} claude/brave-carson-oni6j4`); run('node tools/unreal/export_sounds.mjs'); });
await part('ambience', ['unreal/Import/Sounds/ambience_city.wav'], () => run('node tools/unreal/make_ambience.mjs')); // the city far off, tires, diesels, horns and the car's own window, for what is round the car
await part('clouds', ['unreal/Import/Sky/T_CloudNoise.png'], () => run(`${python} tools/unreal/make_clouds.py unreal/Import/Sky`));
await part('effects', ['unreal/Import/Effects/T_TyreSmoke.png'], () => run(`${python} tools/unreal/make_smoke.py unreal/Import/Effects`));
await part('music', ['unreal/Import/Music'], async () => { const to = 'unreal/Import/Music'; fs.mkdirSync(to, { recursive: true }); for (const [, file, title, artist] of fs.readFileSync('src/music.js', 'utf8').split('const KEY')[0].matchAll(/\['([\w-]+)', '([^']+)', '([^']+)'\]/g)) fs.copyFileSync(`public/music/${file}.mp3`, `${to}/${artist} - ${title}.mp3`); }); // the browser game's songs, named as the car shows them
await part('surfaces', ['unreal/Import/Surfaces/surfaces.json'], () => run(`${python} tools/unreal/make_surfaces.py unreal/Import/Surfaces`));
await part('cars', [...all, 'm4_apex', 'mclaren_updraft', 'mclaren_afterburner', 'viper', 'charger', 'explorer'].map(c => `unreal/Import/CarParts/${c}/parts.json`), async () => {
  const at = path.resolve('unreal/Import/ride-cars'); if (there(at + '/.git')) { run(`git fetch --depth 1 origin ${CARS}`, at); run('git checkout -q --detach FETCH_HEAD', at); } else run(`git clone -q --depth 1 --single-branch --branch ${CARS} ${execSync('git remote get-url origin').toString().trim()} "${at}"`); // the branch with all nine, as it is now
  run('npm install', at); if (!there('node_modules/playwright')) run('npm install --no-save playwright'); run('npx playwright install chromium');
  const vite = spawn(process.execPath, ['node_modules/vite/bin/vite.js', '--port', String(PORT), '--strictPort', '--host', '127.0.0.1'], { cwd: at, stdio: 'ignore' }); try {
    const url = `http://127.0.0.1:${PORT}/`; for (let k = 0; ; k++) { try { await fetch(url); break; } catch { if (k > 60) throw Error('the browser game does not start'); await new Promise(r => setTimeout(r, 1000)); } }
    run(`node tools/unreal/export_car.cjs all unreal/Import/Cars ${url}`); } finally { vite.kill(); }
  run(`${python} tools/unreal/car_parts.py unreal/Import/Cars unreal/Import/CarParts`);
});
await part('prize', ['sp3', 'gt3r'].map(c => `unreal/Import/CarParts/${c}/parts.json`), () => { // the two cars of the casino's wheel, which are in the repository, packed. The packages that unpack them stay out of the project's own
  const at = path.resolve('unreal/Import/PrizeCars'); fs.mkdirSync(at, { recursive: true }); fs.copyFileSync('tools/cars/prize/unpack.mjs', `${at}/unpack.mjs`); if (!there(`${at}/package.json`)) fs.writeFileSync(`${at}/package.json`, '{ "private": true }'); if (!there(`${at}/node_modules/draco3dgltf`)) run('npm install @gltf-transform/core@4 @gltf-transform/extensions@4 draco3dgltf@1', at);
  for (const [id, file] of [['sp3', 'ferrari_daytona_sp3'], ['gt3r', 'porsche_992_gt3_r_rexy']]) run(`node unpack.mjs "${path.resolve('tools/cars/prize', file + '.glb')}" ${id}.glb`, at);
  run(`${python} tools/unreal/prize_cars.py unreal/Import/PrizeCars unreal/Import/Cars`); run(`${python} tools/unreal/car_parts.py unreal/Import/Cars unreal/Import/CarParts sp3 gt3r`);
});
await part('wheels', ['unreal/Data/Rims/caliper_rear.rim', 'unreal/Import/Tires/T_Tire_slick_tread_M.png'], () => { run('node tools/unreal/export_wheels.mjs unreal/Import/ride-cars unreal/Data/Rims'); run(`${python} tools/unreal/make_tires.py unreal/Import/ride-cars unreal/Import/Tires`); }); // after the cars, which fetch the browser game's newest version
await part('phone', ['unreal/Import/Phone/SM_Phone.rmesh'], () => run(`${python} tools/unreal/make_phone.py unreal/Import/Phone`));
await part('store', ['unreal/Import/Store/store.json', 'unreal/Import/PeopleParts/people.json', 'unreal/Data/goods.txt'], () => { run(`${python} tools/unreal/fetch_people.py unreal/Import/People`); run(`${python} tools/unreal/make_people.py unreal/Import/People unreal/Import/PeopleParts`); run(`${python} tools/unreal/make_store.py unreal/Import/People unreal/Import/Store`); run(`${python} tools/unreal/fill_shops.py unreal/Import/Store unreal/Data/goods.txt`); }); // beer, smokes, money and what stands on the shelves; the shops themselves come with the stops
await part('chassis', ['unreal/Import/Chassis/chassis.json'], () => { run(`${python} tools/unreal/fetch_people.py unreal/Import/People`); run(`${python} tools/unreal/make_chassis.py unreal/Import/People/goods/coilover.glb unreal/Import/Chassis`); });
await part('casino', ['unreal/Import/Casino/casino_parts.json'], () => { // Blender as a Python package comes for one version of Python only; tried with bpy 5.3.1 on Python 3.13
  if (!works(`${python} -c "import bpy"`) && !works(`${python} -m pip install bpy`)) throw Error('casino: Blender for Python (bpy) does not come for this Python. Install Python 3.13 beside it and see HOME.md, "The casino"');
  run(`${python} tools/unreal/casino_surfaces.py unreal/Import/Casino`); run(`${python} tools/unreal/casino_parts.py write unreal/Import/Casino`); });
await part('plants', ['unreal/Import/PlantParts/parts.json'], () => run(`${python} tools/unreal/plant_parts.py unreal/Import/Plants unreal/Import/PlantParts`));
console.log('Everything is there. Open unreal/ForARide.uproject, let it compile, and run in its Output Log (Cmd):\n  py "' + path.resolve('tools/unreal/unreal_all.py').replaceAll('\\', '/') + '"');
