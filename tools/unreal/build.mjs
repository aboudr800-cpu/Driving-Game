// One command for whoever makes the game on their own PC. Double-click "Build For a Ride.cmd", or:
//   node tools/unreal/build.mjs check                     what this PC still needs, and how to get it
//   ... join <owner/ride-files | folder>                  a new PC: takes over the finished maps, models and people, from the private project or from a drive
//   ... build [--all] [--plan] [--from step] [--only step,step] [--skip step,step]      newest code, compile, and every step that is new since the last time; the same command goes on where it stopped. --all: does not stop for a look on the way
//   ... pack "What is new"      packs without uploading; then play it        ... send "What is new"      uploads it for everybody        ... share "What is new"      gives maps and models to the other builders
// What is done stands in unreal/Import/built.json, which travels with the models (share.mjs): what one PC has made, the other does not make again. A step is made again when a file it is made from has changed on GitHub, or a step before it was.
import { execFileSync, spawnSync } from 'node:child_process';
import { createHash } from 'node:crypto';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import readline from 'node:readline/promises';

const root = path.resolve(process.env.RIDE_ROOT ?? path.resolve(import.meta.dirname, '../..')); process.chdir(root); process.env.PYTHONUTF8 = '1';
const args = process.argv.slice(2), has = f => args.includes(f), after = f => has(f) ? args[args.indexOf(f) + 1] ?? '' : undefined, words = args.slice(1).filter((a, i, l) => !a.startsWith('--') && !['--from', '--only', '--skip', '--to'].includes(l[i - 1])).join(' ');
const win = process.platform === 'win32', say = t => console.log(t), stop = t => { console.error('\n' + t); process.exit(1); }, out = (f, a) => { const r = spawnSync(f, a, { encoding: 'utf8' }); return r.error || r.status ? null : r.stdout.trim(); }, git = (...a) => execFileSync('git', a, { encoding: 'utf8', maxBuffer: 1 << 28 }).trim();
const node = (script, ...a) => { const r = spawnSync(process.execPath, [`tools/unreal/${script}`, ...a], { stdio: 'inherit' }); if (r.error || r.status) process.exit(r.status || 1); };
const engine = process.env.UE_ROOT ?? ['C:', 'D:', 'E:', 'F:'].flatMap(d => [`${process.env.USERPROFILE ?? d}/Epic Games/UE_5.8`, `${d}/Program Files/Epic Games/UE_5.8`, `${d}/Epic Games/UE_5.8`, `${d}/UE_5.8`]).find(p => fs.existsSync(path.join(p, 'Engine/Build/BatchFiles')));
const python = [process.env.RIDE_PYTHON, 'python3', 'python', 'py -3.13', 'py -3'].filter(Boolean).find(p => { const [f, ...a] = p.split(' '); return out(f, [...a, '-c', 'import sys; sys.exit(sys.version_info < (3, 10))']) !== null; }), py = (...a) => { const [f, ...b] = (python ?? 'python').split(' '); return [f, [...b, ...a]]; };
const project = path.join(root, 'unreal/ForARide.uproject'), own = path.join(root, 'unreal/Saved/Build'), book = path.join(root, 'unreal/Import/built.json'); fs.mkdirSync(own, { recursive: true });
const done = fs.existsSync(book) ? JSON.parse(fs.readFileSync(book, 'utf8')) : {}, open = () => win && /UnrealEditor/i.test(out('tasklist', []) ?? '');

