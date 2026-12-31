// Playing together: friends' cars, one shared road, voices and the "Play with friends" part of the menu.
import * as T from 'three';
import { CARS, cleanLook, DEFAULT_MODS, enginesOf, fit, modsOf } from './cars.js';
import { CarModel } from './carModel.js';
import { Room } from './net.js';
import { prepare, voiceOf } from './audio.js';
import { openCrew, packCrew } from './driverLook.js';
import { collide, Remote } from './players.js';
import { openLamps } from './cabinState.js';
import { openDoors } from './doorMotion.js';
import { calm } from './cabinMotion.js';
import { cleanOutfit, dressCar, isStock, openOutfit, packOutfit, partsOf, sameOutfit, standsOf, wearOutfit } from './outfit.js';
import { hasModel, loadModel, RealCar } from './realCar.js';
import { until } from './stock.js';
import { FIRST } from './race.js';
import { RaceDay } from './raceDay.js';
import { TABLES } from './traffic.js';
import { REACH, Voice } from './voice.js';
import { KINDS } from './weather.js';
import { CAR, cleanCode, cleanName, newCode, packCar, packTraffic, readCar, readTraffic, TRAFFIC } from './wire.js';

const $ = id => document.getElementById(id), clamp = (x, a, b) => Math.max(a, Math.min(b, x)), num = (x, or = 0) => Number.isFinite(x) ? x : or;
const LETTER = { near: 'Talking to cars nearby', radio: 'Talking on the radio' };
export const VOICE_FIELDS = { near: 'open', radio: 'hold', channel: 1, voices: 1, theirMusic: 1, tags: 'on', bumps: 'on', race: FIRST };

export class Party {
  // `game` is everything from main.js that a shared game touches.
  constructor(game) { Object.assign(this, { game, room: null, crew: new Map(), jump: 0, guest: false, found: false, sent: 0, sentRoad: 0, sentWorld: 0, mail: [] }); this.voice = new Voice(game.sound); this.last = new T.Vector3(); this.menu(); }
  get active() { return !!this.room; }
  get others() { return this._others ??= []; }
  get own() { return cleanName(this.game.set.name) || 'Driver'; }
  about() { const { car, set } = this.game, s = car.spec; return { name: this.own, car: s.id, paint: s.paint, mods: set.mods[s.id], look: s.look, empty: set.driver === 'off', crew: packCrew(set.crew), outfit: packOutfit(s.outfit), mark: this.game.updates?.own, lamps: this.game.lamps?.() ?? 0 }; } // `mods` are the parts as they were bought, so that a game that knows nothing of kits shows the car with those

  join(code, make) {
    this.leave(); const { set, save, sound, car } = this.game; Object.assign(this, { code, made: make, guest: false, found: false, since: performance.now(), note: '' }); this.last.copy(car.pos); save(); sound.start(car.spec, set.volume); this.game.together(true);
    try { this.room = new Room(code, this.about(), { friend: (...a) => this.friend(...a), gone: id => this.gone(id), host: on => this.host(on), news: (...a) => this.news(...a), quick: (...a) => this.quick(...a), stream: (...a) => this.voice.stream(...a), change: () => this.draw(), end: text => this.leave(text) }); } catch (e) { console.error(e); this.leave('This browser cannot connect to friends.'); return; }
    this.voice.room = this.room; this.voice.listen().then(() => this.draw()); history.replaceState?.(null, '', '?room=' + code); this.draw();
  }
  leave(text = '') {
    const room = this.room; this.note = text; if (room) { this.room = null; room.leave(); this.voice.leave(); for (const id of [...this.crew.keys()]) this.gone(id, true); try { history.replaceState?.(null, '', location.pathname); } catch { /* opened as a file */ } this.host(true, true); this.game.together(false); } this.draw();
  }

