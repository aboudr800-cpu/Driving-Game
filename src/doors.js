// The doors of a car (a RealCar), opened. As long as they stay shut there is nothing here but a small object: the car is drawn from its own meshes, exactly as ever. The first time one is opened, the list of what belongs to it is
// fetched (src/doors, made by tools/doors from the car's own model), and the meshes concerned are cut along it. Each door is then a group of its own, 'doorL' and 'doorR', hung at its line of hinges, with everything on it: panels,
// glass, mirror, handles, seals, its strip of light and its buttons. Once both are shut again the car gets its whole meshes back.
import * as T from 'three';
import { bytes } from './bytes.js';
import BUTTONS from './cabinButtons.json' with { type: 'json' };
import LIST from './doors/list.json' with { type: 'json' };
import { fittings } from './cabinFittings.js';
import { ask, carried, moved, pose, shut, SIDES, strapAngle } from './doorMotion.js';
import { CAR, rankAll } from './order.js';
import { once } from './stock.js';
import { clump, shadeOnly } from './thrift.js';

const FILES = import.meta.glob('./doors/*.bin', { query: '?inline', import: 'default', eager: true }), sheets = {}, GRID = 50;
export const hasDoors = id => id in LIST;

// Unpacks a car's file: for each part of its model which triangles go with which door, the pieces of those that had to be cut through, and what was made new; and the same for each body kit.
export function readDoors(buf) {
  const size = new DataView(buf).getUint32(0, true), head = JSON.parse(new TextDecoder().decode(new Uint8Array(buf, 4, size))), o = 4 + size, bits = (at, n) => new Uint8Array(buf, o + at, Math.ceil(n / 8)), table = list => new Map(list.map(p => [p.part, Object.fromEntries(['L', 'R', 'strapL', 'strapR', 'gone', 'body'].filter(k => k in p).map(k => [k, bits(p[k], p.tris)]))]));
  const mesh = m => { const g = new T.BufferGeometry(), both = new T.InterleavedBuffer(new Int8Array(buf, o + m.nor, m.verts * 4), 4); g.setAttribute('position', new T.BufferAttribute(new Float32Array(buf, o + m.pos, m.verts * 3), 3)); g.setAttribute('normal', new T.InterleavedBufferAttribute(both, 3, 0, true)); g.setAttribute('shade', new T.InterleavedBufferAttribute(both, 1, 3, true)); if (m.uv !== undefined) g.setAttribute('uv', new T.BufferAttribute(new Float32Array(buf, o + m.uv, m.verts * 2), 2)); g.setIndex(new T.BufferAttribute(new Uint16Array(buf, o + m.idx, m.tris * 3), 1)); g.computeBoundingBox(); g.computeBoundingSphere(); return { to: m.to, mat: m.mat, part: m.part, geo: g, src: m.src === undefined ? null : new Uint32Array(buf, o + m.src, m.tris) }; };
  const one = h => ({ parts: table(h.parts), cut: h.cut.map(mesh), light: new Map((h.light ?? []).map(l => [l.part, { ix: new Uint32Array(buf, o + l.ix, l.n), val: new Uint8Array(buf, o + l.val, l.n) }])) }); return { ...one(head), made: head.made.map(mesh), kits: Object.fromEntries(Object.entries(head.kits).map(([k, h]) => [k, { ...one(h), back: table(h.back) }])) };
}
const loadDoors = once('doors', async id => { sheets[id] = readDoors(await new Response(new Blob([await bytes(FILES[`./doors/${id}.bin`])]).stream().pipeThrough(new DecompressionStream('gzip'))).arrayBuffer()); });

