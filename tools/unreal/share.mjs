// Everything of the project that git cannot hold (finished maps, models, people: unreal/Content, Data, Import) for whoever builds the game too. It lies in the releases of a PRIVATE GitHub project, and only what is new travels.
//   node tools/unreal/share.mjs push "What is new" [--to owner/name]      ... pull [--theirs | --mine]      ... status
// One may only push on top of the newest state: pull first. Where both have changed the same file nobody wins by accident: pull stops and names it. --theirs takes the other's and keeps one's own in unreal/Saved/Share/kept; --mine keeps one's own.
// Nothing is ever deleted: what the other has removed goes to unreal/Saved/Share/kept as well. A line that breaks costs at most one piece; the same command goes on.
import { execFileSync, spawnSync } from 'node:child_process';
import { createHash } from 'node:crypto';
import fs from 'node:fs';
import path from 'node:path';

const args = process.argv.slice(2), has = f => args.includes(f), after = f => has(f) ? args[args.indexOf(f) + 1] : undefined, [does, ...said] = args.filter((a, i) => !a.startsWith('--') && args[i - 1] !== '--to');
const root = path.resolve(process.env.RIDE_ROOT ?? path.resolve(import.meta.dirname, '../..')), base = path.join(root, 'unreal'), own = path.join(base, 'Saved/Share'), at = f => path.join(own, f); fs.mkdirSync(own, { recursive: true });
const DIRS = ['Content', 'Data', 'Import'], SKIP = /(^|\/)(node_modules|\.git|__pycache__|ride-cars)(\/|$)|\.(tmp|part)$/, PACK = +(process.env.RIDE_PACK ?? 1900 * 2 ** 20), BITE = +(process.env.RIDE_BITE ?? 256 * 2 ** 20), WAIT = +(process.env.RIDE_WAIT ?? 30000);
const stop = t => { console.error(t); process.exit(1); }, load = (f, d) => fs.existsSync(at(f)) ? JSON.parse(fs.readFileSync(at(f), 'utf8')) : d, save = (f, v) => { fs.writeFileSync(at(f + '.tmp'), JSON.stringify(v)); fs.renameSync(at(f + '.tmp'), at(f)); };
const gb = n => n > 1e9 ? `${(n / 1e9).toFixed(1)} GB` : `${(n / 1e6).toFixed(1)} MB`, pause = ms => new Promise(r => setTimeout(r, ms)), gh = (...a) => execFileSync('gh', a, { encoding: 'utf8', maxBuffer: 1 << 28 }), list = (l, n = 12) => l.slice(0, n).map(f => '  ' + f).join('\n') + (l.length > n ? `\n  and ${l.length - n} more` : '');
const state = load('state.json', { version: 0, files: {} }), to = after('--to') ?? state.to; if (!['push', 'pull', 'status'].includes(does)) stop('push, pull or status?'); if (!to || !/^[\w.-]+\/[\w.-]+$/.test(to)) stop('Which project? --to owner/name, once.');
if (process.platform === 'win32' && /UnrealEditor/i.test(execFileSync('tasklist', { encoding: 'utf8' }))) stop('Close Unreal first: it keeps files open and changes them.');
const project = JSON.parse(gh('api', `repos/${to}`)); if (!project.private) stop(`${to} can be seen by everybody. These are the models themselves, and Epic and the scans' makers allow them in a finished game but not handed out one by one: make it private.`); if (state.to !== to) { if (state.to) { state.version = 0; state.files = {}; } state.to = to; save('state.json', state); }