  // Who is here.
  friend(id, m, first) {
    if (typeof m.mark === 'string' && m.mark !== this.game.updates?.own) this.game.updates?.hint();
    const base = CARS.find(c => c.id === m.car) ?? CARS[0], mods = { engine: clamp(m.mods?.engine | 0, 0, enginesOf(base).length - 1) }; for (const [k] of modsOf(base.id)) mods[k] = !!m.mods?.[k]; const own = { ...DEFAULT_MODS[base.id], ...mods }, outfit = cleanOutfit(base.id, openOutfit(m.outfit), own), parts = partsOf(own, outfit, base.id), spec = { ...fit(base, parts, outfit.rims), stands: standsOf(base.id, outfit, parts), paint: num(m.paint, 0x888888) & 0xffffff, look: cleanLook(m.look, base.id), crew: openCrew(m.crew), outfit }, key = voiceOf(spec) + JSON.stringify([mods, outfit.kit]); // another kit is another body; everything else can be changed on the car that is there
    let f = this.crew.get(id); if (!f) { f = { id, car: new Remote(id), last: [null, null, null, null], sound: { x: 0, y: 0, z: 0, v: 0, length: 4.6, acc: 0 } }; this.crew.set(id, f); this.voice.add(id); } const name = cleanName(m.name) || 'Driver';
    f.want = spec; f.empty = !!m.empty; f.lamps = openLamps(m.lamps); f.doors = openDoors(Number.isInteger(m.lamps) ? m.lamps >> 4 & 3 : 0); // both in one number: a game that knows of no doors only looks at the lamps
    if (f.key !== key) { f.key = key; this.dress(f, spec); } else if (!f.busy) this.paint(f); f.name = name;
    this._others = [...this.crew.values()].map(o => o.car); if (first) { this.game.tip(`${name} is here`); if (this.room.host) this.tellWorld(id); this.song = null; this.game.races?.race.met(id); } this.draw();
  }
  gone(id, quietly) { const f = this.crew.get(id); if (!f) return; this.strip(f); f.label?.remove(); this.crew.delete(id); this.game.races?.race.gone(id); this.voice.remove(id); this._others = [...this.crew.values()].map(o => o.car); if (!quietly) { this.game.tip(`${f.name} left`); this.draw(); } }
  // Their car as they have it now. The one they had stays until the new one is ready to be drawn and heard. Someone who has only just come is seen in a
  // stand-in until theirs has been fetched, and so is anyone whose car cannot be had.
  async dress(f, spec) {
    const { key } = f, on = () => f.key === key && this.crew.get(f.id) === f; f.busy = true; if (!f.car.spec) { f.car.setSpec(spec); f.sound.length = spec.length; }
    const sounds = prepare(voiceOf(spec)).then(ok => { if (!ok) until(() => prepare(voiceOf(spec)), on); }); // sound.friends leaves out an engine whose sounds are missing
    const got = hasModel(spec.id) || loadModel(spec.id); // the fetching starts now, whatever is shown meanwhile
    if (got === true && !f.model && !isStock(spec.outfit)) { if (!on() || !await this.body(f, spec, on, sounds, true)) return; f.busy = false; this.paint(f); f.busy = true; } // nobody waits unseen for rims to arrive: the car comes first
    if (got !== true && !(f.model && await got)) {
      if (!on() || !await this.body(f, spec, on)) return; f.busy = false; this.paint(f);
      if (!await until(() => loadModel(spec.id), on) || !on()) return; f.busy = true;
    }
    if (on() && await this.body(f, spec, on, sounds)) { f.busy = false; this.paint(f); }
  }
  // Puts them in the body there is for this car. Resolves to false when they have changed cars or gone meanwhile.
  // Their outfits are fetched and put on one car after the other, so that a full room does not bring everybody's rims down the line at once. `bare`: without waiting for any of that.
  async body(f, spec, on, sounds, bare = false) {
    const model = new (hasModel(spec.id) ? RealCar : CarModel)(spec); model.light?.removeFromParent(); model.setInside?.(false);
    if (!bare && model.shell && !isStock(spec.outfit)) { await this.inTurn(() => on() && dressCar(model, spec)); model.outfit?.detail(this.close(f)); } await Promise.all([this.game.warm(model), sounds]);
    if (!on()) { model.dispose(); return false; }
    this.strip(f); if (f.car.spec !== spec) f.car.setSpec(spec); f.sound.length = spec.length; f.model = model; f.lookKey = null; model.group.visible = false; this.game.scene.add(model.group); return true;
  }
  inTurn(job) { const mine = (this.queue ?? Promise.resolve()).then(job).catch(e => { console.error('Could not dress a friend’s car', e); }); this.queue = mine; return mine; }
  close(f) { const at = f.model?.group.position ?? f.car.pos, d = at.distanceTo(this.eye ?? this.game.car.pos), on = f.model?.outfit?.near ?? false; return d < (on ? 18 : 15); } // from here on a wheel is some fifty dots high, and the light version of rims and kit does as well
  // Other rims, stance or cabin on the car they are in. Its engine goes on running, as sound.js knows it by its data; so that keeps being the same object.
  wear(f) {
    const { want } = f, now = f.car.spec, { model } = f; if (sameOutfit(now.outfit, want.outfit)) return; const { paint, look, crew } = now; for (const k in now) if (!(k in want)) delete now[k]; Object.assign(now, want, { paint, look, crew }); f.car.setSpec(now); model.stand?.(now); if (!model.shell) return;
    this.inTurn(async () => { if (f.model !== model || f.want !== want) return; await wearOutfit(model, want.outfit, this.game.gl); model.outfit?.detail(this.close(f)); });
  }
  paint(f) { this.wear(f); const { paint, look } = f.want, now = JSON.stringify([look, f.want.crew]); if (f.car.spec.paint !== paint) { f.car.spec.paint = paint; f.model.setPaint(paint); } if (f.lookKey !== now) { f.lookKey = now; f.car.spec.look = look; f.model.setLook?.(look); f.car.spec.crew = f.want.crew; f.model.setCrew?.(f.want.crew); f.model.outfit?.look(); } f.model.shine?.(f.lamps ?? {}); f.model.doors?.set(f.doors ?? {}); }
  strip(f) { if (!f.model) return; this.game.scene.remove(f.model.group); f.model.dispose(); f.model = null; }