const has = (bits, t) => bits[t >> 3] >> (t & 7) & 1;
// Some triangles of a mesh as a mesh of its own. The corners are shared, not copied. `cut` is what interior.js and cabinButtons.js go by: which triangles of which part of the model these are.
function some(geo, list, cut, shade) {
  const at = geo.index.array, ix = new at.constructor(list.length * 3), n = new T.BufferGeometry(); for (let i = 0; i < list.length; i++) { const t = list[i] * 3; ix[i * 3] = at[t]; ix[i * 3 + 1] = at[t + 1]; ix[i * 3 + 2] = at[t + 2]; }
  for (const k in geo.attributes) n.setAttribute(k, geo.attributes[k]); if (shade) n.setAttribute('shade', shade); n.setIndex(new T.BufferAttribute(ix, 1)); n.boundingBox = geo.boundingBox; n.boundingSphere = geo.boundingSphere ?? (geo.computeBoundingSphere(), geo.boundingSphere); if (cut) n.userData.cut = cut; return n;
}
// Lets go of such a mesh without taking the corners from the others that use them.
const drop = g => { for (const k of Object.keys(g.attributes)) g.deleteAttribute(k); g.dispose(); };

export class Doors {
  constructor(car) { this.car = car; this.q = LIST[car.spec.id]; this.state = {}; for (const s of SIDES) if (this.q[s]) this.state[s] = shut(); this.heard = []; this.made = new Map(); this.shades = new Map(); this.tints = []; this.groups = null; this.version = 0; this.busy = null; this.asked = null; this.time = this.q.time ?? 1; }
  get wanted() { const w = this.asked ?? this.state; return Object.fromEntries(SIDES.map(s => [s, !!(this.asked ? w[s] : w[s]?.want)])); }
  // How far the widest one stands open, 0 to 1.
  get ajar() { return Math.max(0, ...Object.values(this.state).map(s => s.at)); }
  // Opens or shuts: { L: true, R: false }. What a car has no door for is ignored.
  set(want) { const now = this.wanted, next = { ...now }; for (const s in this.state) if (s in want) next[s] = !!want[s]; if (SIDES.every(s => next[s] === now[s])) return; if (this.groups) this.go(next); else { this.asked = next; this.ready(); } }
  toggle(side) { if (!this.state[side]) return false; this.set({ [side]: !this.wanted[side] }); return true; }
  go(want) { for (const s in this.state) this.state[s] = ask(this.state[s], want[s]); }
  // Everything that takes a moment: the file, and the cutting. Resolves to whether the doors can be opened.
  ready() { return this.busy ??= (async () => { try { const { id } = this.car.spec; if (!await loadDoors(id) || this.car.gone) return false; while (this.car.outfit?.busy) await this.car.outfit.busy; if (this.car.gone) return false; await this.recut(true); const want = this.asked; this.asked = null; if (want) this.go(want); return true; } catch (e) { console.error('Could not open the doors', e); this.asked = null; return false; } finally { this.busy = null; } })(); }