// ---- what lies here. Fingerprints are kept, so that only files with another size or time are read again
function here() {
  const was = load('seen.json', {}), now = {}, b = Buffer.alloc(1 << 22); let read = 0;
  for (const d of DIRS) if (fs.existsSync(path.join(base, d))) for (const e of fs.readdirSync(path.join(base, d), { recursive: true, withFileTypes: true })) {
    if (!e.isFile()) continue; const full = path.join(e.parentPath, e.name), p = path.relative(base, full).replaceAll('\\', '/'); if (SKIP.test(p)) continue; const s = fs.statSync(full), k = was[p]; if (k && k.s === s.size && k.m === s.mtimeMs) { now[p] = k; continue; }
    const h = createHash('sha256'), f = fs.openSync(full, 'r'); for (let n; (n = fs.readSync(f, b)) > 0;) h.update(b.subarray(0, n)); fs.closeSync(f); now[p] = { h: h.digest('hex'), s: s.size, m: s.mtimeMs }; read += s.size;
  }
  save('seen.json', now); if (read > 1e9) console.log(`${gb(read)} looked through.`); return now;
}
const releases = () => JSON.parse(gh('api', `repos/${to}/releases?per_page=100`)), token = process.env.RIDE_TOKEN ?? gh('auth', 'token').trim();
async function get(url, from, size) { const r = await fetch(url, { headers: { Authorization: `Bearer ${token}`, Accept: 'application/octet-stream', ...(size ? { Range: `bytes=${from}-${from + size - 1}` } : {}) } }); if (r.status !== (size ? 206 : 200)) throw Error(`GitHub answered ${r.status}`); return r; }
async function newest(all) { const r = all.filter(r => !r.draft && /^files-\d+$/.test(r.tag_name)).sort((a, b) => b.tag_name.slice(6) - a.tag_name.slice(6))[0]; return r ? (await get(r.assets.find(a => a.name === 'files.json').url)).json() : { version: 0, files: {} }; }

const all = releases(), there = await newest(all), mine = here(), was = p => state.files[p], diff = { add: [], gone: [] };
for (const p in mine) if (there.files[p]?.h !== mine[p].h) diff.add.push(p); for (const p in there.files) if (!mine[p]) diff.gone.push(p);

if (does === 'status') {
  const changed = Object.keys(mine).filter(p => was(p) !== mine[p].h), lost = Object.keys(state.files).filter(p => !mine[p]);
  console.log(there.version === state.version ? `This PC has the newest state (${there.version}).` : `This PC has state ${state.version}, the newest is ${there.version} ("${there.name}", ${there.by}): pull.`);
  console.log(`Changed here since: ${changed.length}, removed here: ${lost.length}. All together ${Object.keys(mine).length} files, ${gb(Object.values(mine).reduce((t, f) => t + f.s, 0))}.`);
}