  // The host's computer runs the traffic, the weather and the clock.
  host(on, over) {
    const { traffic, weather, set } = this.game, was = this.guest; this.guest = !on; traffic.lead(on); weather.led = !on; if (on && was && over) { weather.hour = set.hour; weather.minutes = set.minutes; weather.choose(set.weather); traffic.amount = set.traffic; }
    else if (on && was) { Object.assign(set, { weather: weather.choice, minutes: weather.minutes, traffic: traffic.amount, bumps: this.bumps ? 'on' : 'off' }); this.game.save(); this.game.tip('You are the host now'); this.tellWorld(); }
    if (!on && !this.found) { this.found = true; setTimeout(() => this.room && this.slot(), 1500); } this.bumps = on ? set.bumps !== 'off' : this.bumps ?? true; this.game.locked(); this.draw();
  }
  // Newcomers park next to each other instead of inside each other.
  slot() { const { car, world } = this.game, s = world.spawn(); if (Math.hypot(car.pos.x - s.x, car.pos.z - s.z) > 3 || car.vel.length() > 1) return; const n = this.room.list.filter(f => f.born < this.room.born).length, by = (n & 1 ? 1 : -1) * Math.ceil(n / 2) * 3; car.place({ x: s.x + Math.cos(s.yaw) * by, z: s.z - Math.sin(s.yaw) * by, yaw: s.yaw }); this.jump++; this.last.copy(car.pos); this.game.fresh(); }
  // Back to the car park where everyone starts, in the free space nearest to the middle.
  home() {
    const { car, world } = this.game, s = world.spawn(), rx = Math.cos(s.yaw), rz = -Math.sin(s.yaw), taken = (x, z) => this.others.some(o => o.heard && Math.hypot(o.pos.x - x, o.pos.z - z) < 2.6); let best = s;
    for (let n = 0; n < 24; n++) { const by = (n & 1 ? 1 : -1) * Math.ceil((n % 8) / 2) * 3, back = [0, 5.6, 19.1][Math.floor(n / 8)], x = s.x + rx * by + rz * -back, z = s.z + rz * by + rx * back; if (!taken(x, z)) { best = { x, z, yaw: s.yaw }; break; } }
    car.place(best); this.jump++; this.last.copy(car.pos); for (const o of this.others) o.apart = false; this.game.fresh();
  }
  tellWorld(to) { const { weather: w, traffic, set, world } = this.game; this.sentWorld = performance.now(); this.room.say({ k: 'world', map: world.name === 'canyon' ? 'canyon' : 'highway', spot: world.home ?? 0, hour: w.hour, minutes: w.minutes, choice: w.choice, kind: w.kind, now: w.now, wet: w.wet, white: w.white, hurry: w.hurry ?? 0, amount: traffic.amount, bumps: set.bumps !== 'off' }, to); }
  // Everyone in a room drives on the same map, the host's: moving to another one loads it for all of them, and they meet again there.
  move(map, spot) { if (!this.room?.host) return; this.room.say({ k: 'map', map, spot }); setTimeout(() => this.game.travel(map, spot, this.code), 400); }
  changed() { this.dirty = true; } // the car, its paint or parts, or the player's name
  strike(away) { if (this.room?.host) this.room.say({ k: 'strike', away }); }

