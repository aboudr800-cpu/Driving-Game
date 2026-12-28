// The police on the screen and in the ears: draws the cars of a Chase (chase.js), sounds their sirens and says how the chase stands. Only fetched when there are police.
import { Chase } from './chase.js';
import { makePoliceCar, spec } from './policeCar.js';
import { Siren } from './siren.js';
import { prepare, voiceOf } from '../audio.js';

const $ = id => document.getElementById(id), mph = v => Math.round(v * 2.23694), clock = s => `${Math.floor(s / 60)}:${String(Math.floor(s % 60)).padStart(2, '0')}`;
export class Patrol {
  constructor(game) {
    Object.assign(this, { game, looks: new Map(), pool: [], sirens: new Map(), said: '', until: 0, run: null }); const { world, traffic, stage } = game; this.base = spec(); prepare(voiceOf(this.base));
    // At night, in rain and in fog nobody sees as far.
    this.chase = new Chase(world, traffic, { base: this.base, tell: (what, c) => this.tell(what, c), reach: () => (1 - .3 * stage.dark) / (1 + (stage.scene?.fog?.density ?? 0) * 60) }); this.chase.roam = true;
    const el = this.el = document.createElement('div'); el.id = 'chase'; el.hidden = true; el.setAttribute('role', 'status'); el.innerHTML = '<b></b><span></span><i hidden></i>'; $('hud').append(el); [this.head, this.line, this.bar] = el.children;
  }
  level(name) { this.game.set.police = name; this.chase.setLevel(name); if (name === 'off') { this.chase.clear(); this.hide(); } else if (!this.more) { this.more = true; this.stock(); } }
  // The cars themselves are made one after the other while the game goes on, and each is ready to be drawn before it is needed.
  async stock() { for (let k = 0; k < 3; k++) { if (this.game.set.police === 'off') { this.more = false; return; } const m = await makePoliceCar(); await this.game.warm(m); m.group.visible = false; this.game.scene.add(m.group); this.pool.push(m); await new Promise(r => setTimeout(r, 400)); } }
  start() { this.chase.begin(this.game.car); if (!this.chase.active) this.game.tip('No room for the police here. Get on the road first'); }
  stop() { this.chase.clear(); this.run = null; this.say('', '', 0); this.game.tip('Chase ended'); this.wait = 30; }

  cars(others) { const c = this.chase.cars; if (!c.length) return others; const all = this._all ??= []; all.length = 0; for (const o of others) all.push(o); for (const o of c) all.push(o); return all; }
  step(dt) {
    const { car } = this.game, c = this.chase, was = this.at ??= { x: car.pos.x, z: car.pos.z }, far = Math.hypot(car.pos.x - was.x, car.pos.z - was.z); was.x = car.pos.x; was.z = car.pos.z;
    if (far > 25) { if (c.state !== 'off') { c.clear(); this.run = null; this.say('', '', 0); } this.wait = 12; } // put somewhere else, such as back at the start
    if (c.state === 'off') { if ((this.wait = (this.wait ?? 6) - dt) <= 0 && this.pool.length) { this.wait = 5; c.patrol(car); } return; }
    c.step(dt, car); if (this.run && c.active) { this.run.time += dt; const v = car.vel.length(); this.run.way += v * dt; this.run.top = Math.max(this.run.top, v); }
  }
  tell(what, c) {
    if (what === 'seen' && !this.run) this.run = { time: 0, way: 0, top: 0 }; const r = this.run, sum = r ? `${clock(r.time)}   ${(r.way / 1609.34).toFixed(1)} miles   ${mph(r.top)} mph top speed` : '';
    if (what === 'lost') { this.end = ['You got away', sum]; this.until = 7; this.run = null; } if (what === 'caught') { this.end = ['Busted', sum]; this.until = 7; this.run = null; } if (what === 'call' && c.units.length > 1) this.game.tip('They called for another car');
  }
  // How it stands, at the top of the screen.
  hud(dt) {
    const c = this.chase, n = c.units.length; if (this.until > 0) { this.until -= dt; this.say(this.end[0], this.end[1], 0, c.state === 'caught' ? 'caught' : 'lost'); if (this.until > 0) return; } if (!c.active || !this.run) { this.say('', '', 0); return; }
    if (c.state === 'seen') this.say(c.hold > .4 ? 'Get moving' : 'Police chase', `${clock(this.run.time)}   ${n} ${n === 1 ? 'car' : 'cars'}`, c.hold > .4 ? c.hold / c.skill.hold : 0, 'seen'); else this.say('They lost sight of you', 'Stay hidden', 1 - c.unseen / c.skill.giveUp, 'search');
  }
  say(head, line, bar, state = 'seen') {
    const { el } = this; el.hidden = !head; if (!head) { this.said = ''; return; } const now = head + line + state; if (now !== this.said) { this.said = now; if (this.head.textContent !== head) this.head.textContent = head; this.line.textContent = line; el.dataset.state = state; } this.bar.hidden = !bar; if (bar) { this.bar.style.setProperty('--at', Math.max(0, Math.min(1, bar)).toFixed(3)); this.bar.className = state === 'seen' ? 'held' : ''; }
  }