if (does === 'push') {
  if (there.version !== state.version) stop(`Somebody has put up state ${there.version} ("${there.name}", ${there.by}) and this PC has ${state.version}. Pull first.`); if (!diff.add.length && !diff.gone.length) { console.log('Nothing new.'); process.exit(0); }
  if (diff.gone.length > 200 && !has('--gone')) stop(`${diff.gone.length} files that were shared are not here any more:\n${list(diff.gone)}\nIf that is meant: --gone.`);
  const version = there.version + 1, tag = `files-${version}`, open = () => releases().find(r => r.tag_name === tag && r.draft); let draft = open(), up = load('up.json', null); if (!draft || up?.version !== version || up.to !== to) up = { version, to, at: {}, n: 0 };
  if (!draft) gh('release', 'create', tag, '-R', to, '--draft', '--title', `Files ${version}`, '--notes', said.join(' ') || 'Files'); const lies = {}; for (const f of Object.values(there.files)) lies[f.h] = f.at;
  const full = new Set((draft?.assets ?? []).filter(a => a.state === 'uploaded').map(a => a.name)); for (const [h, l] of Object.entries(up.at)) if (l.every(s => full.has(s[0]))) lies[h] ??= l; else delete up.at[h]; // what an upload that broke off had brought there
  const fresh = [], seen = new Set(); for (const p of diff.add.sort()) { const f = mine[p]; if (lies[f.h] || seen.has(f.h)) continue; seen.add(f.h); fresh.push([p, f]); } let left = fresh.reduce((t, [, f]) => t + f.s, 0); console.log(`${fresh.length} files to send, ${gb(left)}.`);
  const tmp = () => at(`${tag}-${up.n}.pack`), b = Buffer.alloc(1 << 22); let out = null, size = 0, whole = {}, half = null; const free = fs.statfsSync(own); if (free.bavail * free.bsize < Math.min(left, PACK) * 1.5) stop('There is too little room on this drive for one piece (3 GB).');
  const send = async () => {
    if (!out) return; fs.closeSync(out); out = null; const f = tmp(); let good = false; for (let t = 0; t < 6 && !good; t++) { if (t) { console.log('The line broke; once more in a moment.'); await pause(WAIT); } good = spawnSync('gh', ['release', 'upload', tag, f, '-R', to, '--clobber'], { stdio: 'inherit' }).status === 0; }
    if (!good) { fs.rmSync(f); stop('The upload stopped. The same command goes on where it was.'); } fs.rmSync(f); left -= size; Object.assign(up.at, whole); Object.assign(lies, whole); up.n++; save('up.json', up); whole = {}; size = 0; console.log(`${gb(left)} to go.`);
  };
  for (const [p, f] of fresh) {
    const h = createHash('sha256'), from = fs.openSync(path.join(base, p), 'r'), parts = []; let n, done = 0; do { // a file larger than one piece goes on in the next
      if (size >= PACK) await send(); if (!out) out = fs.openSync(tmp(), 'w'); n = fs.readSync(from, b, 0, Math.min(b.length, PACK - size), null); if (n || !parts.length) { const name = `${tag}-${up.n}.pack`, last = parts.at(-1); if (last?.[0] === name) last[2] += n; else parts.push([name, size, n]); }
      if (n) { h.update(b.subarray(0, n)); fs.writeSync(out, b, 0, n); size += n; done += n; } } while (n > 0);
    fs.closeSync(from); if (h.digest('hex') !== f.h || done !== f.s) stop(`${p} changed while it was read. Is Unreal open? Run it again.`); whole[f.h] = parts;
  }
  await send(); const files = {}; for (const p of Object.keys(mine).sort()) files[p] = { h: mine[p].h, s: mine[p].s, at: lies[mine[p].h] }; const lost = Object.keys(files).filter(p => !files[p].at); if (lost.length) stop(`Not all of it arrived:\n${list(lost)}`);
  if ((await newest(releases())).version !== there.version) stop('Somebody else was quicker. Pull, then push again.');
  fs.writeFileSync(at('files.json'), JSON.stringify({ version, name: said.join(' ') || 'Files', by: gh('api', 'user', '--jq', '.login').trim(), files })); let good = false; for (let t = 0; t < 6 && !good; t++) { if (t) await pause(WAIT); good = spawnSync('gh', ['release', 'upload', tag, at('files.json'), '-R', to, '--clobber'], { stdio: 'inherit' }).status === 0; } if (!good) stop('The upload stopped. The same command goes on where it was.');
  gh('release', 'edit', tag, '-R', to, '--draft=false', '--latest'); save('state.json', { to, version, files: Object.fromEntries(Object.entries(files).map(([p, f]) => [p, f.h])) }); fs.rmSync(at('files.json')); if (fs.existsSync(at('up.json'))) fs.rmSync(at('up.json')); console.log(`State ${version} is up: ${diff.add.length} new or changed files, ${diff.gone.length} removed.`);
}