  news(id, m) {
    const { weather: w, traffic } = this.game, boss = id === this.room.hostId;
    if (m.k === 'race') this.game.races?.hear(id, m); else if (m.k === 'song') this.voice.told(id, m.song);
    else if (m.k === 'hits' && this.room.host && Array.isArray(m.list)) for (const h of m.list.slice(0, 20)) traffic.struck(h ?? {});
    else if (m.k === 'strike' && boss) w.strike(clamp(num(m.away, 900), 100, 5000));
    else if (m.k === 'map' && boss) this.game.travel(m.map === 'canyon' ? 'canyon' : 'highway', m.spot ? 1 : 0, this.code);
    else if (m.k === 'world' && boss) {
      const map = m.map === 'canyon' ? 'canyon' : 'highway'; if (map !== (this.game.world.name === 'canyon' ? 'canyon' : 'highway')) { this.game.travel(map, m.spot ? 1 : 0, this.code); return; }
      const first = !this.told; this.told = true; const hour = ((num(m.hour, 12) % 24) + 24) % 24; if (Math.abs(hour - w.hour) > .01) w.hour = hour; w.minutes = clamp(num(m.minutes), 0, 1e4); w.choice = m.choice in KINDS ? m.choice : 'auto'; if (m.kind in KINDS) w.kind = m.kind; w.hurry = m.hurry ? 1 : 0; const k = first ? 1 : .35; for (const n in w.now) w.now[n] += (clamp(num(m.now?.[n], w.now[n]), 0, 20) - w.now[n]) * k; w.wet = clamp(num(m.wet), 0, 1); w.white = clamp(num(m.white), 0, 1);
      traffic.amount = clamp(num(m.amount, 1), 0, 2); this.bumps = !!m.bumps; this.game.locked();
    }
  }
  quick(id, kind, buf) {
    const f = this.crew.get(id); if (!f) return;
    if (kind === CAR) { const o = readCar(buf); if (o) { f.car.take(o, this.room.since(id, o.t)); f.model && (f.model.group.visible = true); } }
    else if (kind === TRAFFIC && id === this.room.hostId) { const o = readTraffic(buf, TABLES); if (o) this.game.traffic.hear(o, this.room.since(id, o.t)); }
  }

