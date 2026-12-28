// Pictures of one moment with two sets of shaders, everything else the same:  node tools/compare/shots.mjs job.json <folder>
// A job: { map, quality, size, dpr, car, settings, old: folder of the other game, which: words that a shader must hold to be exchanged, a, b: names of the sets (old, now, unguarded), shots: [{ name, ...place in page.js }], count, time }
// Each shot gives <name>.jpg with a, b and how far apart they are (eight times as strong), and a line of numbers. `count` adds the look-ups for each pixel; `time` the milliseconds for the world alone and for the road and ground in it, `frames` those for whole frames, a and b in turns.
// on: { name: 'code' } is run whenever that set is put on, so that a and b can also be two settings instead of two sets of shaders.
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs'; import { open } from './game.mjs';
const [, , file, out] = process.argv, job = JSON.parse(readFileSync(file, 'utf8')); mkdirSync(out, { recursive: true });
const { old, which = 'asphaltT|cragT', a = 'old', b = 'now', shots, count = 0, time = 0, frames = 0, on = {} } = job, g = await open(job), { p, log } = g, kind = t => /\bgl_Position\b/.test(t) ? 'v' : 'f', lines = t => new Set(t.split('\n').map(l => l.trim()).filter(l => l.length > 3));
const theirs = old ? JSON.parse(readFileSync(old, 'utf8')) : [], known = new Map();
// For each shader the game asked for, the one of the other game that is most like it.
async function pair() {
  const mine = await p.evaluate(which => [...cmp.sources].filter(t => new RegExp('uniform sampler2D[^;]*(' + which + ')').test(t)), which), all = theirs.map(t => [t, kind(t), lines(t)]), fresh = [];
  for (const t of mine) { if (known.has(t)) continue; if (theirs.includes(t)) { known.set(t, t); continue; } const l = lines(t); let best = null, top = 0; for (const [q, k, m] of all) { if (k !== kind(t)) continue; let n = 0; for (const x of l) if (m.has(x)) n++; const s = n / Math.max(l.size, m.size); if (s > top) { top = s; best = q; } } known.set(t, best); fresh.push([t, best]); log('paired', kind(t), `${(top * 100).toFixed(1)}% the same lines,`, l.size - [...l].filter(x => lines(best).has(x)).length, 'lines differ'); }
  await p.evaluate(list => { cmp.swaps.old ??= new Map(); for (const [t, q] of list) cmp.swaps.old.set(t, q); }, fresh); return fresh.length;
}
await p.evaluate(async on => { window.sort = (await import('/src/order.js').catch(() => ({}))).order; for (const [k, js] of Object.entries(on)) cmp.on[k] = new Function(js); }, on);
await p.evaluate(which => { const re = new RegExp('uniform sampler2D[^;]*(' + which + ')'), text = (name, t) => { const w = cmp.swaps[name]; return (typeof w === 'function' ? w(t) : w?.get(t)) ?? t; };
  cmp.swaps.unguarded = t => t.replace(/if \( pointLight\.color != vec3\( 0\.0 \) \) \{ (getPointLightInfo\([^;]*;[\s\S]*?)if \( directLight\.visible \) \{ (RE_Direct\([^;]*;) \} \}/g, '$1$2').replace('if (gAir.w > .01) for', 'for');
  for (const name of ['old', 'now']) cmp.swaps['count ' + name] = t => re.test(t) ? cmp.counting(text(name, t)) : t; }, which);
const rows = []; try {
  for (const { name, js, ...place } of shots) {
    const at = await p.evaluate(s => cmp.place(s), place); if (js) await p.evaluate(js); if (a === 'old' || b === 'old') await pair();
    const r = await p.evaluate(({ a, b, name }) => { cmp.wear(a); cmp.again(); cmp.again(); const x = cmp.grab(); cmp.wear(b); cmp.again(); cmp.again(); const y = cmp.grab(), d = cmp.diff(x, y), { picture, ...n } = d; return { n, sheet: cmp.sheet([[a, x], [b, y], ['apart, x8', picture]], name) }; }, { a, b, name }); writeFileSync(`${out}/${name}.jpg`, Buffer.from(r.sheet, 'base64')); const row = { name, ...r.n };
    if (count) Object.assign(row, await p.evaluate(({ a, b }) => { cmp.wear('count ' + a); const x = cmp.reads(); cmp.wear('count ' + b); const y = cmp.reads(); cmp.wear('now'); return { reads: { [a]: x.each, [b]: y.each, share: x.share } }; }, { a, b }));
    if (time) Object.assign(row, await p.evaluate(({ a, b, n }) => { const t = { [a]: [], [b]: [] }, one = { [a]: [], [b]: [] }, h = ride.stage.highway, mats = [h.road, h.ground_, h.farLand].filter(Boolean), mid = l => l.sort((x, y) => x - y)[l.length >> 1]; for (const k of [a, b]) { cmp.wear(k); cmp.world(); } for (let i = 0; i < n; i++) for (const k of i % 2 ? [a, b] : [b, a]) { cmp.wear(k); cmp.world(); t[k].push(cmp.world()); one[k].push(cmp.alone(mats, 1)); } cmp.wear('now'); const empty = Math.min(cmp.alone([], 1), cmp.alone([], 1)); return { ms: Object.fromEntries([a, b].map(k => [k, { world: +Math.min(...t[k]).toFixed(0), mid: +mid(t[k]).toFixed(0), alone: +(Math.min(...one[k]) - empty).toFixed(0) }])) }; }, { a, b, n: time }));
    if (frames) row.frame = await p.evaluate(({ a, b, n }) => { const t = { [a]: [], [b]: [] }; for (const k of [a, b]) { cmp.wear(k); cmp.six(); } for (let i = 0; i < n; i++) for (const k of i % 2 ? [a, b] : [b, a]) { cmp.wear(k); cmp.whole(); t[k].push(cmp.six()); } cmp.wear('now'); return Object.fromEntries([a, b].map(k => [k, t[k].map(x => Math.round(x))])); }, { a, b, n: frames });
    rows.push(row); log(at, JSON.stringify(row)); writeFileSync(`${out}/numbers.json`, JSON.stringify(rows, null, 1));
  }
} catch (e) { log('FAILED', e.message.slice(0, 1500)); process.exitCode = 1; } await g.close(); process.exit();