if (does === 'pull') {
  if (!there.version) stop('There is nothing yet: push from the PC that has the maps.'); const take = [], drop = [], both = [];
  for (const p in there.files) { const l = mine[p]?.h, r = there.files[p].h, w = was(p); if (l === r || r === w) continue; if (l === w) take.push(p); else both.push(p); } // r === w: the other has not touched it, so what was done here stays
  for (const p in state.files) if (!there.files[p] && mine[p]) (mine[p].h === was(p) ? drop : both).push(p);
  if (both.length && !has('--theirs') && !has('--mine')) stop(`Changed on both PCs, ${both.length}:\n${list(both, 40)}\nNothing was touched. --theirs takes the other's (yours are kept in unreal/Saved/Share/kept), --mine keeps yours.`);
  if (has('--theirs')) for (const p of both) (there.files[p] ? take : drop).push(p); const need = new Map(); for (const p of take) { const f = there.files[p]; if (!/^[0-9a-f]{64}$/.test(f.h) || !DIRS.includes(p.split('/')[0]) || p.split('/').includes('..') || /[\\:]/.test(p)) stop(`A strange name in the list: ${p}`); if (!fs.existsSync(at('in/' + f.h))) need.set(f.h, f); }
  const size = [...need.values()].reduce((t, f) => t + f.s, 0), free = fs.statfsSync(own); if (free.bavail * free.bsize < size * 1.02 + 2e9 * (WAIT > 1000)) stop(`${gb(size)} are needed and there is too little room on this drive.`); console.log(`${take.length} files to take over, ${gb(size)} to fetch; ${drop.length} removed by the other.`);
  fs.mkdirSync(at('in'), { recursive: true }); const url = Object.fromEntries(all.flatMap(r => r.assets.map(a => [a.name, a.url]))), bites = [], pieces = [...need.values()].flatMap(f => f.at.map((s, k) => ({ f, k, pack: s[0], from: s[1], size: s[2], off: f.at.slice(0, k).reduce((t, q) => t + q[2], 0) }))).sort((a, b) => a.pack < b.pack ? -1 : a.pack > b.pack ? 1 : a.from - b.from);
  for (const q of pieces) { const l = bites.at(-1); if (l && l.pack === q.pack && l.from + l.size === q.from && l.size + q.size <= BITE) { l.of.push(q); l.size += q.size; } else bites.push({ pack: q.pack, from: q.from, size: q.size, of: [q] }); }
  for (const f of need.values()) { const d = fs.openSync(at(`in/${f.h}.part`), 'w'); fs.ftruncateSync(d, f.s); fs.closeSync(d); } let got = 0, next = 0, told = 0;
  const one = async () => { for (let i; (i = next++) < bites.length;) for (let t = 0; ; t++) try {
    const l = bites[i]; if (l.size) { const r = await get(url[l.pack], l.from, l.size); let k = 0, in_ = 0, d = null; for await (const c of r.body) for (let o = 0; o < c.length;) { while (in_ === l.of[k].size) { if (d !== null) fs.closeSync(d); d = null; k++; in_ = 0; } const q = l.of[k]; d ??= fs.openSync(at(`in/${q.f.h}.part`), 'r+'); const n = Math.min(c.length - o, q.size - in_); fs.writeSync(d, c, o, n, q.off + in_); in_ += n; o += n; } if (d !== null) fs.closeSync(d); if (l.of.slice(k + 1).some(q => q.size) || in_ !== l.of[k].size) throw Error('the line broke'); }
    got += l.size; if (got - told > 1e9) { told = got; console.log(`${gb(got)} of ${gb(size)}`); } break; } catch (e) { if (t >= 5) stop(`${e.message}. The same command tries again.`); await pause(WAIT); } }; await Promise.all([one(), one(), one()]);
  const b = Buffer.alloc(1 << 22); for (const f of need.values()) { const h = createHash('sha256'), d = fs.openSync(at(`in/${f.h}.part`), 'r'); for (let n; (n = fs.readSync(d, b)) > 0;) h.update(b.subarray(0, n)); fs.closeSync(d); if (h.digest('hex') !== f.h) { fs.rmSync(at(`in/${f.h}.part`)); stop('A file arrived damaged. Nothing was touched; run it again.'); } fs.renameSync(at(`in/${f.h}.part`), at('in/' + f.h)); }
  const kept = `kept/${there.version}-${Date.now()}`, aside = p => { fs.mkdirSync(path.dirname(at(`${kept}/${p}`)), { recursive: true }); fs.renameSync(path.join(base, p), at(`${kept}/${p}`)); }, uses = {}; for (const p of take) uses[there.files[p].h] = (uses[there.files[p].h] ?? 0) + 1;
  for (const p of drop) aside(p); for (const p of take) { const h = there.files[p].h, f = path.join(base, p); if (mine[p] && both.includes(p)) aside(p); fs.mkdirSync(path.dirname(f), { recursive: true }); if (--uses[h]) fs.copyFileSync(at('in/' + h), f); else fs.renameSync(at('in/' + h), f); }
  fs.rmSync(at('in'), { recursive: true }); save('state.json', { to, version: there.version, files: Object.fromEntries(Object.entries(there.files).map(([p, f]) => [p, f.h])) }); console.log(`This PC has state ${there.version} ("${there.name}", ${there.by}) now.${fs.existsSync(at(kept)) ? ` What it replaced or removed lies in unreal/Saved/Share/${kept}.` : ''}`);
}