  // One physics step of everybody else. Returns how hard we ran into a friend.
  step(dt) { if (!this.room) return 0; let hit = 0; for (const f of this.crew.values()) { f.car.step(dt); if (this.bumps && f.model) hit = Math.max(hit, collide(this.game.car, f.car)); } return hit; }

  // Tells the others about us. Runs even while the window is hidden.
  send(now, state) {
    const room = this.room; if (!room) return; const { car, traffic, music, stage } = this.game; if (now - this.sent < 32) return; this.sent = now;
    if (this.last.distanceToSquared(car.pos) > 100 + car.vel.lengthSq() * .5) this.jump++; this.last.copy(car.pos); const talk = this.voice.talking;
    room.each(packCar(car, performance.now(), { brake: (car.gear < 0 ? state.throttle : state.brake) > .05, beams: stage.mine > .05, near: talk.near, radio: talk.radio, channel: this.voice.channel, jump: this.jump, off: car.wheels.some(w => w.grounded && !w.paved) }));
    if (room.host && now - this.sentRoad > 80) { this.sentRoad = now; const wide = (this.turn = (this.turn ?? 0) + 1) % 4 ? 560 : undefined; // everything far off is told a quarter as often
      const t = performance.now(); for (const f of this.crew.values()) if (f.car.heard) for (const b of packTraffic(traffic.around(f.car.pos.x, f.car.pos.z, wide), t, TABLES)) room.quick(f.id, b); }
    if (!room.host && traffic.reports.size) { room.say({ k: 'hits', list: [...traffic.reports.values()] }, room.hostId); traffic.reports.clear(); }
    if (room.host && now - this.sentWorld > (this.hasty ? 150 : 3000)) { this.hasty = false; this.tellWorld(); }
    if (this.dirty && now - (this.dressed ?? 0) > 200) { this.dirty = false; this.dressed = now; room.tell(this.about()); this.draw(); }
    const on = music.playing && !music.held, s = this.song, moved = s && on && Math.abs(music.time - s.at - (now - s.when) / 1000) > 1.2; // a new song, another volume, or a jump within it
    if (!s || s.on !== on || s.source !== music.source || s.index !== music.index || s.volume !== music.volume || s.video !== music.video || moved || now - s.when > 5000) { const song = this.song = { source: music.source, index: music.index, on, volume: music.volume, video: music.video, at: music.time, when: now }; room.say({ k: 'song', song }); }
    this.voice.share(music);
  }

  // Name above each car, drawn by the page so it stays sharp and readable in any light. Called once the camera is in place.
  names(camera, on) {
    const { set } = this.game; for (const f of this.crew.values()) {
      const el = f.label ??= $('names').appendChild(document.createElement('span')), g = f.model?.group; if (el.textContent !== f.name) el.textContent = f.name; let show = on && set.tags !== 'off' && !!g?.visible;
      if (show) { _p.copy(g.position); const d = _p.distanceTo(camera.position), s = f.car.spec; _p.y += s.height - s.cgHeight + .45 + d * .012; _p.project(camera); show = _p.z < 1 && d > 3 && d < 600; if (show) { el.style.transform = `translate(${((_p.x + 1) / 2 * innerWidth).toFixed(1)}px, ${((1 - _p.y) / 2 * innerHeight).toFixed(1)}px) translate(-50%, -100%) scale(${clamp(1 - d / 400, .7, .95).toFixed(3)})`; el.style.opacity = (clamp((600 - d) / 250, 0, 1) * (f.car.near || f.car.radio ? .8 : .55)).toFixed(2); el.className = f.car.near || f.car.radio ? 'talking' : ''; } }
      if (el.hidden === show) el.hidden = !show;
    }
  }

