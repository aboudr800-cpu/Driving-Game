// Races as one sees and starts them: the words over the picture, the dark moment while the cars line up, the finish line on the road, and the rules of race.js tied to the room and the car.
import * as T from 'three';
import { label } from './binds.js';
import { Course, FIRST, Race, TYPES, typeName } from './race.js';
import { rate, tuned } from './rating.js';

const $ = id => document.getElementById(id);
export class RaceDay {
  // `game` as for Party, with party(), input, fill() and still().
  constructor(game) {
    this.game = game; const { car, set } = game, party = game.party, id = () => party().room?.id ?? ''; this.shownAs = '';
    this.race = new Race(new Course(game.world), {
      me: id, now: () => performance.now() / 1000, say: (m, to) => party().room?.say({ k: 'race', ...m }, to), mine: (who, t) => { const at = party().room?.mine(who, t * 1000); return at == null ? null : at / 1000; }, card: () => this.card(), self: () => ({ x: car.pos.x, z: car.pos.z, fwd: car.fwd, v: car.vel.length() }), free: () => game.playing() && !!id(),
      others: () => [...party().crew.values()].filter(f => f.car.heard).map(f => ({ id: f.id, name: f.name, x: f.car.pos.x, z: f.car.pos.z, quiet: f.car.quiet })), put: (p, v) => this.put(p, v), clear: (x, z, r) => game.traffic.clear(x, z, r), tip: t => game.tip(t, 3200),
    }); this.choose(set.race);
  }
  choose(n) { this.race.type = TYPES[+n] ? +n : FIRST; }
  static get choices() { return TYPES.map((t, i) => [String(i), typeName(...t)]); }
  key() { if (!this.game.party().active) { this.game.tip('Races are with friends: make a room or join one first', 3200); return; } if (this.game.party().room.id) this.race.key(); }
  next() { this.race.next(); this.game.set.race = this.race.type; this.game.save(); this.game.party().options(); }
  // Their car in one line. What it can do is worked out once for every way it is tuned.
  card() { const { car, set } = this.game, s = car.spec; if (this.carded !== s || this.power !== set.power) { const q = rate(tuned(s, set)); Object.assign(this, { carded: s, power: set.power, its: { car: s.name, cls: q.name, hp: Math.round(q.hp) } }); } return { name: this.game.party().own, ...this.its }; }
  put(p, v) {
    const { car } = this.game, party = this.game.party(); car.launch(p, v); if (car.manual) { car.gear = 1; while (car.gear < car.spec.gears.length && car.wheelRpm() > car.spec.redline * .55) car.gear++; } this.game.still(); this.game.fill(); party.jump++; party.last.copy(car.pos); for (const o of party.others) o.apart = false; this.game.fresh();
  }
  get held() { return this.race.held; }
  hands(state) { if (!this.race.held) return state; const { car } = this.game; return this.race.hands({ x: car.pos.x, z: car.pos.z, fwd: car.fwd, right: car.right, v: car.speed }, this.out ??= { ...state }); }
  keep(dt) { this.race.keep(this.game.car, dt); }
  // While the cars line up nothing else may move them. Whoever leaves the road or changes cars gives up.
  stops(act) { if (!['home', 'reset', 'car'].includes(act)) return false; if (this.race.phase === 'set') return true; if (this.race.phase === 'run' && act !== 'reset') this.race.quit('You left the race'); return false; }
  hear(id, m) { this.race.hear(id, m); }

  tick(dt) { if (this.game.party().active) this.race.tick(dt); else if (this.race.phase !== 'idle' || this.race.wins.size) this.race.stop(); this.line(); }
  // Once for every picture.
  show(playing) {
    const r = this.race, el = $('race'), dark = playing ? r.dark : 0; if ($('race-dark').style.opacity !== String(dark)) $('race-dark').style.opacity = dark; const l = this.game.input.layout, key = label(l, this.game.input.padName ? 'pad' : 'keys', 'race') || label(l, 'keys', 'race') || 'Race button', v = playing ? r.view(key) : null; if (el.hidden === !!v) el.hidden = !v; if (!v) { this.shownAs = ''; return; }
    if (v.big && v.head !== this.beeped) this.beep(v.head === 'Go'); this.beeped = v.big ? v.head : ''; const as = JSON.stringify(v); if (as === this.shownAs) return; this.shownAs = as; el.className = v.big ? 'big' : v.over ? 'over' : ''; const put = (id, t) => { const e = $(id); if (e.textContent !== (t ?? '')) e.textContent = t ?? ''; }; put('race-head', v.head); put('race-line', v.line); put('race-hint', v.hint); $('race-bar').hidden = v.bar === undefined; if (v.bar !== undefined) $('race-bar').firstElementChild.style.width = (v.bar * 100).toFixed(1) + '%';
    $('race-rows').replaceChildren(...v.rows.map(o => { const li = document.createElement('li'); if (o.me) li.className = 'me'; for (const t of [o.place ?? '', o.name, o.text ?? '', o.more ?? '']) li.appendChild(document.createElement('span')).textContent = t; return li; }));
  }
  beep(go) { const { sound } = this.game, c = sound.ctx; if (!c || !sound.master) return; const o = c.createOscillator(), g = c.createGain(), t = c.currentTime, long = go ? .5 : .14; o.type = 'triangle'; o.frequency.value = go ? 1046 : 523; g.gain.setValueAtTime(0, t); g.gain.linearRampToValueAtTime(.16, t + .008); g.gain.setValueAtTime(.16, t + long * .6); g.gain.exponentialRampToValueAtTime(.0005, t + long); o.connect(g).connect(sound.master); o.start(t); o.stop(t + long + .02); }