  // Cuts the car up, or puts it together again. The colours of the cabin are laid on whole meshes, so they come off for that and go straight on again, before the next picture.
  async recut(on) {
    const { car } = this, outfit = car.outfit, wear = car.cabinWear?.on ? outfit?.now?.interior : null; if (wear) outfit.trim(null); if (this.groups) this.join(); if (on) this.split(); this.version++; if (wear) { await outfit.trim(wear); if (this.groups) this.lit(); }
  }
  // Which part of the model a mesh shows, and which of its triangles; null for all of them. Some meshes are pieces already: the pedals (driver.js), what a body kit has left (kits.js), and what is left of the part the shift paddles came from, which is a piece of itself (paddles.js).
  source(geo) {
    const { cut } = geo.userData, of = cut?.of ?? geo, { from } = of.userData, part = this.index.get(of); // `of` is always the part as it was loaded, or what a kit left of it
    if (from) return { part: from.part, tris: cut ? cut.tris.map(t => from.tris[t]) : from.tris }; return part === undefined ? null : { part, tris: cut?.tris ?? null };
  }
  split() {
    const { car, q } = this, { shell, model } = car, sheet = sheets[car.spec.id], kit = car.outfit?.kit ?? null; this.index = new Map(model.parts.map((p, i) => [p.geo, i])); this.undo = []; this.twins = []; this.own = []; this.sorts = this.kinds();
    const G = this.groups = {}; for (const s in this.state) { const g = G[s] = new T.Group(); g.name = 'door' + s; g.home = new T.Vector3(...q[s].hinge); if (q[s].strap) { const b = G['strap' + s] = new T.Group(); b.name = 'strap' + s; b.home = new T.Vector3(...q[s].strap.pin); } } G.body = new T.Group(); G.body.name = 'behind the doors'; G.body.home = new T.Vector3(); for (const k in G) shell.add(G[k]);
    const hang = (x, to) => { x.position.copy(G[to].home).negate(); G[to].add(x); return x; }, twin = (x, geo, to, lone = false, name = x.name) => { const y = new T.Mesh(geo, x.material); Object.assign(y, { castShadow: x.castShadow, receiveShadow: x.receiveShadow, renderOrder: x.renderOrder, frustumCulled: x.frustumCulled, visible: lone || x.visible, name }); y.layers.mask = x.layers.mask; this.twins.push([x, y, lone]); return hang(y, to); };
    // Cuts mesh `x` by `table`, one line of the list. A mesh that belongs to one door altogether just moves over to it.
    const cut = (x, table, tris, of, extra) => {
      const base = x.geometry, n = base.index.count / 3, { made } = this; let lists = made.get(base); if (!lists) {
        const ways = ['L', 'R', 'strapL', 'strapR'].filter(k => table[k]), out = Object.fromEntries([...ways, 'body', 'gone'].map(k => [k, []])); for (let t = 0; t < n; t++) { const w = tris ? tris[t] : t; let to = 'body'; if (table.gone && has(table.gone, w)) to = 'gone'; else for (const k of ways) if (has(table[k], w)) { to = k; break; } out[to].push(t); }
        const note = l => { if (!of.geo) return null; const n = new Uint32Array(l.length); for (let i = 0; i < n.length; i++) n[i] = tris ? tris[l[i]] : l[i]; return { of: of.geo, tris: n }; }, light = this.shade(base, of), geo = {}; lists = { whole: ways.find(k => out[k].length === n), gone: new Set(out.gone.map(t => tris ? tris[t] : t)), geo }; if (!lists.whole) for (const k of [...ways, 'body']) if (out[k].length) geo[k] = some(base, out[k], note(out[k]), light); made.set(base, lists);
      }
      if (lists.whole) { const up = x.parent, at = x.position.clone(); this.undo.push(() => { x.position.copy(at); up.add(x); }); hang(x, lists.whole); return; }
      if (!lists.gone.size && !Object.keys(lists.geo).some(k => k !== 'body')) return; const was = base, seen = x.visible; this.undo.push(() => { x.geometry = was; x.visible = seen; });
      if (lists.geo.body) x.geometry = lists.geo.body; else x.visible = false; for (const k in lists.geo) if (k !== 'body') twin(x, lists.geo[k], k, !lists.geo.body);
      if (lists.gone.size) for (const m of extra) { const here = []; m.src.forEach((t, i) => { if (lists.gone.has(t)) here.push(i); }); if (!here.length) continue; if (of.geo) m.geo.userData.cut ??= { of: of.geo, tris: m.src }; let g = m.geo; if (here.length < m.src.length) this.own.push(g = some(m.geo, here, of.geo && { of: of.geo, tris: Uint32Array.from(here, i => m.src[i]) })); twin(x, g, m.to, !lists.geo.body); } // a kit may have taken some of them away
    };
    const all = []; shell.traverse(x => { if (x.isMesh && x.geometry.index) all.push(x); });
    for (const x of all) {
      if (!x.visible && x.material.isMeshStandardMaterial) continue; // a kit has taken all of it away
      if (x.userData.kit) { const [key, i] = x.userData.kit, t = sheet.kits[key], line = t?.parts.get(i); if (line) cut(x, line, null, { key: key + ' ' + i, light: t.light.get(i) }, t.cut.filter(m => m.part === i)); continue; }
      const s = this.source(x.geometry), line = s && sheet.parts.get(s.part); if (line) cut(x, line, s.tris, { key: 'car ' + s.part, geo: model.parts[s.part].geo, light: sheet.light.get(s.part) }, sheet.cut.filter(m => m.part === s.part));
    }
    const put = (geo, mat, to, name) => { const x = new T.Mesh(geo, mat); x.castShadow = !mat.transparent; x.receiveShadow = true; x.name = name; return hang(x, to); };
    for (const m of sheet.made) put(m.geo, car.mats[m.mat], m.to, 'door made');
    // The insides that a body kit leaves out, as nobody sees them while the doors are shut.
    if (kit) for (const [part, line] of sheet.kits[kit.id]?.back ?? []) for (const to in line) { const { geo, mat } = model.parts[part], key = `back ${kit.id} ${part} ${to}`; if (!this.made.has(key)) { const list = []; for (let t = 0; t < geo.index.count / 3; t++) if (has(line[to], t)) list.push(t); this.made.set(key, some(geo, list, { of: geo, tris: Uint32Array.from(list) }, this.shade(geo, { key: 'car ' + part, light: sheet.light.get(part) }))); } put(this.made.get(key), car.mats[mat], to, 'door back'); }
    this.shadows(shell, model, sheet, hang); this.lights(twin); rankAll(shell, CAR); this.place();
  }
  // With a door open, daylight falls on frame and door edge that lie in the dark while it is shut, which is how their shadowing was baked. A part that this touches gets a shade of its own here, for this car alone,
  // which goes from the one to the other with the door.
  shade(geo, { key, light }) {
    if (!light) return null; const had = this.shades.get(key); if (had) return had; const S = geo.attributes.shade; if (!S) return null; const n = S.count, a = new T.BufferAttribute(new Uint8Array(n), 1, true); for (let i = 0; i < n; i++) a.array[i] = Math.max(0, Math.min(1, S.getX(i))) * 255;
    this.shades.set(key, a); this.tint(a, light.ix, light.val, geo.attributes.position); return a;
  }
  tint(attr, ix, val, P) { this.tints.push({ attr, ix, val, was: Uint8Array.from(ix, i => attr.array[i]), side: Uint8Array.from(ix, i => P.getX(i) < 0 ? 0 : 1), at: '' }); }
  // The same for meshes that wear the cabin's other colours: interior.js writes them anew, with the corners on its seams doubled.
  lit() {
    for (const [, g, , w] of this.car.cabinWear?.on ?? []) { const t = this.tints.find(t => t.attr === g.attributes.shade); if (!t || w.userData.lit) continue; w.userData.lit = true; const S = w.attributes.shade, n = S.count, first = g.attributes.position.count, a = new T.BufferAttribute(new Uint8Array(n), 1, true), to = new Map(t.ix.length ? Array.from(t.ix, (v, k) => [v, t.val[k]]) : []), ix = Array.from(t.ix), val = Array.from(t.val);
      for (let i = 0; i < n; i++) a.array[i] = Math.max(0, Math.min(1, S.getX(i))) * 255; (w.userData.again ?? []).forEach((v, k) => { if (to.has(v)) { ix.push(first + k); val.push(to.get(v)); } }); w.setAttribute('shade', a); this.tint(a, Uint32Array.from(ix), Uint8Array.from(val), w.attributes.position); } this.brighten();
  }
  brighten() { const open = SIDES.map(s => 1 - (1 - Math.min(1, Math.max(0, this.state[s]?.at ?? 0))) ** 2), now = open.map(x => x.toFixed(3)).join(); for (const t of this.tints) { if (t.at === now) continue; t.at = now; const { array } = t.attr, { ix, val, was, side } = t; for (let k = 0; k < ix.length; k++) array[ix[k]] = was[k] + (val[k] - was[k]) * open[side[k]]; t.attr.needsUpdate = true; } }
  // The one plain shape that throws the car's shadow (thrift.js), without its doors, and one for each door. What belongs to a door is found again by the squares of the grid that its corners were put on.
  shadows(shell, model, sheet, hang) {
    const x = shell.children.find(c => c.name === 'shade'); if (!x) return; const s = model.shades; if (!s.doors) {
      const spot = (P, i) => (Math.round(P.getX(i) * GRID) + 4096) * 67108864 + (Math.round(P.getY(i) * GRID) + 4096) * 8192 + Math.round(P.getZ(i) * GRID) + 4096, one = (a, b, c) => { const lo = Math.min(a, b, c), hi = Math.max(a, b, c); return (lo * 262144 + a + b + c - lo - hi) * 262144 + hi; }, ids = new Map(), theirs = new Set(), out = { L: null, R: null }, numbers = (P, add) => { const l = new Int32Array(P.count); for (let i = 0; i < l.length; i++) { const k = spot(P, i); let id = ids.get(k); if (id === undefined) { id = add ? ids.size : -1; if (add) ids.set(k, id); } l[i] = id; } return l; };
      for (const k in this.state) { const list = []; for (const [part, line] of sheet.parts) { const p = model.parts[part], m = this.car.mats[p.mat]; if (!line[k] || p.group !== 'body' || m.transparent || m.alphaTest) continue; const l = []; for (let t = 0; t < p.geo.index.count / 3; t++) if (has(line[k], t)) l.push(t); list.push(some(p.geo, l)); } for (const c of sheet.cut) if (c.to === k) list.push(c.geo); const g = out[k] = clump(list), n = numbers(g.attributes.position, true), I = g.index.array; for (let i = 0; i < I.length; i += 3) theirs.add(one(n[I[i]], n[I[i + 1]], n[I[i + 2]])); }
      const n = numbers(s.body.attributes.position, false), I = s.body.index.array, keep = []; for (let i = 0; i < I.length; i += 3) { const a = n[I[i]], b = n[I[i + 1]], c = n[I[i + 2]]; if (a < 0 || b < 0 || c < 0 || !theirs.has(one(a, b, c))) keep.push(I[i], I[i + 1], I[i + 2]); } out.body = new T.BufferGeometry(); out.body.setAttribute('position', s.body.attributes.position); out.body.setIndex(new T.BufferAttribute(new I.constructor(keep), 1)); out.body.boundingSphere = s.body.boundingSphere; s.doors = out;
    }
    const was = x.geometry; x.geometry = s.doors.body; this.undo.push(() => { x.geometry = was; }); for (const k in this.state) if (s.doors[k]) hang(shadeOnly(s.doors[k]), k);
  }
  // The strips of light along the doors, and keys that were added to one (cabinFittings.js).
  lights(twin) {
    const { leds, fittings: caps, spec } = this.car, u = leds.uniforms, parted = (x, lists) => { const base = x.geometry, all = Array.from({ length: base.index.count / 3 }, (_, t) => t), theirs = new Set(Object.values(lists).flat()); if (!theirs.size) return; for (const k in lists) if (lists[k].length) { const g = some(base, lists[k]); this.own.push(g); twin(x, g, k); } const g = some(base, all.filter(t => !theirs.has(t))); this.own.push(g); x.geometry = g; this.undo.push(() => { x.geometry = base; }); };
    const by = f => Object.fromEntries(Object.keys(this.state).map(s => [s, f(s)])); parted(leds.strips, by(s => { const r = leds.runs?.['door' + s]; return r ? Array.from({ length: (r[1] - r[0]) / 3 }, (_, i) => r[0] / 3 + i) : []; }));
    this.beams = Object.keys(this.state).map(s => { const i = s === 'L' ? 0 : 1; return { s, A: u.ledA.value[i], B: u.ledB.value[i], a: u.ledA.value[i].toArray().slice(0, 3), b: u.ledB.value[i].toArray() }; }).filter(b => b.A.w > 0);
    const own = caps && fittings(spec.id); if (own) { const I = caps.geometry.index.array; parted(caps, by(s => { const l = []; for (const i of this.keysOn(s)) if (own.keys[i]) { const [a, b] = own.keys[i].corners; for (let t = 0; t < I.length / 3; t++) if (I[t * 3] >= a && I[t * 3] < b) l.push(t); } return l; })); }
  }
  // Which of the cabin's buttons sit on a door, by their number.
  keysOn(side) { const { keys = [] } = this.q[side] ?? {}; return (BUTTONS[this.car.spec.id] ?? []).flatMap((b, i) => keys.includes(b.do) ? [i] : []); }
  join() { this.place(true); for (const f of this.undo.reverse()) f(); for (const k in this.groups) this.groups[k].removeFromParent(); for (const g of this.own) drop(g); this.groups = null; this.undo = this.twins = this.own = null; this.version++; }
  // Everything that makes the cut a different one: a body kit, or another version of it.
  kinds() { const k = this.car.outfit?.kit; return k ? `${k.id} ${!!k.near} ${!!k.far} ${k.want}` : ''; }