  // Puts everyone's car where it belongs in the picture. k is how far the picture is between the last two physics steps.
  place(k, dt, camera) {
    const list = this.shown = []; if (!this.room) return list; const { stage, set, car } = this.game; this.eye = camera.position;
    for (const f of this.crew.values()) {
      const c = f.car, g = f.model?.group; if (!g || !c.heard) continue; if (c.quiet > 6) { g.visible = false; continue; } g.visible = true; g.position.lerpVectors(c.prevPos, c.pos, k); g.quaternion.slerpQuaternions(c.prevQuat, c.quat, k); if (c.gear !== f.wasGear) { f.wasGear = c.gear; c.sinceGear = 0; } c.sinceGear = (c.sinceGear ?? 1) + dt; { const off = g.position.distanceToSquared(camera.position); f.model.away = off > 6400; f.model.leds?.detail(off < 625); f.model.beat = f.car.spec?.look?.mode === 'music' ? calm(performance.now() / 1000) : 0; } if (f.model.driver) f.model.driver.show(f.model.away || f.empty ? 'off' : 'out'); f.model.update(c, c.braking, k, dt); f.model.setNight?.(stage.dark); const d = g.position.distanceTo(camera.position); g.visible = d < 1600; c.touch(); if (f.model.outfit && !f.busy) { f.model.outfit.detail(this.close(f)); f.model.outfit.watch(camera.position); }
      Object.assign(f.sound, { x: g.position.x, y: g.position.y, z: g.position.z, v: c.vel.length() });
      list.push(f);
    }
    return list;
  }

  // Everything heard from friends: engines, voices, music.
  hear(dt, camera, inside, covered, held) {
    if (!this.room) return; const { car, sound, music, set } = this.game, v = this.voice, e = camera.matrixWorld.elements, right = { x: e[0], z: e[2] }, near = new Map(), cars = [];
    for (const f of this.crew.values()) { const c = f.car, x = c.pos.x - camera.position.x, z = c.pos.z - camera.position.z, d = c.heard ? c.pos.distanceTo(car.pos) : 1e9; f.away = d; near.set(f.id, { x: c.pos.x - car.pos.x, z: c.pos.z - car.pos.z, d, near: c.near, radio: c.radio, channel: c.channel, window: c.window, fwd: c.fwd }); if (c.heard) cars.push({ id: f.id, car: c, x, z, d: c.pos.distanceTo(camera.position) }); }
    Object.assign(v, { near: set.near, radio: set.radio, channel: +set.channel, volume: set.voices, music: set.theirMusic }); v.mine(held, dt); sound.friends(cars, right, dt, covered, set.crewCars); v.update(near, right, inside, car.window); if (Math.abs((music.duck ?? 1) - v.duck) > .01) { music.duck = v.duck; music.level(); }
  }

  // Next to a friend: behind them on the road, or beside them when they are parked.
  visit(id) {
    const f = this.crew.get(id); if (!f?.car.heard) return; const { car, world, traffic } = this.game, r = f.car, q = world.road(r.pos.x, r.pos.z, {}), busy = (x, z, room) => traffic.list.some(c => Math.hypot(c.x - x, c.z - z) < room + c.length / 2) || this.others.some(o => Math.hypot(o.pos.x - x, o.pos.z - z) < 6);
    const lanes = q.lat < Infinity ? world.lanes(q.i) : []; if (Math.abs(q.lat) < lanes.at(-1) + 3) {
      const side = q.lat < 0 ? -1 : 1, by = lanes.map(l => [Math.abs(l - Math.abs(q.lat)), l]).sort((a, b) => a[0] - b[0]).map(a => a[1]); let best = null;
      for (let n = 3; n < 30 && !best; n++) for (const l of by) { const p = world.spawn(world.step(q.i, -n * side), l * side); if (!busy(p.x, p.z, 9)) { best = p; break; } } best ??= world.spawn(world.step(q.i, -4 * side), by[0] * side); const v = clamp(r.vel.length(), 0, 60); car.launch(best, v);
    } else { const yaw = Math.atan2(-r.fwd.x, -r.fwd.z), spots = [[4, 0], [-4, 0], [8, 0], [-8, 0], [0, 9], [4, 9]].map(([a, b]) => ({ x: r.pos.x + Math.cos(yaw) * a + Math.sin(yaw) * b, z: r.pos.z - Math.sin(yaw) * a + Math.cos(yaw) * b, yaw })); const level = p => Math.abs(world.sample(p.x, p.z).h - (r.pos.y - r.spec.cgHeight)) < .6; car.launch(spots.find(p => !busy(p.x, p.z, 4) && level(p)) ?? spots.find(level) ?? spots[0], 0); }
    this.jump++; this.last.copy(car.pos); for (const o of this.others) o.apart = false; this.game.fresh();
  }

