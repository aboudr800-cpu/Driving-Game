// Makes a version of the game for friends out of this PC's project and puts it where their launchers look for it. Run at home, from the project's folder:
//   node tools/unreal/release.mjs "What is new, in a sentence"      build, pack, upload
//   ... --dry        everything but the upload     --packed      the game is packed already     --if-new    only when there is something new on GitHub: for a task that runs by itself
//   ... --quick      prepares only what has changed since the last build, nothing at all when only code did; a full build whenever there is doubt (quick.mjs)
//   ... --to <where>    where launchers look: github:owner/name (the usual one is the repository of this folder), or a folder that friends share
// It fetches the newest code first, but never throws away what was changed here. New or changed models and materials have to be brought into Unreal by hand first (tools/unreal/HOME.md); it says when that seems to have been forgotten.
import { execFileSync, spawn, spawnSync } from 'node:child_process';
import fs from 'node:fs';
import path from 'node:path';
import { createHash } from 'node:crypto';
import { FLAGS, cooked, look, plan } from './quick.mjs';

const args = process.argv.slice(2), has = f => args.includes(f), after = f => has(f) ? args[args.indexOf(f) + 1] : undefined, words = args.filter((a, i) => !a.startsWith('--') && args[i - 1] !== '--to').join(' ');
const root = path.resolve(import.meta.dirname, '../..'), out = path.join(root, 'unreal/Saved/Release'), kept = path.join(out, 'last.json'), win = process.platform === 'win32'; fs.mkdirSync(out, { recursive: true }); process.chdir(root);
const say = t => console.log(t), stop = t => { console.error(t); process.exit(1); }, git = (...a) => execFileSync('git', a, { encoding: 'utf8' }).trim(), run = (f, a, o = {}) => { const r = spawnSync(f, a, { stdio: 'inherit', ...o }); if (r.error || r.status) stop(`${path.basename(f)} did not work${r.error ? ': ' + r.error.message : ` (${r.status})`}.`); };
const last = fs.existsSync(kept) ? JSON.parse(fs.readFileSync(kept, 'utf8')) : {}, branch = git('rev-parse', '--abbrev-ref', 'HEAD');

// ---- the newest code
if (!has('--packed')) { git('fetch', '-q', 'origin', branch); if (has('--if-new') && git('rev-parse', 'FETCH_HEAD') === last.commit) { say('Nothing new.'); process.exit(0); } const r = spawnSync('git', ['merge', '--ff-only', '-q', 'FETCH_HEAD'], { encoding: 'utf8' }); if (r.status) stop('There are changes on this PC that are not on GitHub, or the other way round. Sort that out first (git status).\n' + r.stderr); }
const commit = git('rev-parse', 'HEAD'), known = last.commit && spawnSync('git', ['cat-file', '-e', last.commit]).status === 0, changed = known ? git('diff', '--name-only', last.commit, commit).split('\n').filter(Boolean) : []; if (has('--if-new') && known && !changed.some(f => f.startsWith('unreal/'))) { fs.writeFileSync(kept, JSON.stringify({ ...last, commit })); say('What is new has nothing to do with this version of the game.'); process.exit(0); }
const art = changed.filter(f => /^tools\/unreal\/(unreal_|make_|goods|export_)/.test(f)); if (art.length) say(`Scripts for models or materials have changed since the last version: ${art.slice(0, 6).map(f => path.basename(f)).join(', ')}${art.length > 6 ? ' and others' : ''}. If they have not been run in Unreal yet, friends will get the old ones.`);