const CARS = 'gt2rs m4 m4_apex mclaren mclaren_updraft mclaren_afterburner svj trackhawk nismo rx7 nascar gtd huracan huracan_twin sp3 gt3r charger explorer viper'.split(' '), u = s => `tools/unreal/${s}`;
// name; what it does; how: node, python or unreal (inside the editor, which opens and closes by itself); the script with its words; from: files of the repository it is made from; needs: steps whose new result it takes in; look: what to look at before going on
const STEPS = [
  { name: 'prepare-cars', says: 'Cars, sounds, tires and wheels (half an hour or more)', node: ['prepare.mjs', '--again', 'cars', 'prize', 'sounds', 'ambience', 'wheels', 'spins'], from: ['car_parts.py', 'export_car.cjs', 'export_wheels.mjs', 'export_sounds.mjs', 'make_ambience.mjs', 'make_tires.py', 'tires.py', 'wheel_spins.py', 'prize_cars.py', 'wipers.json', 'headlights.json', 'door_handles.json', 'sounds.py', 'sounds/list.txt', '../cars'] },
  { name: 'prepare-places', says: 'Casino and gas stations', node: ['prepare.mjs', '--again', 'casino', 'stops'], from: ['casino_parts.py', 'casino_surfaces.py', 'casino', 'shop_inside.py', 'more_parts.py', 'stop_parts.py', 'canyon_parts.py'] },
  { name: 'prepare-goods', says: 'What lies on the shops\' shelves', python: ['fill_shops.py', 'unreal/Import/Store', 'unreal/Data/goods.txt'], from: ['fill_shops.py', 'goods.py'] },
  { name: 'prepare-houses', says: 'The houses (fetches 1.8 GB the first time)', node: ['prepare.mjs', 'houses'], from: ['houses', 'ride_rooms.py'] },
  { name: 'prepare-world', says: 'The big map (ten minutes)', node: ['prepare.mjs', 'world'], from: ['../world', 'city_layout.py', 'road_layout.py', 'forest_stops.py', 'canyon_stops.py', 'home_lots.py', 'casino_lot.py', 'race_park.py', 'family_houses.py'] },
  { name: 'materials', says: 'Materials', unreal: ['unreal_materials.py'], from: ['unreal_materials.py'] },
  { name: 'effects', says: 'Smoke and flames', unreal: ['unreal_effects.py'], from: ['unreal_effects.py', 'make_smoke.py'], needs: ['materials'] },
  { name: 'weather', says: 'Rain and snow', unreal: ['unreal_weather.py'], from: ['unreal_weather.py'], needs: ['materials'] },
  { name: 'wheels', says: 'Wheels and tires', unreal: ['unreal_wheels.py'], from: ['unreal_wheels.py'], needs: ['prepare-cars', 'materials'] },
  { name: 'cars', says: 'All cars (the longest of the small ones)', unreal: ['unreal_cars.py', ...CARS], from: ['unreal_cars.py'], needs: ['prepare-cars', 'materials'] },
  { name: 'store', says: 'Bottles, cigarettes and goods', unreal: ['unreal_store.py'], from: ['unreal_store.py', 'make_store.py'], needs: ['materials'] },
  { name: 'menu', says: 'The menu\'s pictures', unreal: ['unreal_ui.py'], from: ['unreal_ui.py', 'pictures'] },
  { name: 'hair', says: 'The clerk\'s hair and its colors', unreal: ['unreal_humans.py', 'finish', 'Clerk'], from: ['humans.json'] },
  { name: 'plants', says: 'Plants of the forest', unreal: ['unreal_plants.py'], from: ['unreal_plants.py', 'plant_parts.py'] },
  { name: 'plants-canyon', says: 'Plants of the canyon', unreal: ['unreal_plants.py', 'canyon'], from: ['unreal_plants.py', 'plant_parts.py'] },
  { name: 'traffic', says: 'Cars on the road', unreal: ['unreal_traffic.py'], from: ['unreal_traffic.py', 'traffic_parts.py'], needs: ['materials'] },
  { name: 'houses', says: 'The houses', unreal: ['unreal_homes.py'], from: ['unreal_homes.py', 'ride_rooms.py'], needs: ['prepare-houses', 'materials'] },
  { name: 'world-start', says: 'The big map: the ground round the start', unreal: ['unreal_world.py', 'gt2rs', '1', '2'], from: ['unreal_scene.py', 'unreal_world.py'], needs: ['prepare-world', 'materials'], look: 'Open unreal/ForARide.uproject, the map World, press Play: does one stand on the road, does the ground look right, do cars, rain and wheels look right? Close Unreal, then run this again: it goes on.' },
  // in three, each in an Unreal of its own: one that made all of it held on to 113 GB and ran out of memory
  { name: 'world-land', says: 'The big map: all of its ground (an hour or more)', unreal: ['unreal_world.py', 'gt2rs', '3', '3'], from: ['unreal_world.py'], needs: ['world-start'] },
  { name: 'world-town', says: 'The big map: gas stations and city', unreal: ['unreal_world.py', 'gt2rs', '4', '5'], from: ['unreal_stops.py', 'unreal_city.py'], needs: ['world-land', 'prepare-places'] },
  { name: 'world-all', says: 'The big map: race park and casino', unreal: ['unreal_world.py', 'gt2rs', '6'], from: ['unreal_park.py', 'unreal_casino.py'], needs: ['world-town', 'prepare-places'], look: 'Play: drive through city, forest and canyon, go into a house, the casino and a gas station. Then: pack.' },
];