  // Puts the police cars where they belong in the picture and hands them on as if they were friends' cars: smoke, marks, lamps, flames and motion blur then come by themselves.
  place(k, dt, camera, friends) {
    const { stage, sound, set } = this.game, { units } = this.chase, out = friends.slice(), e = camera.matrixWorld.elements, right = { x: e[0], z: e[2] }, heard = [], now = performance.now() / 1000;
    for (const [id, f] of this.looks) if (!units.some(u => u.id === id)) { f.model.group.visible = false; this.pool.push(f.model); this.looks.delete(id); this.sirens.get(id)?.stop(); this.sirens.delete(id); }
    for (const u of units) {
      let f = this.looks.get(u.id); if (!f) { const model = this.pool.pop(); if (!model) continue; f = { id: 'police' + u.id, car: u.car, model, last: [null, null, null, null], sound: { x: 0, y: 0, z: 0, v: 0, length: u.car.spec.length, acc: 0 } }; this.looks.set(u.id, f); }
      const c = u.car, g = f.model.group, st = u.driver.state; g.position.lerpVectors(c.prevPos, c.pos, k); g.quaternion.slerpQuaternions(c.prevQuat, c.quat, k); const d = g.position.distanceTo(camera.position); g.visible = d < 1600; f.model.away = d > 80; c.braking = (c.gear < 0 ? st.throttle : st.brake) > .05; c.beams = stage.beams > .05 || u.siren; f.model.driver?.show(f.model.away ? 'off' : 'out');
      if (c.gear !== f.gear) { f.gear = c.gear; c.sinceGear = 0; } c.sinceGear = (c.sinceGear ?? 1) + dt; f.model.update(c, c.braking, k, dt); f.model.setNight?.(stage.dark); g.updateMatrixWorld(); f.model.beacon(now + u.id * .37, u.siren && g.visible, stage.glows, 1 - stage.dark); Object.assign(f.sound, { x: g.position.x, y: g.position.y, z: g.position.z, v: c.vel.length() }); out.push(f);
      const x = c.pos.x - camera.position.x, z = c.pos.z - camera.position.z; heard.push({ id: f.id, car: c, x, z, d }); if (sound.ctx) { let s = this.sirens.get(u.id); if (!s && u.siren && d < 420) this.sirens.set(u.id, s = new Siren(sound)); s?.update(u.siren && dt > 0, x, z, d, right, dt, stage.covered, u.near < 45); }
    }
    if (sound.ctx) sound.friends(heard, right, dt, stage.covered, set.crewCars ?? 1); this.hud(dt); return out;
  }
  hide() { this.el.hidden = true; this.said = ''; for (const [, f] of this.looks) { f.model.group.visible = false; this.pool.push(f.model); } this.looks.clear(); for (const [, s] of this.sirens) s.stop(); this.sirens.clear(); if (this.chase.state !== 'off') { this.chase.clear(); this.run = null; this.game.sound.friends?.([], { x: 1, z: 0 }, 0, 0, 1); } }
  marks() { const t = Math.floor(performance.now() / 250) % 2; return this.chase.units.filter(u => u.siren && (u.near < 700 || u.sees)).map(u => ({ x: u.car.pos.x, z: u.car.pos.z, yaw: Math.atan2(-u.car.fwd.x, -u.car.fwd.z), name: '', color: t ? '#ff3b30' : '#3b7bff' })); }
}