// ---- packing. Development rather than Shipping: the game's own checks and its log go on working.
const game = path.join(out, 'Windows'), engine = process.env.UE_ROOT ?? ['C:', 'D:', 'E:'].flatMap(d => [`${process.env.USERPROFILE ?? d}/Epic Games/UE_5.8`, `${d}/Program Files/Epic Games/UE_5.8`, `${d}/Epic Games/UE_5.8`, `${d}/UE_5.8`]).find(p => fs.existsSync(path.join(p, 'Engine/Build/BatchFiles/RunUAT.bat')));
if (!has('--packed')) {
  if (!win || !engine) stop('Unreal 5.8 was not found. If it is somewhere else, set UE_ROOT to its folder.');
  for (const f of ['Moods.json', 'News.txt']) fs.copyFileSync('unreal/Config/' + f, 'unreal/Data/' + f); // News.txt: what the pop-up tells players once after an update; put a new part on top of it before publishing
  const maps = 'unreal/Content/Maps/', ini = 'unreal/Config/DefaultEngine.ini', was = fs.readFileSync(ini, 'utf8'), set = was.replace(/^((?:Editor|Game)\w*Map=\/Game\/Maps\/)(\w+)\.\2/gm, (all, a, m) => fs.existsSync(maps + m + '.umap') || !fs.existsSync(maps + 'World.umap') ? all : a + 'World.World'); if (set !== was) { fs.writeFileSync(ini, set); say('The game now starts on the big map.'); } // when the old maps are no longer in the pack
  const covers = ['unreal/Saved/cover.jpg']; for (const c of covers) if (fs.existsSync(c)) fs.copyFileSync(c, 'unreal/Data/cover.jpg'); // the launcher's picture: a screenshot of the game, put there by hand
  const note = path.join(out, 'prepared.json'), now = look(root, engine), before = fs.existsSync(note) ? JSON.parse(fs.readFileSync(note, 'utf8')) : null, want = has('--quick') ? plan(before, now, cooked(root)) : { how: 'full', why: 'asked for without --quick' };
  const pack = how => { say(`${{ full: 'Full build', some: 'Quick build, preparing what is new', skip: 'Quick build, nothing to prepare' }[how]}: ${want.why}.`); const t = Date.now(), r = spawnSync('cmd.exe', ['/d', '/s', '/c', `""${path.join(engine, 'Engine/Build/BatchFiles/RunUAT.bat')}" BuildCookRun -project="${path.join(root, 'unreal/ForARide.uproject')}" -noP4 -utf8output -platform=Win64 -clientconfig=Development -build ${FLAGS[how]} -stage -pak -iostore -compressed -prereqs -archive -archivedirectory="${out}""`], { stdio: 'inherit', windowsVerbatimArguments: true }); say(`${Math.round((Date.now() - t) / 6e4)} minutes.`); return !r.error && !r.status; };
  // room on the disk: Unreal lays the finished game out once more (12 GB) before it is copied to Release, and the packs of the last upload lie there as well. Both are made anew each time
  const staged = path.join(root, 'unreal/Saved/StagedBuilds'), tidy = () => { for (const d of [staged, path.join(out, 'parts')]) fs.rmSync(d, { recursive: true, force: true, maxRetries: 3 }); }; tidy();
  const free = (() => { try { const s = fs.statfsSync(root); return s.bavail * s.bsize / 1e9; } catch { return 999; } })(), need = want.how === 'full' && !cooked(root) ? 40 : 28; say(`${free.toFixed(0)} GB free on this disk.`); if (free < need && !has('--anyway')) stop(`Packing needs about ${need} GB, and it would break off half-way. Make room, or say --anyway. Nothing was packed.`);
  if (want.how !== 'skip') fs.rmSync(note, { force: true }); // should this one break off half-way, the next one starts afresh
  if (!pack(want.how)) { if (want.how === 'full') stop('Unreal could not build the game. The reason is further up.'); fs.rmSync(note, { force: true }); want.why = 'the quick one did not work'; if (!pack('full')) stop('Unreal could not build the game. The reason is further up.'); }
  fs.writeFileSync(note, JSON.stringify(now));
  fs.rmSync(staged, { recursive: true, force: true, maxRetries: 3 }); // the game is in Release now
}
if (!fs.existsSync(path.join(game, 'ForARide.exe'))) stop(`There is no packed game in ${game}.`);
for (const f of fs.existsSync(path.join(game, 'ForARide/Data')) ? fs.readdirSync(path.join(game, 'ForARide/Data')) : []) if (f.endsWith('.ride') && fs.existsSync('unreal/Content/Maps') && !fs.readdirSync('unreal/Content/Maps').some(m => m.toLowerCase() === f.replace('.ride', '.umap'))) { fs.rmSync(path.join(game, 'ForARide/Data', f)); say(`${f} stays out: there is no such map in this version.`); } // out of the packed copy only
if (!fs.readdirSync(path.join(game, 'ForARide/Data')).some(f => f.endsWith('.ride'))) stop('No map got into the packed game.');
for (const f of ['ForARide/Data/Moods.json', 'ForARide/Import/Sounds/sounds.json']) if (!fs.existsSync(path.join(game, f))) stop(`${f} did not get into the packed game: it would not run. See DirectoriesToAlwaysStageAsNonUFS in unreal/Config/DefaultGame.ini.`);