  // A chequered line across the road where the race ends, with a banner over it where nothing is in the way.
  line() {
    const { scene, world, maps } = this.game, end = this.race.end; if (end === this.at) return; this.at = end; const m = maps(); if (m) m.finish = end ? { x: end.x, z: end.z } : null; if (this.gate) { scene.remove(this.gate); this.gate.traverse(o => o.geometry?.dispose()); this.gate = null; } if (!end) return;
    const g = this.gate = new T.Group(), q = world.road(end.x, end.z, {}), rx = Math.cos(end.yaw), rz = -Math.sin(end.yaw), fx = -Math.sin(end.yaw), fz = -Math.cos(end.yaw), two = world.lanes(q.i).length === 1, half = world.half?.[q.i] ?? 13.4, from = two ? -half : 1.2, to = half, N = 16, at = (a, b) => { const x = end.x + rx * a + fx * b, z = end.z + rz * a + fz * b; return [x, world.sample(x, z).h, z]; }, cloth = this.cloth ??= squares();
    const pos = [], uv = [], ix = []; for (let i = 0; i <= N; i++) for (const b of [0, 2.4]) { const a = from + (to - from) * i / N, [x, y, z] = at(a, b); pos.push(x, y + .025, z); uv.push((a - from) / 4.8, b / 4.8); } for (let i = 0; i < N; i++) { const k = i * 2; ix.push(k, k + 2, k + 1, k + 1, k + 2, k + 3); }
    const strip = new T.BufferGeometry(); strip.setAttribute('position', new T.Float32BufferAttribute(pos, 3)); strip.setAttribute('uv', new T.Float32BufferAttribute(uv, 2)); strip.setIndex(ix); strip.computeVertexNormals(); g.add(new T.Mesh(strip, cloth.road));
    if (world.kind?.[q.i] !== 1) { const a = at(from - (two ? 1.2 : 0), 1.2), b = at(to + 1.2, 1.2), wide = Math.hypot(b[0] - a[0], b[2] - a[2]), top = Math.max(a[1], b[1]) + 6.6; for (const p of [a, b]) { const post = new T.Mesh(new T.CylinderGeometry(.13, .13, top - p[1] + .3, 10), cloth.post); post.position.set(p[0], (top + p[1]) / 2, p[2]); g.add(post); } const flag = new T.PlaneGeometry(wide, 1.2), u = flag.attributes.uv; for (let i = 0; i < u.count; i++) u.setXY(i, u.getX(i) * wide / 2.4, u.getY(i) * .5); const banner = new T.Mesh(flag, cloth.flag); banner.position.set((a[0] + b[0]) / 2, top - .6, (a[2] + b[2]) / 2); banner.rotation.y = end.yaw; g.add(banner); }
    this.game.warm({ group: g }); scene.add(g);
  }
}
function squares() {
  const c = document.createElement('canvas'); c.width = c.height = 64; const x = c.getContext('2d'); for (let i = 0; i < 4; i++) for (let j = 0; j < 4; j++) { x.fillStyle = (i + j) % 2 ? '#141414' : '#f2f2f2'; x.fillRect(i * 16, j * 16, 16, 16); } const map = new T.CanvasTexture(c); map.wrapS = map.wrapT = T.RepeatWrapping; map.colorSpace = T.SRGBColorSpace; map.magFilter = T.NearestFilter; map.anisotropy = 8;
  const lit = more => new T.MeshStandardMaterial({ map, roughness: .8, emissive: 0xffffff, emissiveMap: map, emissiveIntensity: .12, ...more }); return { road: lit({ polygonOffset: true, polygonOffsetFactor: -4, polygonOffsetUnits: -4, side: T.DoubleSide }), flag: lit({ side: T.DoubleSide }), post: new T.MeshStandardMaterial({ color: 0xd8dade, roughness: .5, metalness: .3 }) };
}