function check() {
  const miss = [], row = (good, what, how) => { say(`  ${good ? 'ok     ' : 'MISSING'}  ${what}${good ? '' : `\n             ${how}`}`); if (!good) miss.push(what); };
  const free = (() => { try { const s = fs.statfsSync(root); return s.bavail * s.bsize / 1e9; } catch { return 999; } })(), vs = win && out(`${process.env['ProgramFiles(x86)']}/Microsoft Visual Studio/Installer/vswhere.exe`, ['-latest', '-products', '*', '-requires', 'Microsoft.VisualStudio.Component.VC.Tools.x86.x64', '-property', 'installationPath']);
  row(win, 'Windows', 'Unreal\'s part only runs on Windows'); row(+process.versions.node.split('.')[0] >= 20, 'Node 20 or newer', 'winget install OpenJS.NodeJS.LTS'); row(engine, 'Unreal Engine 5.8', 'Epic Games Launcher, Unreal Engine, Library, +, 5.8 (not 5.9). Somewhere unusual: set UE_ROOT to its folder'); row(vs, 'Visual Studio with C++', 'Visual Studio 2022, tick "Game development with C++"');
  row(python, 'Python 3.10 or newer', 'winget install Python.Python.3.13'); if (python) row(out(...py('-c', 'import numpy, scipy, numba, PIL')) !== null, 'Python\'s number packages', `${python} -m pip install numpy scipy numba pillow`), row(out(...py('-c', 'import bpy')) !== null, 'Blender for Python (casino and houses)', `${python} -m pip install bpy      needs Python 3.13`);
  row(out('go', ['version']) !== null, 'Go (for the launcher)', 'winget install GoLang.Go, then a new window'); row(out('gh', ['auth', 'status']) !== null, 'GitHub, signed in', 'winget install GitHub.cli, a new window, then: gh auth login'); row(free > 60, `${Math.round(free)} GB free here`, 'about 150 GB for a new PC, 60 for an update');
  row(!/\s|onedrive/i.test(root), 'A plain folder', `${root} has a space in it or lies in OneDrive: put the project into C:\\Dev`); const made = fs.existsSync('unreal/Content/Maps') && fs.existsSync('unreal/Content/World'); row(made, 'The finished maps, models and people', 'only on a new PC: build.mjs join <owner/ride-files>, or join D:/folder'); say(miss.length ? `\n${miss.length} missing. Get these, open a new window, check again.` : '\nThis PC can build the game.'); return miss;
}