// ---- the launcher, and the parts that are new
const tool = path.join(out, win ? 'launcher-tool.exe' : 'launcher-tool'), launcher = path.join(out, 'For a Ride.exe'), go = (to, flags, env) => run('go', ['build', '-trimpath', '-ldflags', flags, '-o', to, '.'], { cwd: path.join(root, 'tools/launcher'), env: { ...process.env, ...env } });
if (spawnSync('go', ['version']).error) stop('Go is missing. Once: winget install GoLang.Go, then open a new window.'); go(tool, '-s -w', {}); go(launcher, '-s -w -H windowsgui', { GOOS: 'windows', GOARCH: 'amd64' });
const to = after('--to') ?? last.to ?? 'github:' + git('remote', 'get-url', 'origin').replace(/\.git$/, '').split(/[/:]/).slice(-2).join('/'), hub = to.startsWith('github:') && to.slice(7), gh = (...a) => execFileSync('gh', a, { encoding: 'utf8', maxBuffer: 1 << 28 });
let shown = false; const parts = path.join(out, 'parts'), before = path.join(out, 'before.json'); fs.rmSync(parts, { recursive: true, force: true }); fs.rmSync(before, { force: true });
if (hub) { const all = JSON.parse(gh('api', `repos/${hub}/releases?per_page=30`)), v = all.find(r => /^game-\d+$/.test(r.tag_name) && !r.draft); if (v) run('gh', ['release', 'download', v.tag_name, '-R', hub, '-p', 'manifest.json', '-O', before]); } else if (fs.existsSync(path.join(to, 'manifest.json'))) fs.copyFileSync(path.join(to, 'manifest.json'), before);
const name = words || (known ? git('log', '--format=%s', '-1', commit) : 'The first version'), p = spawnSync(tool, ['publish', game, parts, ...(fs.existsSync(before) ? ['-before', before] : []), '-pack', String(128 << 20), '-start', 'ForARide.exe', '-name', name, '-commit', commit], { stdio: 'inherit' }); if (p.status === 3) { fs.writeFileSync(kept, JSON.stringify({ commit, to })); process.exit(0); } if (p.status) stop('The game could not be cut into parts.');
const { version } = JSON.parse(fs.readFileSync(path.join(parts, 'manifest.json'), 'utf8')), files = fs.readdirSync(parts).map(f => path.join(parts, f)); if (has('--dry')) { say(`Version ${version} lies in ${parts}. Nothing was uploaded.`); process.exit(0); }