  // The menu.
  menu() {
    const { set, save } = this.game; $('player').value = set.name ?? ''; $('player').oninput = e => { set.name = cleanName(e.target.value); save(); this.changed(); this.draw(); };
    $('make').onclick = () => this.join(newCode(), true); $('join-form').onsubmit = e => { e.preventDefault(); const code = cleanCode($('code').value); if (code.length === 6) this.join(code, false); else { this.note = 'A room code has 6 letters and numbers.'; this.draw(); } };
    $('leave').onclick = () => { this.leave(); $('make').focus(); }; $('copy').onclick = async () => { const link = location.origin + location.pathname + '?room=' + this.code; try { await navigator.clipboard.writeText(link); $('copy').textContent = 'Copied'; } catch { $('copy').textContent = link; } setTimeout(() => { $('copy').textContent = 'Copy invite link'; }, 2500); };
    $('mic').onclick = () => this.voice.listen().then(() => this.draw());
    $('crew-list').onclick = e => { const b = e.target.closest('button'); if (!b) return; const id = b.dataset.id; if (b.dataset.do === 'visit') { this.visit(id); this.game.play(true); } else { const l = this.voice.lines.get(id); if (l) l.hush = !l.hush; this.draw(); } };
    const pick = (id, label, opts) => `<label>${label}<select id="v-${id}">${opts.map(([v, t]) => `<option value="${v}"${String(set[id]) === v ? ' selected' : ''}>${t}</option>`).join('')}</select></label>`;
    this.options = () => { $('voice-set').innerHTML = pick('near', 'Voice to cars nearby', [['open', 'Open mic'], ['hold', 'Hold to talk'], ['off', 'Off']]) + pick('radio', 'Headset radio', [['hold', 'Hold to talk'], ['open', 'Open mic'], ['off', 'Off']]) + pick('channel', 'Radio channel', [1, 2, 3, 4, 5].map(n => [String(n), String(n)])) + pick('tags', 'Names above cars', [['on', 'Shown'], ['off', 'Hidden']]) + pick('bumps', 'Players can hit each other', [['on', 'Yes'], ['off', 'No']]) + pick('race', 'Kind of race', RaceDay.choices); $('v-bumps').disabled = this.guest; if (this.guest) $('v-bumps').value = this.bumps ? 'on' : 'off'; };
    $('voice-set').oninput = e => { const id = e.target.id.slice(2); set[id] = e.target.type === 'range' || id === 'channel' || id === 'race' ? +e.target.value : e.target.value; if (e.target.type === 'range') e.target.nextElementSibling.value = set[id]; if (id === 'bumps') { this.bumps = set.bumps !== 'off'; this.hasty = true; } if (id === 'race') this.game.races?.choose(set.race); save(); }; this.options(); this.draw();
  }
  tune(n) { const { set, save, tip } = this.game; set.channel = n; save(); this.options(); tip(`Radio channel ${n}`); }
  status() {
    const r = this.room; if (!r) return this.note; if (r.trouble) return r.trouble; const wait = performance.now() - this.since; if (r.stranded) return wait < 9000 ? 'Connecting…' : 'Cannot go online from here. Check the internet connection. The copy of the game on claude.ai is not allowed to connect to other players, so use the game’s own website.';
    if (r.list.length) return this.guest ? `${this.crew.get(r.hostId)?.name ?? 'The host'} is the host and sets the weather, time and traffic.` : 'You are the host. Weather, time and traffic in the World tab apply to everyone.'; return this.made ? 'Send the link or the code to your friends. The game does not pause while the room is open.' : wait < 15000 ? 'Looking for your friends…' : 'Nobody is in this room yet. Check the code, or wait here.';
  }
  draw() {
    const r = this.room; $('lobby').hidden = !!r; $('in-room').hidden = !r; const say = this.status(); if ($('room-note').textContent !== say) $('room-note').textContent = say; if (!r) { $('crew').replaceChildren(); return; } $('room-code').textContent = this.code; const v = this.voice;
    $('mic-note').textContent = { on: 'Microphone on.', asking: 'Your browser is asking to use the microphone.', denied: 'Microphone blocked. Allow it in the address bar to talk; you can still listen.', none: 'No microphone found. You can still listen.', lost: 'The microphone was unplugged.', off: '' }[v.state]; $('mic').hidden = ['on', 'asking'].includes(v.state); if (this.optioned !== this.guest + '/' + this.bumps) { this.optioned = this.guest + '/' + this.bumps; this.options(); }
    const rows = [...this.crew.values()].map(f => { const li = document.createElement('li'), s = document.createElement('span'), i = document.createElement('i'), hush = v.lines.get(f.id)?.hush; i.style.background = '#' + (f.car.spec?.paint ?? 0).toString(16).padStart(6, '0'); s.append(i, f.name + (f.id === r.hostId ? ', host' : '')); li.append(s); for (const [what, text] of [['visit', 'Go there'], ['hush', hush ? 'Unmute' : 'Mute']]) { const b = document.createElement('button'); b.dataset.do = what; b.dataset.id = f.id; b.textContent = text; b.ariaLabel = `${text}: ${f.name}`; li.append(b); } return li; });
    { const li = document.createElement('li'), s = document.createElement('span'), i = document.createElement('i'); i.style.background = '#' + (this.game.car.spec.paint ?? 0).toString(16).padStart(6, '0'); s.append(i, `${this.own} (you)${r.host ? ', host' : ''}`); li.append(s); rows.unshift(li); }
    const sign = rows.map(l => l.outerHTML).join(''); if (sign !== this.sign) { this.sign = sign; $('crew-list').replaceChildren(...rows); }
  }
  // The small list of friends on the driving screen.
  hud() {
    const r = this.room; if (!r) return; const v = this.voice, rows = [...this.crew.values()].sort((a, b) => (a.away ?? 0) - (b.away ?? 0)).map(f => { const c = f.car, mi = (f.away ?? 0) / 1609.34; return [f.name, c.radio && c.channel === v.channel ? 'radio' : c.near && f.away < REACH ? 'near' : '', !c.heard || c.quiet > 6 ? 'connecting' : mi < .1 ? Math.round((f.away ?? 0) * 3.281 / 10) * 10 + ' ft' : mi.toFixed(1) + ' mi']; });
    const me = v.talking.radio ? 'radio' : v.talking.near ? 'near' : ''; rows.unshift([this.own, '', '']); const sign = JSON.stringify([rows, me, v.channel]); if (sign === this.hudSign) return; this.hudSign = sign;
    $('crew').replaceChildren(...rows.map(([n, talk, d]) => { const p = document.createElement('p'), b = document.createElement('b'); b.textContent = n; p.className = talk; p.append(b, ' ' + (talk ? talk === 'radio' ? 'on the radio' : 'speaking' : d)); return p; }), Object.assign(document.createElement('p'), { className: me, textContent: me ? LETTER[me] : `Channel ${v.channel}` }));
  }
}
const _p = new T.Vector3();