// Files that Unreal and npm write into by themselves, and that stand in the way of every pull. The PC's own copy is kept aside, never committed: Unreal writes a security token into DefaultEngine.ini.
const TOOLS = ['unreal/Config/DefaultEngine.ini', 'unreal/Config/DefaultInput.ini', 'unreal/Config/DefaultGame.ini', 'package-lock.json'];
function newest() {
  const real = git('diff', 'HEAD', '--numstat').split('\n').filter(Boolean).map(l => l.split('\t')[2]), dirty = git('status', '--porcelain', '--untracked-files=no').split('\n').filter(Boolean).map(l => l.slice(2).trim()).filter(f => real.includes(f)), others = dirty.filter(f => !TOOLS.includes(f)); /* real: not only other line ends, which the scripts leave on Windows */ if (others.length) stop(`Changed on this PC and not on GitHub yet:\n  ${others.join('\n  ')}\nCommit and push these first (or let Claude do it), then run this again. Nothing was touched.`);
  const branch = git('rev-parse', '--abbrev-ref', 'HEAD'), at = git('rev-parse', 'HEAD'); git('fetch', '-q', 'origin', branch); if (dirty.length) { const aside = path.join(own, 'mine', new Date().toISOString().slice(0, 19).replaceAll(':', '-')); for (const f of dirty) { fs.mkdirSync(path.dirname(path.join(aside, f)), { recursive: true }); fs.copyFileSync(f, path.join(aside, f)); } git('checkout', '--', ...dirty); say(`Settings that Unreal had changed by itself are back as they are on GitHub; this PC's own lie in ${aside}.`); }
  const r = spawnSync('git', ['merge', '--no-edit', '-q', 'FETCH_HEAD'], { encoding: 'utf8' }); if (r.status) { spawnSync('git', ['merge', '--abort']); stop(`Both this PC and GitHub have changed the same lines. Nothing was changed. Let Claude put them together.\n${r.stdout}${r.stderr}`); } const now = git('rev-parse', 'HEAD'); say(at === now ? 'The code is the newest.' : `New code: ${git('rev-list', '--count', `${at}..${now}`)} changes.`);
}
function compile() {
  say('\n== Compile'); const r = spawnSync('cmd.exe', ['/d', '/s', '/c', `""${path.join(engine, 'Engine/Build/BatchFiles/Build.bat')}" ForARideEditor Win64 Development -Project="${project}" -WaitMutex -NoHotReload"`], { stdio: 'inherit', windowsVerbatimArguments: true }); if (r.error || r.status) stop('The code does not compile. The first red line with "error" says where; give it to Claude, then run this again.');
}
function inside(name, [script, ...more]) { // build_step.py runs the script in the editor and writes down how it went
  const told = path.join(own, name + '.json'), log = path.join(own, name + '.log'); fs.rmSync(told, { force: true }); const env = { ...process.env, RIDE_STEP: JSON.stringify({ script: path.join(root, 'tools/unreal', script), words: more, told }) }, step = path.join(root, 'tools/unreal/build_step.py').replaceAll('\\', '/');
  const [f, a] = process.env.RIDE_EDITOR ? [process.env.RIDE_EDITOR, [step]] : [path.join(engine, 'Engine/Binaries/Win64/UnrealEditor.exe'), [project, `-ExecutePythonScript=${step}`, '-unattended', '-nosplash', `-abslog=${log}`]], r = spawnSync(f, a, { stdio: 'inherit', env }); const said = fs.existsSync(told) ? JSON.parse(fs.readFileSync(told, 'utf8')) : null;
  return said?.ok ? null : said?.error ?? `Unreal closed before it was done (${r.error?.message ?? r.status}).\nIts log: ${log}`;
}
function build() {
  const names = STEPS.map(s => s.name), pick = f => { const l = after(f)?.split(',').filter(Boolean); for (const n of l ?? []) if (!names.includes(n)) stop(`There is no step ${n}. There are: ${names.join(', ')}`); return l; }, only = pick('--only'), skip = pick('--skip') ?? [], from = pick('--from')?.[0], plan = has('--plan');
  if (!plan) { if (!engine) stop('Unreal 5.8 was not found: build.mjs check'); if (!process.env.RIDE_EDITOR && !win) stop('This runs on Windows, where Unreal is. --plan works everywhere.'); if (open()) stop('Close Unreal first.'); if (!fs.existsSync('unreal/Content/World')) stop('There are no finished models on this PC yet: build.mjs join first (HOME.md, "Build it with one command").'); newest(); if (!has('--no-compile')) compile(); }
  const marks = new Map(git('ls-files', '-s', 'tools').split('\n').map(l => { const [a, p] = l.split('\t'); return [p, a.split(' ')[1]]; })), mark = s => { const at = s.from.map(f => path.posix.normalize(u(f))), all = [...marks].filter(([p]) => at.some(f => p === f || p.startsWith(f + '/'))); for (const f of at) if (!all.some(([p]) => p === f || p.startsWith(f + '/'))) stop(`build.mjs: ${f} is not there (step ${s.name}).`); return createHash('sha256').update(all.join('\n') + JSON.stringify(s.node ?? s.python ?? s.unreal)).digest('hex').slice(0, 16); };
  const due = [], again = new Set(); for (const s of STEPS) { s.mark = mark(s); const why = only ? only.includes(s.name) && 'asked for' : from && names.indexOf(s.name) >= names.indexOf(from) ? 'asked for' : from ? false : !done[s.name] ? 'not done yet' : done[s.name].mark !== s.mark ? 'changed since' : (s.needs ?? []).some(n => again.has(n) || (done[n]?.at ?? 0) > done[s.name].at) ? 'what it is made from is new' : false; if (why && !skip.includes(s.name)) { due.push({ ...s, why }); again.add(s.name); } }
  say(due.length ? `\n${due.length} of ${STEPS.length} steps to do:` : '\nEverything is made.'); for (const s of due) say(`  ${s.name.padEnd(15)} ${s.says}   (${s.why})`); if (plan) return;
  for (const [k, s] of due.entries()) {
    say(`\n== ${k + 1} of ${due.length}: ${s.says}`); const t = Date.now(); let bad = null; if (s.unreal) bad = inside(s.name, s.unreal); else { const [f, a] = s.node ? [process.execPath, [u(s.node[0]), ...s.node.slice(1)]] : py(u(s.python[0]), ...s.python.slice(1)), r = spawnSync(f, a, { stdio: 'inherit' }); if (r.error || r.status) bad = 'The reason is further up.'; }
    if (bad) stop(`"${s.name}" did not work.\n${bad}\n\nGive this to Claude. Once it is mended, the same command goes on from here.`); if (fs.existsSync(book)) Object.assign(done, JSON.parse(fs.readFileSync(book, 'utf8'))); /* another build beside this one may have written */ done[s.name] = { mark: s.mark, at: Date.now(), commit: git('rev-parse', '--short', 'HEAD') }; fs.writeFileSync(`${book}.${process.pid}.tmp`, JSON.stringify(done, null, 1)); fs.renameSync(`${book}.${process.pid}.tmp`, book); say(`   ${((Date.now() - t) / 6e4).toFixed(1)} minutes.`); if (s.look && !has('--all') && !only) { say(`\nLOOK: ${s.look}`); return; }
  }
  say('\nAll done. Next: play, then pack.');
}
function join(where) {
  if (open()) stop('Close Unreal first.'); if (!where) stop('From where? join <owner/ride-files>, or join D:/folder'); if (/^[\w.-]+\/[\w.-]+$/.test(where) && !fs.existsSync(where)) return node('share.mjs', 'pull', '--to', where);
  const from = [where, path.join(where, 'unreal')].find(d => fs.existsSync(path.join(d, 'Content/Maps'))); if (!from) stop(`There is no Content/Maps in ${where}. Copy the folders Content, Data and Import out of "unreal" on the PC that has the game.`); const old = ['Content', 'Data', 'Import'].filter(d => fs.existsSync(path.join('unreal', d, d === 'Content' ? 'Maps' : '.')) && d === 'Content'); if (old.length) stop('This PC has maps of its own already. Nothing was copied over them.');
  for (const d of ['Content', 'Data', 'Import']) if (fs.existsSync(path.join(from, d))) { say(`${d} ...`); fs.cpSync(path.join(from, d), path.join('unreal', d), { recursive: true, filter: f => !/[\\/](node_modules|ride-cars|__pycache__)([\\/]|$)/.test(path.relative(from, f)) }); } say('Here. Next: build.');
}
const pack = t => { if (open()) stop('Close Unreal first.'); node('release.mjs', t, '--dry', ...(fs.existsSync('unreal/Saved/Release/prepared.json') && !has('--full') ? ['--quick'] : [])); say('\nPlay it: unreal/Saved/Release/Windows/ForARide.exe. If it is good: send.'); }, send = t => node('release.mjs', t, '--packed', ...(after('--to') ? ['--public', '--to', after('--to')] : []));
const DO = { check: () => { if (check().length) process.exitCode = 1; }, join: () => join(words), build, pack: () => pack(words || 'New version'), send: () => send(words || 'New version'), share: () => node('share.mjs', 'push', words || 'New maps and models', ...(after('--to') ? ['--to', after('--to')] : [])) };
if (args[0] && !DO[args[0]]) stop(`check, join, build, pack, send or share? Not "${args[0]}".`);
if (args[0]) await DO[args[0]](); else {
  const ask = readline.createInterface({ input: process.stdin, output: process.stdout }), n = (await ask.question('\nFor a Ride\n\n  1  Check what this PC needs\n  2  New PC: get the finished maps and models\n  3  Build what is new\n  4  Pack it, without uploading\n  5  Send it to everybody\n  6  Give my maps and models to the other builders\n\nNumber: ')).trim(); let t = ''; if (n === '2') t = (await ask.question('From where (owner/ride-files, or a folder): ')).trim().replace(/^"|"$/g, ''); if (n === '4' || n === '5' || n === '6') t = (await ask.question('What is new, in a sentence: ')).trim(); if (n === '5' && !/^y/i.test(await ask.question('Everybody who has the game gets this. Have you played it? (y/n): '))) { ask.close(); process.exit(0); } ask.close();
  const f = { 1: DO.check, 2: () => join(t), 3: build, 4: () => pack(t || 'New version'), 5: () => send(t || 'New version'), 6: () => node('share.mjs', 'push', t || 'New maps and models') }[n]; if (f) f(); else say('Nothing done.');
}