// ---- up. As a draft until everything is there, so that no launcher ever finds half a version.
if (hub) {
  const tag = `game-${version}`, home = git('remote', 'get-url', 'origin').replace(/\.git$/, '').split(/[/:]/).slice(-2).join('/'), own = home.toLowerCase() === hub.toLowerCase(); // a project only for the game knows none of our commits
  const open = JSON.parse(gh('api', `repos/${hub}`)); shown = !open.private; if (shown && !has('--public') && last.to !== to) stop(`${hub} can be seen by everybody, and so could the game with everything in it. Use a private project (--to github:owner/name), or say --public if that is really wanted.`);
  const mine = () => JSON.parse(gh('api', `repos/${hub}/releases?per_page=30`)).find(r => r.tag_name === tag && r.draft); let up = mine();
  if (!up) { run('gh', ['release', 'create', tag, '-R', hub, '--draft', ...(own ? ['--target', commit] : []), '--title', `Version ${version}`, '--notes', name]); up = mine(); } else say('Going on with what was uploaded before.');
  const sum = f => { const h = createHash('sha256'), b = Buffer.alloc(1 << 24), d = fs.openSync(f, 'r'); for (let n; (n = fs.readSync(d, b)) > 0;) h.update(b.subarray(0, n)); fs.closeSync(d); return 'sha256:' + h.digest('hex'); };
  const all = [launcher, ...files], went = Date.now(), wait = ms => new Promise(r => setTimeout(r, ms)), send = f => new Promise(r => { const p = spawn('gh', ['release', 'upload', tag, f, '-R', hub, '--clobber'], { stdio: ['ignore', 'ignore', 'inherit'] }); p.on('error', () => r(false)); p.on('close', c => r(c === 0)); }); let next = 0, done = 0, bad = false, sent = 0;
  const line = async () => { // three at a time: one alone seldom fills a home's line, and of four at 0.9 MB a second one starves until GitHub hangs up. A part that breaks off starts from nothing, so the packs are small (128 MB)
    while (next < all.length && !bad) {
      const f = all[next++], size = fs.statSync(f).size, was = up?.assets.find(a => a.name === path.basename(f).replaceAll(' ', '.') && a.state === 'uploaded' && a.size === size); if (was?.digest && was.digest === sum(f)) { say(`${++done} of ${all.length}: there already`); continue; }
      let good = false; for (let t = 0; t < 5 && !good && !bad; t++) { if (t) { say('The line broke; once more in half a minute.'); await wait(+(process.env.RIDE_WAIT ?? 30000)); } good = await send(f); }
      if (!good) { bad = true; break; } sent += size; say(`${++done} of ${all.length}: ${path.basename(f)}, ${(size / 1e6).toFixed(0)} MB, ${(sent / 1e6 / Math.max(1, (Date.now() - went) / 1000)).toFixed(1)} MB a second`);
    }
  };
  await Promise.all([line(), line(), line()]); if (bad) stop('The upload stopped. Run the same command again with --packed: it goes on where it was.');
  run('gh', ['release', 'edit', tag, '-R', hub, '--draft=false', '--latest']);
}
else { fs.mkdirSync(to, { recursive: true }); for (const f of files.filter(f => !f.endsWith('manifest.json'))) fs.copyFileSync(f, path.join(to, path.basename(f))); fs.copyFileSync(path.join(parts, 'manifest.json'), path.join(to, 'manifest.new')); fs.renameSync(path.join(to, 'manifest.new'), path.join(to, 'manifest.json')); }
fs.writeFileSync(kept, JSON.stringify({ commit, to, version })); const box = path.join(out, 'For friends'); fs.mkdirSync(box, { recursive: true }); fs.copyFileSync(launcher, path.join(box, 'For a Ride.exe')); fs.writeFileSync(path.join(box, 'where.txt'), hub ? to : '');
say(`Version ${version} is out. Friends who have the launcher get it by themselves the next time they start it.\nFor somebody new: everything in ${box}${shown ? '; nothing else, because everybody can see that project' : hub ? ', and key.txt beside it with a key that may only read this repository' : '; write into where.txt how that friend reaches the shared folder'}.`);