  // Puts the doors where they are.
  place(home = false) {
    const { groups: G, q } = this; if (!G) return; for (const s in this.state) {
      const at = home ? 0 : this.state[s].at, g = G[s], { axis, angle, slide } = pose(q[s], at); g.position.copy(g.home).add(_v.fromArray(slide)); g.quaternion.setFromAxisAngle(_v.fromArray(axis), angle); g.updateMatrix(); (g.userData.at ??= new T.Matrix4()).copy(g.matrix).multiply(_m.makeTranslation(-g.home.x, -g.home.y, -g.home.z));
      const b = G['strap' + s]; if (b) { b.position.copy(b.home); b.quaternion.setFromAxisAngle(_v.fromArray(q[s].strap.axis).normalize(), strapAngle(q[s], at)); }
    }
    for (const b of this.beams ?? []) { const at = home ? 0 : this.state[b.s].at, a = carried(q[b.s], at, b.a), c = carried(q[b.s], at, b.b); b.A.set(...a, b.A.w); b.B.set(...c); } this.turn = (this.turn ?? 0) + 1; this.brighten();
  }
  // Where something on a door is now, in the car's coordinates: the matrix to put before it, or null for a door that is shut.
  matrix(side) { return this.groups && this.state[side]?.at > 0 ? this.groups[side].userData.at : null; }
  update(dt) {
    if (!this.groups) { if (this.asked && !this.busy) this.ready(); return; } const ready = !this.busy && !this.car.outfit?.busy; if (ready && this.kinds() !== this.sorts) { this.busy = this.recut(true).finally(() => { this.busy = null; }); return; }
    let still = true, busy = false; for (const s in this.state) { const was = this.state[s], now = this.state[s] = moved(was, dt, this.time); for (const h of now.heard) this.heard.push(h); if (now.at !== was.at) still = false; if (now.at || now.want) busy = true; } if (this.heard.length > 8) this.heard.splice(0, 4);
    for (const [x, y, lone] of this.twins) y.visible = (lone || x.visible) && (x.parent?.visible ?? true); if (!still) this.place();
    const { car } = this; car.leds.courtesy = this.ajar > .02 && (car.dim < .72 || car.cover > .5); if (!busy && ready) this.busy = this.recut(false).finally(() => { this.busy = null; });
  }
  dispose() { if (this.groups) this.join(); for (const l of this.made.values()) for (const g of l.isBufferGeometry ? [l] : Object.values(l.geo)) drop(g); this.made.clear(); }
}
const _v = new T.Vector3(), _m = new T.Matrix4();
