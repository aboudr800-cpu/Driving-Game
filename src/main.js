import * as T from 'three';
import { burn, Gauge } from './gauge.js';
import { CameraRig, inTube, seatOf } from './camera.js';
import { CARS, DEFAULT_MODS, enginesOf, FACTORY, FINISHES, fit, LOOK, MODS, NO_ROOF, STOCK, STRIPES } from './cars.js';
import { CarModel } from './carModel.js';
import { hasModel, loadModel, modelFile, RealCar } from './realCar.js';
import { ahead, trouble, until } from './stock.js';
import { underglow } from './lights.js';
import { GROUPS, label, layout, PRESETS, rebind } from './binds.js';
import { Input } from './input.js';
import { CONTROLS, describe, DIRECT, Feel, Guard, simagic, WHEEL_DEFAULTS, WHEEL_FIELDS } from './wheel.js';
import { Force } from './force.js';
import RimWorker from './rimWorker.js?worker&inline';
import { Effects } from './effects.js';
import { carShade, loadKit } from './highway.js';
import { buildScene } from './scene.js';
import { Post } from './post.js';
import { prepare, prepareAround, Sound, soundFiles } from './audio.js';
import { KINDS, Traffic } from './traffic.js';
import { loadTraffic, TrafficModel } from './trafficModel.js';
import { Weather, WEATHERS } from './weather.js';
import { Cabin } from './cabin.js';
import { Wipers, WIPERS } from './wipers.js';
import { Pane } from './pane.js';
import { Dash } from './dash.js';
import { Music, Tube } from './music.js';
import { Autopilot } from './autopilot.js';
import { Party, VOICE_FIELDS } from './party.js';
import { Menu } from './menu.js';
import { rate, toSixty, tuned } from './rating.js';
import { changes } from './changes.js';
import { watch } from './fresh.js';
import { keep as keepShaders, ready } from './ready.js';
import { rehearse } from './rehearse.js';
import { Showcase } from './showcase.js';
import { cleanCode } from './wire.js';
import { DEFAULT_TUNE, STEP, Vehicle } from './vehicle.js';
import { World } from './world.js';
import { Canyon } from './canyon.js';
import { loadCanyon } from './gorge.js';
import { Backroad } from './backroad.js';
import { Ears } from './echo.js';
import { css, Maps } from './map.js';
import { changeOwner, keep, settle, TUNING, wear } from './garage.js';

const $ = id => document.getElementById(id), STORE = 'for-a-ride-settings';
const DEFAULTS = {
  map: 'highway', spot: 0, minimap: 'on', mapCorner: 'bottom', canyonEcho: 1, speakers: 1, musicVolume: 1, sub: 0, bass: 0, mids: 0, treble: 0, balance: 0, speedLoud: 0, car: 'm4', manual: false, view: 0, quality: 'high', volume: .7, rumble: 1, deadzone: .1, curve: 1.6,
  distance: 6.2, height: 2.5, chaseFov: 58, follow: 6, seatHeight: 0, seatBack: 0, cockpitFov: 66, shake: 1, tone: 0, crackle: 4, bangs: 1, crewCars: 1, trafficSound: 1, rainSound: 1, brightness: 1, blur: .5, smoke: 1, traffic: 1, hour: 15, minutes: 48, weather: 'auto', lights: 'auto', wipers: 'auto', mirrors: 'on', name: '', binds: { preset: 'standard' }, ...VOICE_FIELDS, ...DEFAULT_TUNE, ...WHEEL_DEFAULTS, wheelSure: '', wheelLag: .05, wheelQuiet: false, wheelVia: 'browser', wheelKnown: false, wheelDirect: '', rimless: 'off',
};
const set = { ...DEFAULTS, mods: structuredClone(DEFAULT_MODS) };
try { Object.assign(set, JSON.parse(localStorage.getItem(STORE))); } catch { /* storage may be blocked */ }
if (!set.wheelQuiet) { set.wheelEngine = 0; set.wheelQuiet = true; } // engine vibration used to be on from the start; strong wheels turn it into a buzz
wear(settle(set), set.car in set.mods ? set.car : set.car = CARS[0].id);
const save = () => { try { localStorage.setItem(STORE, JSON.stringify(set)); } catch { /* same */ } };

// Each car stands in the colour its player gave it; one with a livery wears that until then.
const colors = () => Object.fromEntries(CARS.map(c => [c.id, set.looks[c.id].paint ?? c.paints[0]])); let paints = colors();
function fitted(id) { const base = CARS.find(c => c.id === id) ?? CARS[0]; return { ...fit(base, set.mods[base.id]), paint: paints[base.id], look: set.looks[base.id] }; }

const canvas = $('view');
const renderer = new T.WebGLRenderer({ canvas, antialias: false, powerPreference: 'high-performance' });
renderer.shadowMap.enabled = true; renderer.shadowMap.type = T.PCFShadowMap;
const camera = new T.PerspectiveCamera(60, 1, .3, 40000);

prepare(set.car); prepareAround(); // the sounds of the chosen car are fetched alongside its model; the other cars follow once the game runs (see the end)
const fine = set.quality === 'low' ? 2048 : 4096, [kit, vehicles, , canyon] = await Promise.all([loadKit(fine), loadTraffic(), loadModel(set.car), set.map === 'canyon' ? loadCanyon(fine) : null]);
const world = canyon ? new Canyon(canyon.land, set.spot ? 1 : 0) : new World(), stage = buildScene(renderer, world, kit, canyon), { scene } = stage;
const effects = new Effects(scene, world), post = new Post(renderer), input = new Input(canvas, k => set[k]), sound = new Sound(), rig = new CameraRig(camera);
const car = new Vehicle(fitted(set.car), world, set);
const weather = new Weather(); weather.hour = set.hour; weather.minutes = +set.minutes; weather.choose(set.weather, true);
const traffic = canyon ? new Backroad(world) : new Traffic(world), others = new TrafficModel(scene, vehicles, stage.glows); traffic.amount = set.traffic;
car.manual = set.manual; rig.view = set.view % 3 || 0;
const music = new Music(new Tube()), dash = new Dash(music), cabin = new Cabin(renderer), wipers = new Wipers(); wipers.mode = set.wipers; cabin.on = set.mirrors !== 'off';
const pane = new Pane(); dash.pane = pane; const autopilot = new Autopilot(world); weather.onStrike = away => party.strike(away);
let model, playing = false, muted = false, away = false; // away: another tab or program is in front

const QUALITY = { low: [.75, 1024, 0, 0, 0], medium: [1, 2048, 1, 4, 1], high: [1.5, 4096, 1, 4, 2], ultra: [2, 4096, 1, 4, 3] }; // picture scale, shadow detail, tree shadows, edge smoothing, sides of the reflection retaken per frame
function resize() {
  const [ratio, shadow, trees, smooth] = QUALITY[set.quality] ?? QUALITY.high; stage.clouds.resize({ low: 1024, medium: 1536, high: 2560 }[set.quality] ?? 3072);
  renderer.setPixelRatio(ratio < 1 ? ratio : Math.min(devicePixelRatio, ratio)); renderer.setSize(innerWidth, innerHeight, false);
  camera.aspect = innerWidth / innerHeight; camera.updateProjectionMatrix();
  post.setSize(renderer.domElement.width, renderer.domElement.height, smooth);
  effects.scale.value = renderer.domElement.height;
  if (stage.sun.shadow.mapSize.x !== shadow) { stage.sun.shadow.mapSize.set(shadow, shadow); stage.sun.shadow.map?.dispose(); stage.sun.shadow.map = null; }
  stage.highway.setShadows(!!trees); stage.highway.closeTo.value = { low: 0, medium: 26, high: 36 }[set.quality] ?? 46; stage.highway.planted = null; if (stage.highway.grass) stage.highway.grass.thick = { low: 0, medium: .4, high: .75 }[set.quality] ?? 1;
}
addEventListener('resize', resize);

const build = spec => new (hasModel(spec.id) ? RealCar : CarModel)(spec), warm = m => ready(m, { renderer, scene, camera, target: () => post.scene }); let turn = 0, coming = null;
// A different car is made ready first, while the one before it stays; only the last one asked for is used. Resolves to whether it was.
async function setCar(id) {
  const mine = ++turn; let next = null, spec; coming = id; $('cars').querySelectorAll('button').forEach(b => { b.ariaBusy = String(b.dataset.id === id && !!model && id !== car.spec.id); });
  if (model && id !== car.spec.id) {
    const sounds = prepare(id); await loadModel(id); if (mine !== turn) return false; // fetched now if it was not yet; if that fails, it is the stand-in for the time being
    spec = fitted(id); next = build(spec); await Promise.all([warm(next), sounds]); if (mine !== turn) { next.dispose(); return false; }
  }
  wear(set, id); for (const k of TUNING) { const el = $('s-' + k); if (el) { el.value = set[k]; el.nextElementSibling.value = set[k]; } }
  spec ??= fitted(id); const here = { x: car.pos.x, z: car.pos.z, yaw: 0 };
  const f = new T.Vector3(0, 0, -1).applyQuaternion(car.quat); here.yaw = Math.atan2(-f.x, -f.z);
  if (model) { keepShaders(renderer); scene.remove(model.group, model.light); model.dispose(); }
  car.setSpec(spec); car.place(here); model = next ?? build(spec); scene.add(model.group, model.light); dash.fit(model); cabin.fit(model, spec);
  sound.setCar(spec); prepare(spec.id); party.changed(); set.car = spec.id; save(); rig.fresh = true; coming = null;
  drawGarage(); if (!(model instanceof RealCar)) rebody(id); return true;
}
// The car's real body could not be had when it was needed. Once it can, it takes the stand-in's place, and nothing else about the car or its movement changes.
async function rebody(id) {
  const bare = () => car.spec.id === id && !(model instanceof RealCar); if (!await until(() => loadModel(id), bare) || !bare()) return;
  const { spec } = car, next = build(spec); await warm(next); if (car.spec !== spec || !bare()) { next.dispose(); if (bare()) rebody(id); return; }
  keepShaders(renderer); scene.remove(model.group); model.dispose(); model = next; scene.add(model.group); model.setPaint(spec.paint); dash.fit(model); cabin.fit(model, spec); dress();
}

function drawGarage() {
  const s = car.spec, m = s.mods, l = s.look, f = FACTORY[s.id], hex = v => '#' + v.toString(16).padStart(6, '0'), coats = ['secondFin', 'rimFin', 'caliperFin'], color = (k, label, v, fin) => `<div class="row"><label for="g-${k}">${label}</label><span class="${fin ? 'two' : ''}"><input type="color" id="g-${k}" value="${hex(v)}">${fin ? `<select id="g-${fin}" aria-label="${label}, material">${(coats.includes(fin) ? ['Factory material'] : []).concat(FINISHES).map((e, i) => { const n = coats.includes(fin) ? i : i + 1; return `<option value="${n}"${n === l[fin] ? ' selected' : ''}>${e}</option>`; }).join('')}</select>` : ''}</span></div>`, pick = (k, label, list) => `<label class="row">${label}<select id="g-${k}">${list.map((e, i) => `<option value="${i}"${i === l[k] ? ' selected' : ''}>${e}</option>`).join('')}</select></label>`;
  drawCard(); $('garage').innerHTML = `<div data-part="parts"><label class="row">Engine<select id="g-engine">${enginesOf(CARS.find(c => c.id === s.id)).map((e, i) => `<option value="${i}"${i === m.engine ? ' selected' : ''}>${e}</option>`).join('')}</select></label>`
    + MODS.filter(([id]) => id !== 'roof' || !NO_ROOF.includes(s.id)).map(([id, label, note]) => `<label class="part"><input type="checkbox" id="g-${id}"${m[id] ? ' checked' : ''}><span>${label}<small>${note}</small></span></label>`).join('')
    + `</div><div data-part="paint">` + color('paint', 'Body', s.paint, 'paintFin') + color('second', `Secondary (${f.part})`, l.second ?? f.second, 'secondFin') + color('rim', 'Rims', l.rim ?? (m.wheels ? 0x9a7436 : f.rim), 'rimFin') + color('caliper', 'Brake calipers', l.caliper ?? f.caliper, 'caliperFin')
    + pick('stripes', 'Stripes', STRIPES) + (l.stripes ? color('stripe', 'Stripe color', l.stripe, 'stripeFin') : '')
    + `<label class="row">Window tint<input type="range" id="g-tint" min="0" max="1" step=".05" value="${l.tint}"></label>`
    + `<label class="part"><input type="checkbox" id="g-under"${l.under ? ' checked' : ''}><span>Underglow<small>Light on the road under the car, brightest after dark</small></span></label>` + (l.under ? color('glow', 'Underglow color', l.glow) : '')
    + `<div class="pair"><button id="g-random">Random body color</button><button id="g-factory">Factory look</button></div></div>`;
}
// The car's name, its class and what it can do, beside the car itself.
const PHOTOS = import.meta.glob('./thumbs/*.webp', { query: '?inline', import: 'default', eager: true }), badge = r => `<span class="class" data-class="${r.name}"><i>${r.name}</i><b>${r.score}</b></span>`;
const ranked = () => CARS.map(c => ({ c, q: rate(tuned(fitted(c.id), set.tunes[c.id])) })).sort((a, b) => a.q.score - b.q.score); // the lowest class first
function drawCard() {
  drawFigures();
  $('cars').innerHTML = ranked().map(({ c, q }) => `<button data-id="${c.id}" aria-pressed="${c.id === car.spec.id}"><img src="${PHOTOS[`./thumbs/${c.id}.webp`]}" alt="">${badge(q)}<b>${c.name}</b><small>${c.note}</small></button>`).join('');
}
function drawFigures() {
  // Beside each figure stands how far the fitted parts have moved it from the stock car.
  const s = car.spec, stock = fit(CARS.find(c => c.id === s.id), STOCK), r = rate(tuned(s, set)), o = rate(stock), t = toSixty(s, set), t0 = toSixty(stock), num = n => n.toLocaleString('en-US'), gap = (now, was, digits, up) => { const d = +(now - was).toFixed(digits); return d ? `<em class="${d > 0 === up ? 'gain' : 'loss'}">${d > 0 ? '+' : '−'}${Math.abs(d).toLocaleString('en-US', { minimumFractionDigits: digits })}</em>` : ''; };
  $('card').innerHTML = `<h2>${s.name}</h2><p id="figures">${badge(r)}<small>${r.score !== o.score ? `Stock ${o.score}` : 'Stock'}</small></p><dl>`
    + [['Top speed', num(r.top) + ' mph', gap(r.top, o.top, 0, true)], ['0–60 mph', t.toFixed(2) + ' s', gap(t, t0, 2, false)], ['Power', num(r.hp) + ' hp', gap(r.hp, o.hp, 0, true)], ['Weight', num(r.pounds) + ' lb', gap(r.pounds, o.pounds, 0, false)]].map(([k, v, d]) => `<div><dt>${k}</dt><dd>${d}${v}</dd></div>`).join('') + '</dl>'
    + Object.entries(r.bars).map(([k, v]) => `<div class="bar"><span>${k}</span><meter min="0" max="10" value="${(v * 10).toFixed(1)}" style="--v:${v.toFixed(3)}"></meter><b>${(v * 10).toFixed(1)}</b></div>`).join('');
}

// Menu.
const COLORS = ['second', 'rim', 'caliper', 'stripe', 'glow'], worn = () => set.looks[car.spec.id];
function dress() { model.setLook?.(worn()); party.changed(); }
function paintCar(hex) { paints[car.spec.id] = car.spec.paint = hex; model.setPaint(hex); party.changed(); }
$('garage').oninput = e => {
  const id = e.target.id.slice(2), v = e.target.value; if (id === 'paint') paintCar(worn().paint = parseInt(v.slice(1), 16)); else if (COLORS.includes(id)) { worn()[id] = parseInt(v.slice(1), 16); dress(); } else if (id === 'tint') { worn().tint = +v; dress(); }
};
$('garage').onchange = e => {
  const id = e.target.id.slice(2), m = set.mods[car.spec.id];
  if (id === 'paint' || id === 'tint' || COLORS.includes(id)) { save(); return; }
  if (id.endsWith('Fin') || id === 'stripes' || id === 'under') { worn()[id] = id === 'under' ? e.target.checked : +e.target.value; dress(); save(); drawGarage(); $(e.target.id)?.focus(); return; }
  m[id] = id === 'engine' ? +e.target.value : e.target.checked;
  setCar(car.spec.id); $(e.target.id)?.focus();
};
$('garage').onclick = e => {
  if (e.target.id === 'g-random') { paintCar(worn().paint = Math.floor(Math.random() * 0xffffff)); save(); drawGarage(); $('g-random').focus(); }
  if (e.target.id === 'g-factory') { const c = CARS.find(c => c.id === car.spec.id); Object.assign(worn(), LOOK, { paint: c.livery ? null : worn().paint }); if (c.livery) paintCar(c.paints[0]); dress(); save(); drawGarage(); $('g-factory').focus(); }
};
$('cars').onclick = e => { const b = e.target.closest('button'); if (b) setCar(b.dataset.id).then(done => { if (done && (document.activeElement === document.body || $('cars').contains(document.activeElement))) $('cars').querySelector(`[data-id="${b.dataset.id}"]`).focus(); }); };
// Keybinds: a ready-made layout, or the player's own, made by pressing a button in the table and then the key it should be.
function drawBinds(wait) {
  const l = layout(set.binds), cell = (kind, a) => `<td><button data-kind="${kind}" data-act="${a}" aria-label="Change">${wait?.kind === kind && wait.act === a ? kind === 'pad' ? 'Press a button…' : 'Press a key…' : label(l, kind, a) || '–'}</button></td>`;
  $('layout').innerHTML = [...Object.entries(PRESETS).map(([k, p]) => [k, p.name]), ...set.binds?.keys ? [['custom', 'My own']] : []].map(([v, t]) => `<option value="${v}"${v === (set.binds?.preset ?? 'standard') ? ' selected' : ''}>${t}</option>`).join('');
  $('keys').innerHTML = GROUPS.map(([g, rows]) => `<tr><th colspan="3">${g}</th></tr>` + rows.map(([a, name]) => `<tr><td>${name}</td>${/left|right/.test(a) ? '<td>Left stick</td>' : cell('pad', a)}${cell('keys', a)}</tr>`).join('')).join('');
}
function useBinds(b) { set.binds = b; input.bind(b); save(); drawBinds(); }
$('layout').onchange = e => useBinds({ ...set.binds, preset: e.target.value });
$('keys').onclick = e => {
  const b = e.target.closest('[data-act]'); if (!b) return; const { kind, act } = b.dataset; $('bind-note').textContent = kind === 'pad' ? 'Press the controller button to use, or Esc to cancel.' : 'Press the key to use, or Esc to cancel.';
  input.listen(kind, code => { $('bind-note').textContent = ''; if (code === null) drawBinds(); else useBinds(rebind(set.binds, kind, act, code)); $('keys').querySelector(`[data-kind="${kind}"][data-act="${act}"]`)?.focus(); }); drawBinds({ kind, act });
};
input.bind(set.binds); drawBinds();
// The steering wheel: which button or pedal does what, and the forces sent back to it.
const wheel = input.wheel, force = new Force(), feel = new Feel(), guard = new Guard(); force.make = () => new RimWorker(); force.flip = set.wheelFlip === 'on' ? -1 : 1;
function drawWheel() {
  const map = wheel.map(), q = wheel.asking; $('wheel-binds').tBodies[0].innerHTML = CONTROLS.map(([a, name, kind]) => `<tr><td>${name}</td><td><button data-put="${a}">${q?.name === a ? kind === 'turn' ? 'Turn it to the right…' : kind ? 'Press and let go…' : 'Press it…' : describe(map[a], wheel.main?.id)}</button></td><td>${map[a] && a !== 'steer' ? `<button data-off="${a}" aria-label="Clear ${name.toLowerCase()}">Clear</button>` : ''}</td></tr>`).join('');
}
function assign(name, b) { set.wheelMap = { ...wheel.map(), [name]: b }; wheel.was[name] = true; opened = true; save(); drawWheel(); $('wheel-binds').querySelector(`[data-put="${name}"]`)?.focus(); }
$('wheel-binds').onclick = e => {
  const b = e.target.closest('button'); if (!b) return; if (b.dataset.off) { assign(b.dataset.off, null); return; }
  const a = b.dataset.put; if (wheel.asking?.name === a) { stopAsking(); return; } wheel.ask(a, input.all()); $('wheel-note').textContent = a === 'steer' ? 'Turn the wheel a quarter turn to the right. Esc cancels.' : 'Waiting. Esc cancels.'; drawWheel(); $('wheel-binds').querySelector(`[data-put="${a}"]`).focus();
};
function stopAsking() { if (!wheel.asking) return false; wheel.asking = null; $('wheel-note').textContent = ''; opened = true; drawWheel(); return true; }
addEventListener('keydown', e => { if (e.code === 'Escape' && stopAsking()) e.stopImmediatePropagation(); }, true);
$('sim-use').onclick = () => { suit(true); $('sim-note').textContent = 'Set. Drive a lap, then change only the strongest force.'; };
$('wheel-clear').onclick = () => { set.wheelMap = null; save(); drawWheel(); };
async function lockWheel() { wheel.span = await force.range(set.wheelLock); const s = $('s-wheelSpan'); if (s) s.disabled = !!wheel.span; }
const FORCES = { on: () => 'Force feedback is on' + (set.wheelVia === 'helper' ? ' through the helper.' : '.') + (wheel.span ? ' The game sets how far the wheel turns.' : ''), none: () => 'Off. Press Connect and pick your wheel from the list the browser shows. If nothing happens, close other programs that control the wheel.', missed: () => 'No wheel was picked. Press Connect, click your wheel in the list the browser shows, then click Connect there. If the wheel is not in that list, check that it is plugged in and in PC mode.', unknown: () => `${force.name || 'That device'} was picked, but this wheel does not take forces straight from a browser. Use the wheel helper below: download it, open it, then press Connect through the helper.`, failed: () => `${force.name || 'The wheel'} did not answer${force.why ? ' (' + force.why + ')' : ''}. Unplug it and plug it back in, close other games, then connect again, or use the wheel helper below.`, nohelper: () => 'The wheel helper is not running. Download it, open it and leave its window open, then press Connect through the helper. If the browser asks to reach apps on this device, allow it.', refused: () => `The helper is running, but: ${force.why || 'the wheel did not answer.'}` };
const forceNote = () => { $('force-note').textContent = force.possible || force.state !== 'none' ? FORCES[force.state]() : 'This browser cannot send force feedback by itself. Use the wheel helper below, or open the game in Chrome or Edge.'; $('force-on').textContent = force.state === 'on' ? 'Disconnect force feedback' : 'Connect force feedback'; };
const turned = () => { wheel.scan(input.all()); wheel.sense(performance.now()); return wheel.angle; };
async function testForce() {
  $('force-note').textContent = 'Let go of the wheel. It will nudge to one side.'; const m = await force.test(turned); forceNote(); if (m === null) return; if (Math.abs(m) > 3) { set.wheelFlip = force.flip < 0 ? 'on' : 'off'; save(); $('s-wheelFlip').value = set.wheelFlip; } $('force-note').textContent = Math.abs(m) > 3 ? 'It works. The game has checked which way your wheel pushes.' : 'The game did not see the wheel move by itself. Let go of it and test again. It also checks the direction when you start driving.';
}
const surely = () => (force.name || 'yes') + ' 2'; // the 2: checked with the newer way of sending forces, which is quicker than the one before
force.onChange = () => { forceNote(); guard.fresh(); if (force.state === 'on') suit(); else if (playing && set.wheelVia === 'helper' && set.wheelKnown) tip('Force feedback lost. Trying again.'); if (set.wheelSure === surely()) { guard.left = 0; guard.known = true; feel.lag = guard.lag = set.wheelLag ?? .05; } if (force.state === 'on') lockWheel(); else wheel.span = null; }; // checked once, a wheel is not checked at every start
// A direct-drive base gets the settings that suit it once, where the player has not chosen any.
const base = () => force.name || wheel.main?.id || '', DD = /simagic|\balpha\b|moza|simucube|asetek|\bdd\b|podium|vrs|cammus/i;
function suit(all) {
  if (!all && (set.wheelDirect === base() || !DD.test(base()) && !simagic(wheel.main))) return; set.wheelDirect = base(); const was = { wheelMin: [.04], wheelSmooth: [.1, .15] }; for (const [k, v] of Object.entries(DIRECT)) if (all || was[k]?.includes(set[k])) set[k] = v; save(); drawSettings();
}
// The helper may be opened after the game, or closed and opened again. Once it has worked on this computer the game looks for it by itself, less and less often.
let again = 0, pause = 1000; setInterval(async () => {
  if (set.wheelVia !== 'helper' || !set.wheelKnown || force.drive || force.calling || document.hidden || performance.now() < again) return; const was = force.state, why = force.why, ok = await force.helper(undefined, 8000); pause = ok ? 1000 : Math.min(10000, pause * 1.6); again = performance.now() + pause;
  if (ok) { if (playing) tip('Force feedback is back.'); } else if (was !== force.state || why !== force.why) forceNote();
}, 500);
async function connectHelper() { $('force-note').textContent = 'Looking for the wheel helper. If the browser asks to reach apps on this device, allow it.'; while (force.calling) await new Promise(r => setTimeout(r, 100)); const ok = !!force.drive && set.wheelVia === 'helper' || await force.helper(); forceNote(); if (ok) { set.wheelVia = 'helper'; set.wheelKnown = true; save(); wheel.span = null; await testForce(); } }
async function connectForce() { set.wheelVia = 'browser'; save(); const ok = await force.choose().catch(e => { force.state = 'failed'; force.why = e.message; return false; }); forceNote(); if (ok) { await lockWheel(); await testForce(); } }
$('force-on').onclick = async () => { if (force.state === 'on') { await force.drop(); set.wheelVia = 'browser'; save(); wheel.span = null; forceNote(); } else if (force.possible) await connectForce(); else await connectHelper(); };
$('force-test').onclick = () => force.state === 'on' ? testForce() : set.wheelVia === 'helper' || !force.possible ? connectHelper() : connectForce(); // not connected yet: connecting ends with the test
$('force-helper').onclick = () => connectHelper(); forceNote(); if (set.wheelVia === 'helper') force.helper().then(ok => { if (ok) { set.wheelKnown = true; save(); } forceNote(); }); else force.again();
$('wheel-match').onclick = () => { const q = wheel.quarter(); if (wheel.span) { $('wheel-note').textContent = 'The game already sets how far your wheel turns, so they match.'; return; } if (!wheel.main || !q) { $('wheel-note').textContent = 'Hold your wheel exactly a quarter turn to the right, then press this button again.'; return; } set.wheelSpan = q; save(); drawSettings(); $('wheel-note').textContent = `Matched. Your wheel turns ${q} degrees in all.`; };
// The forces run on a clock of their own, much faster than the picture, and the car with them (see pump). Nothing pushes in the menu, or when the window is left.
const steering = () => playing && !document.hidden && input.hands === 'wheel', wants = k => set[k]; let felt = performance.now(), pushed = 0;
function flipped() { force.flip = -force.flip; set.wheelFlip = force.flip < 0 ? 'on' : 'off'; save(); if ($('s-wheelFlip')) $('s-wheelFlip').value = set.wheelFlip; tip('Force feedback was pushing the wrong way. Fixed.'); }
function press() {
  const now = performance.now(), gap = (now - felt) / 1000, dt = Math.min(.03, gap); if (gap < .001) return; felt = now; const steps = feel.batch.splice(0); if (!force.drive || force.testing) return;
  if (!steering()) { drove = false; feel.calm(); force.lit = 0; force.push(0, now); return; }
  const checking = guard.left > 0, check = set.wheelNm > 0 ? guard.update(dt, wheel.speed, set.wheelMost, flipped, gap, pushed, wheel.angle, feel.end = (wheel.span ?? set.wheelSpan) / 2) : null;
  if (checking && !guard.left) { if (guard.sure) { set.wheelSure = surely(); set.wheelLag = feel.lag = guard.lag; save(); } else feel.rim.trust = .6; } // not certain which way it pushes: strength comes in slowly, so there is time to feel it
  if (check !== null) { feel.calm(); feel.lag = guard.lag; force.push(check, now); return; }
  force.lit = set.wheelLights === 'on' ? Math.max(0, Math.min(1, (car.rpm / car.spec.redline - .6) / .34)) : 0;
  tally(now, gap); if (!force.drive.play) { pushed = feel.send(dt, car, wheel, wants, gap); force.push(pushed, now); return; }
  // On a thread of its own: it gets what the car did, step by step, and does the rest itself.
  feel.stutter(dt, gap); const b = wheel.map().steer, unit = b?.kind === 'axis' && b.dev === wheel.main?.id && !b.rest ? (wheel.span ?? set.wheelSpan) / 2 / 32767 * Math.sign(b.full) : 0, seen = force.drive.seen; if (seen?.nm !== undefined) { feel.nm = seen.nm; pushed = seen.nm; }
  force.play({ play: steps, o: { ...feel.hold(car, wants), late: feel.lag + (seen?.wait ?? .006) }, angle: wheel.angle, speed: wheel.speed, unit, most: set.wheelMost, calm: feel.rim.soft === 0, trust: feel.rim.trust < .7 ? feel.rim.trust : 0 }); if (feel.rim.soft === 0) feel.rim.soft = 1; feel.rim.trust = 1;
}
setInterval(() => { if (force.drive && !force.testing || steering()) turned(); if (steering()) { input.state.steer = wheel.steer(); pump(performance.now()); } press(); }, 4);
document.addEventListener('visibilitychange', () => { if (document.hidden) force.letGo(); });
addEventListener('pagehide', () => { force.drop(); });
// The page in the menu, while it is open: what the wheel and pedals are doing, and waiting for one to be chosen.
let wheelAt = 0, wheelWas;
// What the forces have been doing: the numbers that help to set them.
let topNm = 0; const FACTS = { nm: 'Strongest force on the last drive', clip: 'Time spent at the limit', late: 'Delay measured', rate: 'Forces sent' };
function showForce() {
  const on = force.state === 'on', seen = force.drive?.seen, text = on && topNm ? { nm: topNm.toFixed(1) + ' N·m of ' + set.wheelNm, clip: Math.round(atTop * 100) + '%' + (atTop > .05 ? ' (lower Tire force, or raise the strongest force)' : ''), late: set.wheelSure ? Math.round((set.wheelLag ?? .05) * 1000) + ' ms' : 'not yet: drive a few meters', rate: Math.round(seenRate) + ' a second' + (seen?.local ? ', steadied by the helper’s own reading of the wheel' : '') + (seen?.took ? `, ${seen.took.toFixed(1)} ms each` : '') } : null;
  $('force-facts').hidden = !text; $('sim-setup').hidden = !simagic(wheel.main) && !/simagic|\balpha\b/i.test(force.name || ''); if (!text) return; const html = Object.entries(FACTS).map(([k, t]) => `<div><dt>${t}</dt><dd>${text[k]}</dd></div>`).join(''); if ($('force-facts').innerHTML !== html) $('force-facts').innerHTML = html;
}
let atTop = 0, seenRate = 0, drove = false;
function tally(now, dt) { if (!drove) { drove = true; topNm = atTop = 0; } topNm = Math.max(topNm, Math.abs(feel.nm ?? 0)); const c = force.drive.seen?.clipped ?? feel.clipped; atTop += (c - atTop) * Math.min(1, dt / 20); const n = force.drive.seen?.rate ?? 1 / Math.max(.001, dt); seenRate += (n - seenRate) * .02; }
function showWheel(now) {
  if (menu.tab !== 'controls' || menu.paper !== 'wheel') { stopAsking(); return; }
  if (wheel.asking) { const { name } = wheel.asking, b = wheel.watch(input.all()); if (b) { $('wheel-note').textContent = 'Set.'; assign(name, b); } }
  if (now - wheelAt < 40) return; wheelAt = now; showForce(); const id = wheel.list.map(p => p.id).join(); if (id !== wheelWas) { wheelWas = id; drawWheel(); $('wheel-name').textContent = wheel.main ? wheel.name + ' is connected.' : 'No wheel found yet. Plug it in, then turn it or press one of its buttons. If it still does not show up, set the steering below by hand.'; }
  if (!$('wheel-live').firstChild) $('wheel-live').innerHTML = [['steer', 'Steering'], ['throttle', 'Gas'], ['brake', 'Brake'], ['foot', 'Clutch'], ['handbrake', 'Handbrake']].map(([k, t]) => `<div><span>${t}</span><i><b data-live="${k}"></b></i><em></em></div>`).join('');
  for (const e of $('wheel-live').querySelectorAll('b')) { const k = e.dataset.live, v = wheel.main ? wheel.live[k] ?? 0 : 0; e.style.left = k === 'steer' ? 50 + Math.min(0, v) * 50 + '%' : 0; e.style.width = Math.abs(v) * (k === 'steer' ? 50 : 100) + '%'; e.parentNode.nextElementSibling.textContent = k === 'steer' ? Math.round(wheel.main ? wheel.angle : 0) + '°' : Math.round(v * 100) + '%'; }
}
// What belongs to the car stands in the Garage; cameras and the world have tabs of their own; the rest is in Settings.
const CAR_FIELDS = [
  ['Handling'], ['realism', 'Realism', 0, 1, .05], ['grip', 'Grip', .6, 1.6, .05], ['drift', 'Drift help', 0, 1.3, .05], ['snap', 'Drift snap-back (0 is off)', 0, 1, .05], ['steering', 'Steering speed', .5, 2, .05], ['stiffness', 'Suspension stiffness', .6, 2, .05], ['power', 'Power', .5, 2, .05],
];
const AUDIO = [
  ['Overall'], ['volume', 'Volume', 0, 1, .05],
  ['Your car'], ['tone', 'Engine tone (deep to sharp)', -1, 1, .1], ['crackle', 'Exhaust pops and bangs, seconds', .5, 12, .5], ['bangs', 'Exhaust aggressiveness', 0, 2, .1],
  ['Other players'], ['crewCars', 'Their cars', 0, 3, .1], ['voices', 'Their voices', 0, 2, .1], ['theirMusic', 'Their music', 0, 2, .1],
  ['Music'], ['musicVolume', 'Music volume, separate from Overall', 0, 3, .1], ['speakers', 'Car speaker sound (0 is clean)', 0, 1, .05], ['bass', 'Bass', -10, 10, 1], ['mids', 'Middle', -10, 10, 1], ['treble', 'Treble', -10, 10, 1], ['sub', 'Subwoofer', -10, 10, 1], ['balance', 'Balance, left to right', -1, 1, .1], ['speedLoud', 'Louder with speed', 0, 1, .1],
  ['World'], ['trafficSound', 'Traffic', 0, 2, .1], ['rainSound', 'Rain', 0, 2, .05], ['canyonEcho', 'Canyon echo', 0, 2, .05],
];
const SOUND_SET = AUDIO.filter(f => f[1]).map(f => f[0]);
const CAR_SET = ['manual', 'lights', 'wipers', 'mirrors', ...CAR_FIELDS.filter(f => f[1]).map(f => f[0])];
const CAMERA = [
  ['Chase view'], ['distance', 'Distance', 3.5, 12, .1], ['height', 'Height', 1.2, 6, .1], ['chaseFov', 'Field of view', 40, 90, 1], ['follow', 'Follow speed', 2, 14, .5],
  ['First-person view'], ['seatHeight', 'Seat height', -.12, .15, .01], ['seatBack', 'Seat back', -.2, .25, .01], ['cockpitFov', 'Field of view', 45, 100, 1],
  ['All views'], ['shake', 'Camera shake', 0, 2, .1],
];
const CAMERA_SET = CAMERA.filter(f => f[1]).map(f => f[0]), WORLD_SET = ['hour', 'minutes', 'weather', 'traffic'];
const FIELDS = [
  ['Controller'], ['deadzone', 'Stick dead zone', 0, .35, .01], ['curve', 'Steering softness', 1, 3, .1], ['rumble', 'Rumble', 0, 1, .1],
  ['Picture'], ['brightness', 'Brightness', .5, 1.6, .05], ['blur', 'Motion blur', 0, 1, .1], ['smoke', 'Tire smoke', 0, 2, .1],
];
// The time of day as on a wall clock: hour, minutes, and AM or PM.
const timeParts = h => { const m = Math.round((h % 24 + 24) % 24 * 60) % 1440, q = Math.floor(m / 60); return [q % 12 || 12, m % 60, q < 12 ? 'AM' : 'PM']; };
const timeFrom = (h, m, half) => h % 12 + (half === 'PM' ? 12 : 0) + m / 60;
function showTime() { const [h, m, half] = timeParts(party.guest ? weather.hour : set.hour); $('t-hour').value = h; $('t-min').value = m; $('t-half').value = half; }
const timeRow = () => { const opt = (n, from, pad) => Array.from({ length: n }, (_, i) => `<option value="${i + from}">${String(i + from).padStart(pad, '0')}</option>`).join(''); return `<fieldset id="time"><legend>Time of day</legend><select id="t-hour" aria-label="Hour">${opt(12, 1, 1)}</select><b>:</b><select id="t-min" aria-label="Minutes">${opt(60, 0, 2)}</select><select id="t-half" aria-label="AM or PM"><option>AM</option><option>PM</option></select></fieldset>`; };
function drawSettings() {
  const pick = (id, label, opts) => `<label>${label}<select id="s-${id}">${opts.map(([v, t]) => `<option value="${v}"${String(set[id]) === v ? ' selected' : ''}>${t}</option>`).join('')}</select></label>`;
  const slides = list => list.map(([id, label, min, max, step]) => label ? `<label>${label}<input type="range" id="s-${id}" min="${min}" max="${max}" step="${step}" value="${set[id]}"><output>${set[id]}</output></label>` : `<h2>${id}</h2>`).join('');
  $('settings').innerHTML = pick('quality', 'Graphics', ['low', 'medium', 'high', 'ultra'].map(q => [q, q[0].toUpperCase() + q.slice(1)])) + pick('minimap', 'Mini map', [['on', 'On'], ['off', 'Off']]) + pick('mapCorner', 'Mini map corner', [['bottom', 'Bottom left'], ['top', 'Top right, friends bottom left']]) + slides(FIELDS) + '<button id="defaults">Reset settings</button>';
  $('camera-set').innerHTML = slides(CAMERA) + '<button id="camera-defaults">Reset camera</button>';
  $('world-set').innerHTML = timeRow() + pick('minutes', 'A full day lasts', [['0', 'Time stands still'], ['24', '24 minutes'], ['48', '48 minutes'], ['96', '96 minutes'], ['1440', '24 hours']]) + pick('weather', 'Weather', WEATHERS) + slides([['traffic', 'Traffic (0 is an empty road)', 0, 2, .1]]) + '<button id="world-defaults">Reset world</button>';
  $('audio').innerHTML = slides(AUDIO); const yes = [['off', 'No'], ['on', 'Yes']];
  $('wheel-set').innerHTML = pick('rimless', 'Hide the steering wheel and move the view in', yes) + pick('wheelFlip', 'Turn all forces the other way', yes) + pick('wheelLights', 'Shift lights on the wheel', yes) + pick('gateClutch', 'H-shifter needs the clutch', yes) + pick('wheelDonuts', 'Easy donuts (the game steers into them for you)', yes) + slides(WHEEL_FIELDS) + '<button id="wheel-defaults">Reset wheel sliders</button>'; if (wheel.span) $('s-wheelSpan').disabled = true;
  $('tuning').innerHTML = '<h2>Equipment</h2>' + pick('manual', 'Gearbox', [['false', 'Automatic'], ['true', 'Manual']]) + pick('lights', 'Headlights', [['auto', 'Automatic'], ['on', 'On'], ['off', 'Off']]) + pick('wipers', 'Wipers', WIPERS) + pick('mirrors', 'Mirrors', [['on', 'Working'], ['off', 'Plain (faster)']]) + slides(CAR_FIELDS) + '<button id="stock">Reset car settings</button>'; lockSettings();
}
// In a friend's room these four belong to the host.
function lockSettings() {
  const shared = party.guest; for (const el of $('time').querySelectorAll('select')) el.disabled = shared; showTime(); for (const id of ['weather', 'minutes', 'traffic']) { const el = $('s-' + id); if (!el) continue; el.disabled = shared; if (shared) { const v = { weather: weather.choice, minutes: weather.minutes, traffic: traffic.amount }[id]; el.value = v; if (el.nextElementSibling) el.nextElementSibling.value = Math.round(v * 10) / 10; } }
  $('world-defaults').disabled = shared; $('world-set').querySelector('.note')?.remove(); if (shared) $('world-set').insertAdjacentHTML('afterbegin', '<p class="note">The host sets the weather, time and traffic for the whole room.</p>');
}
const corner = () => $('hud').classList.toggle('swap', set.mapCorner === 'top'); corner(); // the mini map and the list of friends trade places
$('settings').oninput = $('camera-set').oninput = $('world-set').oninput = $('tuning').oninput = $('audio').oninput = $('wheel-set').oninput = e => {
  const id = e.target.id.slice(2);
  if (e.target.id.startsWith('t-')) weather.hour = set.hour = timeFrom(+$('t-hour').value, +$('t-min').value, $('t-half').value);
  else if (id === 'manual') car.manual = set.manual = e.target.value === 'true';
  else if (id === 'quality') { set.quality = e.target.value; resize(); }
  else if (id === 'weather') { set.weather = e.target.value; weather.choose(set.weather); }
  else if (id === 'minutes') weather.minutes = set.minutes = +e.target.value;
  else if (id === 'minimap') set.minimap = e.target.value;
  else if (id === 'mapCorner') { set.mapCorner = e.target.value; corner(); }
  else if (['wheelFlip', 'wheelLights', 'wheelDonuts', 'gateClutch', 'rimless'].includes(id)) { set[id] = e.target.value; force.flip = set.wheelFlip === 'on' ? -1 : 1; if (id === 'wheelFlip') guard.left = 0; }
  else if (id === 'lights') set.lights = e.target.value;
  else if (id === 'wipers') wipers.mode = set.wipers = e.target.value;
  else if (id === 'mirrors') { set.mirrors = e.target.value; cabin.on = set.mirrors !== 'off'; }
  else { set[id] = +e.target.value; if (id === 'traffic') traffic.amount = set.traffic; e.target.nextElementSibling.value = set[id]; if (TUNING.includes(id)) keep(set, car.spec.id); if (CAR_SET.includes(id)) drawFigures(); }
  party.hasty = true; save();
};
$('settings').onclick = e => { if (e.target.id !== 'defaults') return; Object.assign(set, DEFAULTS, Object.fromEntries(['car', 'map', 'spot', 'view', 'name', 'binds', 'wheelVia', 'rimless', 'wheelSure', 'wheelLag', 'wheelQuiet', 'wheelKnown', 'wheelDirect', ...CAR_SET, ...SOUND_SET, ...CAMERA_SET, ...WORLD_SET, ...Object.keys(WHEEL_DEFAULTS)].map(k => [k, set[k]]))); party.options(); save(); drawSettings(); resize(); corner(); $('defaults').focus(); };
$('camera-set').onclick = e => { if (e.target.id !== 'camera-defaults') return; for (const k of CAMERA_SET) set[k] = DEFAULTS[k]; save(); drawSettings(); $('camera-defaults').focus(); };
$('world-set').onclick = e => { if (e.target.id !== 'world-defaults' || party.guest) return; for (const k of WORLD_SET) set[k] = DEFAULTS[k]; traffic.amount = set.traffic; weather.hour = set.hour; weather.minutes = set.minutes; weather.choose(set.weather); party.hasty = true; save(); drawSettings(); $('world-defaults').focus(); };
$('tuning').onclick = e => { if (e.target.id !== 'stock') return; for (const k of CAR_SET) set[k] = DEFAULTS[k]; keep(set, car.spec.id); car.manual = set.manual; wipers.mode = set.wipers; cabin.on = true; save(); drawSettings(); drawCard(); $('stock').focus(); };
$('wheel-set').onclick = e => { if (e.target.id !== 'wheel-defaults') return; for (const [k] of WHEEL_FIELDS.filter(f => f[1])) set[k] = DEFAULTS[k]; save(); lockWheel(); drawSettings(); $('wheel-defaults').focus(); };
$('wheel-set').onchange = e => { if (e.target.id === 's-wheelLock') lockWheel(); };
$('tuning').onchange = () => drawCard();
// A name that has its own garage on this computer gets it back.
$('player').addEventListener('change', () => { const found = changeOwner(set, set.name); if (found) { paints = colors(); setCar(car.spec.id); drawCard(); tip(`${set.name || 'Driver'}’s garage`); } save(); });
$('quiet').onclick = () => { for (const k of SOUND_SET) set[k] = DEFAULTS[k]; music.setVolume(1); $('song-volume').value = 100; $('song-volume').nextElementSibling.value = '100%'; save(); drawSettings(); };

let tipTimer, opened = true; const menu = new Menu(() => play(true)), show = new Showcase(canvas, input), facing = () => { const f = new T.Vector3(0, 0, -1).applyQuaternion(car.quat); return Math.atan2(-f.x, -f.z); }; menu.centre = () => show.reset(facing()); menu.centre();
addEventListener('keydown', e => { if (playing || e.repeat || input.capture || e.ctrlKey || e.metaKey || e.target.matches?.('input:not([type=range],[type=checkbox]),select')) return; if (e.code === 'KeyH') menu.hide(!menu.clear); else if (e.code === 'KeyR') menu.centre(); });
function tip(text, ms = 2200) { $('tip').textContent = text; $('tip').style.opacity = 1; clearTimeout(tipTimer); tipTimer = setTimeout(() => { $('tip').style.opacity = 0; }, ms); }
function play(on) {
  playing = input.live = on; if (on && input.capture) { input.capture = null; $('bind-note').textContent = ''; drawBinds(); } $('menu').hidden = on; $('hud').hidden = !on; opened = !on; show.open = !on; input.mouse.x = input.mouse.y = 0; menu.hide(false); if (!on) menu.centre();
  if (on) { sound.start(car.spec, set.volume); music.connect(sound); music.hold(false); document.activeElement?.blur(); tip(input.padName ? 'Menu button to pause' : `${['throttle', 'left', 'brake', 'right'].map(a => label({ ...input.layout, keys: { [a]: (input.layout.keys[a] ?? []).slice(0, 1) } }, 'keys', a)).join(' ')} to drive, ${label(input.layout, 'keys', 'handbrake')} for handbrake, Esc for menu`, 5000); }
  else { if (!party.active) { music.hold(true); sound.pause(); } else autopilot.begin(car); canvas.style.cursor = ''; if (!party.guest) set.hour = Math.round(weather.hour * 60) / 60 % 24; save(); drawSettings(); $('drive').firstChild.textContent = 'Keep driving'; menu.show('home', false); $('drive').focus({ focusVisible: true }); }
}
$('drive').onclick = () => play(true); $('back-home').onclick = () => { ACTIONS.home(); play(true); };
// A shared game does not stop while someone is in the menu, or while their window is hidden: a worker's clock keeps ticking then.
const ears = canyon && new Ears(world), HERE = canyon ? 'canyon' : 'highway', side = () => world.home ? 'south' : 'north';
// Another map is another page load, so only one is ever in memory. A room is joined again on the other side.
function travel(map, spot, room) {
  if (!party.guest) set.hour = Math.round(weather.hour * 60) / 60 % 24; set.map = map; set.spot = spot; save(); try { if (room) sessionStorage.setItem('for-a-ride-room', room); } catch { /* then they join by hand */ }
  history.replaceState?.(null, '', room ? '?room=' + room : location.pathname); $('map-note').textContent = 'Loading the map'; tip('Loading the map', 9000); location.reload();
}
function drawMaps() {
  for (const b of $('maps').querySelectorAll('[data-map]')) b.setAttribute('aria-pressed', b.dataset.map === HERE && (b.dataset.spot === undefined || +b.dataset.spot === world.home));
  $('where').textContent = canyon ? '26 miles of coast, canyons and mountain roads' : '33 miles of city, mountains and tunnels'; $('back-name').textContent = canyon ? 'Gas station' : 'Rest area'; $('back-note').textContent = canyon ? `Start again from the ${side()} one` : 'Start again from the car park';
}
$('maps').onclick = e => {
  const b = e.target.closest('[data-map]'); if (!b) return; const { map, spot } = b.dataset, to = spot === undefined ? canyon ? world.home : set.spot : +spot;
  if (map !== HERE) { if (party.guest) $('map-note').textContent = 'The host picks the map for the whole room.'; else if (party.active) party.move(map, to); else travel(map, to); return; }
  if (canyon) world.home = set.spot = to; save(); drawMaps(); if (spot !== undefined) ACTIONS.home(); play(true);
}; drawMaps();
const party = new Party({ warm, travel, car, world, traffic, weather, sound, music, scene, stage, set, save, tip, play, locked: () => lockSettings(), fresh: () => { rig.fresh = true; }, together(on) { if (on) { music.connect(sound); if (!playing) autopilot.begin(car); } else if (!playing) { music.hold(true); sound.pause(); } else music.hold(false); } });
let hidden; document.addEventListener('visibilitychange', () => { hidden?.terminate(); hidden = null; if (document.hidden && party.active) try { hidden = new Worker(URL.createObjectURL(new Blob(['setInterval(() => postMessage(0), 25)']))); hidden.onmessage = () => { if (document.hidden) advance(performance.now()); }; } catch { /* not allowed here */ } });
// The game goes quiet as soon as another tab or program is in front, and comes back with it. Friends' voices stay on, so a call goes on.
function leave() {
  const now = document.hidden || !document.hasFocus(); if (now === away) return; away = now; sound.hush(away); party.voice?.leave(away); const say = () => music.level(muted || away ? 0 : 1, set.musicVolume); say(); setTimeout(say, 120); // the video player drops what it is told too quickly
}
for (const e of ['focus', 'blur']) addEventListener(e, () => setTimeout(leave)); document.addEventListener('visibilitychange', leave);
drawSettings(); if (/[?&]room=/.test(location.search)) { menu.show('friends', false); $('code').value = cleanCode(location.href); }
input.onBlur = () => { // a click on the video takes the keyboard away for a moment; take it back instead of pausing
  if (playing) setTimeout(() => { if (document.activeElement?.id === 'tube') setTimeout(() => { document.activeElement?.blur(); window.focus(); }, 250); else if (!document.hasFocus()) play(false); }); };
// The dash screen, worked with the mouse from the driver's seat.
// The dash has the music sliders too; both change the same settings.
const KNOBS = ['musicVolume', 'bass', 'mids', 'treble', 'sub', 'balance', 'speakers', 'speedLoud'];
dash.knobs = { list: KNOBS.map(k => AUDIO.find(f => f[0] === k)), get: id => set[id], base: id => DEFAULTS[id], set(id, v) { if (set[id] === v) return; set[id] = v; save(); const e = $('s-' + id); if (e) { e.value = v; e.nextElementSibling.value = v; } } }; addEventListener('pointerup', () => { dash.grip = null; });
const seated = () => playing && rig.name === 'cockpit';
input.onPress = e => { const p = seated() && e.button === 0 && dash.under(e, camera); if (!p) return false; dash.press(p); return true; };
input.onHover = e => { canvas.style.cursor = seated() && dash.point(dash.under(e, camera)) ? 'pointer' : ''; };
canvas.addEventListener('wheel', e => { if (seated() && dash.under(e, camera)) { e.preventDefault(); dash.wheel(e.deltaY); } }, { passive: false });

// Music in the menu: adding songs and links needs a file picker and a keyboard.
let shown = -1;
function drawSongs() {
  if (shown === music.version) return; shown = music.version; const rows = (kind, list) => list.map((s, i) => `<li><span></span><button data-kind="${kind}" data-i="${i}">Remove</button></li>`).join('');
  $('songs').innerHTML = rows('mine', music.mine); $('links').innerHTML = rows('youtube', music.links); [...music.mine, ...music.links.map(l => music.label(l))].forEach((s, i) => { $('music').querySelectorAll('li span')[i].textContent = s.title + (s.artist ? ', ' + s.artist : ''); });
  $('song-volume').value = Math.round(music.volume * 100); $('song-volume').nextElementSibling.value = Math.round(music.volume * 100) + '%';
  $('tube-note').textContent = music.tube.blocked ? 'YouTube is blocked on this copy of the game. Links you add are kept, and play on the game’s own website.' : '';
}
async function addSongs(files) { const n = await music.addFiles(files); $('song-note').textContent = n ? `Added ${n} ${n === 1 ? 'song' : 'songs'}. ${music.note}` : 'No music files found in that selection.'; if (n && !music.playing) { music.tab = 'mine'; dash.page = 'music'; } }
$('add-songs').onclick = () => $('song-files').click(); $('song-files').onchange = e => { addSongs([...e.target.files]); e.target.value = ''; };
addEventListener('dragover', e => e.preventDefault()); addEventListener('drop', e => { e.preventDefault(); if (e.dataTransfer.files.length) addSongs([...e.dataTransfer.files]); });
$('link-form').onsubmit = e => { e.preventDefault(); const ok = music.addLink($('link').value); $('link-note').textContent = ok ? 'Added. Pick it on the YouTube page of the car’s screen.' : 'That does not look like a YouTube link.'; if (ok) { $('link').value = ''; music.tab = 'youtube'; music.open = -1; dash.page = 'music'; } };
$('song-volume').oninput = e => { music.setVolume(+e.target.value / 100); $('song-volume').nextElementSibling.value = Math.round(music.volume * 100) + '%'; };
$('music').onclick = e => { const b = e.target.closest('[data-kind]'); if (b) music.remove(b.dataset.kind, +b.dataset.i); };
dash.onAdd = tab => { play(false); menu.show('music', false); const to = $(tab === 'youtube' ? 'link' : 'add-songs'); to.scrollIntoView({ block: 'center' }); to.focus(); };

const seat = new T.Vector3();
const maps = new Maps(world, $('minimap'), $('bigmap').firstElementChild, (x, z) => canyon ? world.urban(x, z) : stage.highway.urban(x, z)), heading = f => Math.atan2(-f.x, -f.z);
{ // the big map with a mouse: the wheel zooms where it points, dragging moves the map
  const big = $('bigmap').firstElementChild; big.addEventListener('wheel', e => { e.preventDefault(); const r = big.getBoundingClientRect(); maps.closer(-Math.sign(e.deltaY) * .5, { x: (e.clientX - r.left) / r.width, y: (e.clientY - r.top) / r.height }); }, { passive: false });
  big.addEventListener('pointerdown', e => big.setPointerCapture(e.pointerId)); big.addEventListener('pointermove', e => { if (big.hasPointerCapture(e.pointerId)) maps.drag(e.movementX, e.movementY); });
}
const mine = () => { const p = model.group.position, f = _f.set(0, 0, -1).applyQuaternion(model.group.quaternion); return { x: p.x, z: p.z, yaw: heading(f), look: heading(camera.getWorldDirection(_f)), speed: Math.abs(car.speed) }; }, theirs = () => [...party.crew.values()].filter(f => f.car.heard && f.car.quiet < 6).map(f => ({ x: f.car.pos.x, z: f.car.pos.z, yaw: heading(f.car.fwd), name: f.name, color: css(f.want?.paint ?? 0x2f9bff) }));
const ACTIONS = {
  map: () => { maps.open = !maps.open; Object.assign(maps.view, { zoom: 1, want: 1, own: false }); $('map-hint').textContent = (input.padName ? 'Right stick up and down to zoom, ' : 'Mouse wheel or + and − to zoom, drag to move, ') + [label(input.layout, 'keys', 'map'), input.padName && label(input.layout, 'pad', 'map')].filter(Boolean).join(' or ') + ' to close'; }, minimap: () => { set.minimap = set.minimap === 'off' ? 'on' : 'off'; save(); drawSettings(); tip(set.minimap === 'off' ? 'Mini map off' : 'Mini map on'); },
  menu: () => { if (playing && maps.open) maps.open = false; else play(!playing); }, camera: () => { rig.next(); set.view = rig.view; save(); }, home: () => { party.home(); feel.calm(); car.fuel = 1; traffic.clear(car.pos.x, car.pos.z, 22); effects.resetCones(); rig.fresh = true; tip(canyon ? `At the ${world.home ? 'south' : 'north'} station` : 'Back at the start'); }, reset: () => { car.reset(); feel.calm(); traffic.clear(car.pos.x, car.pos.z, 22); effects.resetCones(); rig.fresh = true; },
  go: () => { if (!playing) play(true); }, up: () => { if (car.manual) car.shiftBy(1); }, down: () => { if (car.manual) car.shiftBy(-1); },
  gearbox: () => { car.manual = set.manual = !set.manual; if (!car.manual && car.gear < 0) car.gear = 1; save(); drawSettings(); tip(set.manual ? 'Manual gearbox' : 'Automatic gearbox'); },
  car: () => { const all = ranked(), next = all[(all.findIndex(q => q.c.id === (coming ?? car.spec.id)) + 1) % all.length].c; tip(next.name); setCar(next.id); }, mute: () => { muted = !muted; tip(muted ? 'Sound off' : 'Sound on'); },
  wipers: () => { const i = WIPERS.findIndex(w => w[0] === set.wipers); set.wipers = wipers.mode = WIPERS[(i + 1) % WIPERS.length][0]; save(); drawSettings(); tip('Wipers: ' + WIPERS.find(w => w[0] === set.wipers)[1].toLowerCase()); },
  window: () => { pane.press(); tip(pane.moving ? pane.way > 0 ? 'Window opening' : 'Window closing' : 'Window stopped'); },
  glance: () => { if (rig.name === 'cockpit') rig.glance = !rig.glance; else tip('Switch to the driver’s seat to see the dash'); },
  music: () => { music.toggle(); dash.page = 'music'; tip(music.playing ? `Playing ${music.now?.title ?? ''}` : 'Music paused'); }, track: () => { music.go(1); tip(music.now?.title ?? ''); }, trackBack: () => { music.go(-1); tip(music.now?.title ?? ''); },
  ...Object.fromEntries([1, 2, 3, 4, 5].map(n => ['channel' + n, () => { if (party.active) party.tune(n); }])),
};

// From the driver's seat the cabin covers a good part of the world. Its dark parts are put down first, in plain black, so that nothing behind them has to be
// worked out; the real cabin is drawn over them straight after.
const MASK = new T.MeshBasicMaterial({ color: 0x050505, side: T.DoubleSide, fog: false }), masked = [];
function hollow(run) {
  model.group.traverseVisible(o => { const m = o.material; if (o.isMesh && m.isMeshStandardMaterial && !m.transparent && !m.alphaTest && !m.polygonOffset && !m.userData.moves && !m.userData.outside && m.side === T.DoubleSide) masked.push(o, m); });
  for (let i = 0; i < masked.length; i += 2) { masked[i].material = MASK; masked[i].renderOrder -= 10; }
  try { run(); } finally { for (let i = 0; i < masked.length; i += 2) { masked[i].material = masked[i + 1]; masked[i].renderOrder += 10; } masked.length = 0; }
}
function draw(near, far) { camera.near = near; camera.far = far; camera.updateProjectionMatrix(); renderer.render(scene, camera); }
const gauge = new Gauge($('gauge'));
// Light hanging in the air towards the sun, strongest when it stands low; and the cars near enough to matter to the motion blur, which leaves them sharp, ours first.
const ray = new T.Color(), sunray = () => { const low = 1 - Math.min(1, Math.max(0, stage.sun.position.y) * 1.25); return ray.copy(stage.sunlight).multiplyScalar(stage.shafts * (.012 + .075 * low)); };
// In the air or on its side a car no longer stands on the ground below it, so its box goes by the car itself.
function aloft(box, at, quat, s, back = 0) { const u = new T.Vector3(0, 1, 0).applyQuaternion(quat), f = new T.Vector3(0, 0, -1).applyQuaternion(quat), h = s.cgHeight + .1, y = at.y - u.y * h, off = y - box.y; if (off < .12 && u.dot(box.up) > .995) return box; return Object.assign(box, { x: at.x - u.x * h - f.x * back, y: y - f.y * back, z: at.z - u.z * h - f.z * back, up: u, fwd: f, height: s.height + .5 }); }
function moving(friends, k) {
  const p = model.group.position, f = _f.set(0, 0, -1).applyQuaternion(model.group.quaternion), back = model.mid ?? 0, up = (x, z) => world.normal(x, z, new T.Vector3()), list = [{ x: p.x - f.x * back, y: world.sample(p.x, p.z).h, z: p.z - f.z * back, yaw: Math.atan2(-f.x, -f.z), length: car.spec.length, width: car.spec.width + .2, height: car.spec.height + .9, up: up(p.x, p.z) }]; aloft(list[0], p, model.group.quaternion, car.spec, back);
  for (const o of friends) { const c = o.car, g = o.model.group.position; if (!c.spec) continue; f.set(0, 0, -1).applyQuaternion(o.model.group.quaternion); list.push(aloft({ x: g.x, y: g.y - c.spec.cgHeight, z: g.z, yaw: Math.atan2(-f.x, -f.z), length: c.spec.length, width: c.spec.width + .2, height: c.spec.height + .9, up: up(g.x, g.z) }, g, o.model.group.quaternion, c.spec)); }
  const near = []; for (const c of traffic.list) { const d = (c.x - p.x) ** 2 + (c.z - p.z) ** 2; if (d < 14400) near.push([d, c]); } near.sort((a, b) => a[0] - b[0]);
  for (const [, c] of near.slice(0, 12 - list.length)) { const x = c.px + (c.x - c.px) * k, z = c.pz + (c.z - c.pz) * k; list.push({ x, y: world.sample(x, z).h, z, yaw: c.yaw, length: c.length, width: c.width + .2, height: (c.height ?? 1.9) + .3, up: up(x, z) }); } return list;
}
const _f = new T.Vector3(), _right = new T.Vector3();
let last = performance.now(), seenAt = last, bank = 0, lastV = 0, hudAt = 0, rumbleAt = 0, drawn = false;
// Moves the car, the traffic and the friends' cars on to this moment, in steps that are always the same length. With a steering wheel this also happens between pictures: the tyres then answer
// the wheel, and the wheel the tyres, some 240 times a second instead of once for every picture. It never goes back in time, whichever clock asks.
function pump(now, drive = input.state) {
  if (now <= last) return; bank += Math.min(.1, (now - last) / 1000); last = now; const felt_ = steering() && !!force.drive;
  while (bank >= STEP) { if (drawn) { car.hit = 0; car.hitAt = undefined; drawn = false; } car.step(drive); if (felt_) feel.road(STEP, car, wants); car.fuel = burn(car.fuel ?? 1, car, STEP); traffic.step(STEP, car, party.others); party.step(STEP); bank -= STEP; }
}
// Moves the world on to this moment, without drawing.
function advance(now) {
  const dt = Math.max(0, Math.min(.1, (now - seenAt) / 1000)); seenAt = now;
  input.inMenu = !playing; const state = input.update(dt, car.vel.length(), set);
  if (playing && maps.open) { const h = c => input.down.has(c), by = (h('Equal') || h('NumpadAdd') ? 1 : 0) - (h('Minus') || h('NumpadSubtract') ? 1 : 0) - input.look.y; if (by) maps.closer(by * 2.4 * dt); input.look.x = input.look.y = 0; }
  for (const e of input.events.splice(0)) if (playing || e === 'menu' || e === 'car') ACTIONS[e]?.();
  // A gear put in with the H-shifter means the driver wants to change gears by hand.
  if (playing && state.gate && state.gate !== wheel.gateWas && !car.manual) ACTIONS.gearbox(); wheel.gateWas = state.gate; car.rimTurn = playing && input.hands === 'wheel' ? Math.max(-set.wheelLock, Math.min(set.wheelLock, wheel.angle * 2)) * Math.PI / 360 : undefined;
  const rolling = playing || party.active, drive = playing ? state : rolling ? autopilot.drive(car, traffic, party.others, dt) : state;
  pane.update(dt, playing && input.pane); car.window = car.spec.netted ? .6 : pane.at; sound.winding = pane.moving;
  if (rolling) {
    pump(now, drive); traffic.tidy(); if (car.pos.y < 0 && world.sea?.(car.pos.x, car.pos.z)) { car.reset(); rig.fresh = true; tip('Out of the water'); } party.send(now, drive);
    const v = car.speed; car.accel = dt > 0 ? (car.accel ?? 0) * .9 + (v - lastV) / dt * .1 : 0; lastV = v; if (document.hidden) drawn = true;
  } else last = Math.max(last, now);
  { const hold = weather.minutes; if (!rolling) weather.minutes = 0; weather.step(dt); weather.minutes = hold; } // the menu only hurries the weather along, so a choice made there shows at once; the clock waits
  world.slick = weather.slick; traffic.pace = weather.pace; return { dt, rolling, drive };
}
function frame(now) {
  requestAnimationFrame(frame); const { dt, rolling, drive: state } = advance(now); if (rolling) press();
  // Draw between physics steps so motion is smooth at any refresh rate. With a steering wheel the car may already be a little ahead of this picture: then it is drawn that much further back.
  const k = rolling ? (bank - (last - now) / 1000) / STEP : 1;
  model.group.position.lerpVectors(car.prevPos, car.pos, k); model.group.quaternion.slerpQuaternions(car.prevQuat, car.quat, k);
  const braking = rolling && (car.gear < 0 ? state.throttle : state.brake) > .05; model.update(car, braking, k, dt); model.setInside(playing && rig.name === 'cockpit'); if (model.steering) model.steering.visible = !(playing && rig.name === 'cockpit' && set.rimless === 'on');

  others.lamps.value = stage.beams ?? 0; others.eye.copy(camera.position); stage.light(weather, dt, set.lights, model.group, car, camera.position);
  const friends = party.place(k, dt, camera); others.update(traffic, k, rolling ? dt : 0, friends);

  underglow([model, ...friends.map(f => f.model)], camera.position, stage.dark, stage.covered);

  effects.flames.update(dt, [{ car, group: model.group }, ...friends.map(f => ({ car: f.car, group: f.model.group }))], stage.dark);
  if (rolling) {
    const struck = effects.update(dt, car, weather.wet * (1 - stage.covered), traffic.list, friends), seat = playing && rig.name === 'cockpit';
    drawn = true; if (car.hit > 1) { sound.hit(car.hit); rig.shake = Math.min(1.5, car.hit / 6); input.rumble(car.hit / 10 * set.rumble, .5 * set.rumble, 180); } else if (struck) sound.hit(Math.min(4, struck * .25));
    if (now - rumbleAt > 60 && set.rumble) {
      rumbleAt = now; const rough = car.wheels.some(w => w.grounded && !w.paved) ? Math.min(.35, car.vel.length() * .02) : 0;
      if (rough + car.slideSound > .1) input.rumble(rough * set.rumble, (car.slideSound * .35 + rough) * set.rumble);
    }
    if (sound.toneTaste !== set.tone) sound.setTone(set.tone); sound.crackle = set.crackle; sound.hard = set.bangs; sound.update(car, seat, muted || away ? 0 : set.volume, stage.covered); sound.traffic(traffic, camera, dt, stage.covered, seat, friends.map(f => f.sound), set.trafficSound);
    sound.town(canyon ? world.urban(car.pos.x, car.pos.z) * .8 : 1 - Math.min(1, Math.max(0, (Math.hypot(car.pos.x - world.pad.x, car.pos.z - world.pad.z) - 110) / 420)), stage.covered, seat); sound.rainLevel = set.rainSound; if (ears) { sound.echoes = set.canyonEcho; sound.canyon(ears.look(car.pos), _right.setFromMatrixColumn(camera.matrixWorld, 0), dt, stage.covered, seat, car.window ?? 0); } sound.weather(weather.now, weather.wet, car.vel.length(), stage.covered, seat, weather.thunder(dt)); party.hear(dt, camera, seat, stage.covered, input.talk);
  }
  if (playing) {
    rig.panel = rig.name === 'cockpit' ? dash.panel() : null; rig.update(dt, car, model.group, input, set, world);
    gauge.turn(car); maps.update(now, set.minimap !== 'off', mine, theirs);
    if (now - hudAt > 33) {
      hudAt = now; party.hud(); const mph = Math.round(Math.abs(car.speed) * 2.23694), gear = car.gear < 0 ? 'R' : car.manual ? car.gear : 'D' + car.gear;
      gauge.draw(car, mph); $('gauge').hidden = rig.name === 'cockpit'; // the car's own dials show it
      if (rig.name === 'cockpit') model.drawCluster(car, mph, gear);
    }
  } else { // the player's own camera behind the menu
    show.update(dt, camera, model.group.position, world, input.pad(), menu.clear, menu.tab === 'showroom' ? .75 : .4); inTube(camera.position, model.group.position, world); if (camera.fov !== 50) { camera.fov = 50; camera.updateProjectionMatrix(); }
    rig.fresh = true; if (party.active && now - hudAt > 400) { hudAt = now; party.draw(); }
    showWheel(now); if (!input.capture) menu.pad(input.menuPad(), dt, opened); opened = false;
    const hint = input.padName ? menu.clear ? 'Right stick  Turn     Left stick  Move     LB RB  Down, up     Triggers  Zoom     R3  Center     Y  Show menu' : 'LB RB  Change page     A  Select     B  Back     Right stick and triggers  Camera     Y  Hide menu' : menu.clear ? 'Drag  Turn     W A S D  Move     Q E  Down, up     Wheel  Zoom     R  Center     H  Show menu' : 'Esc  Drive     Drag and wheel  Camera     H  Hide menu'; if ($('pad').textContent !== hint) $('pad').textContent = hint;
    const [h12, min, half] = timeParts(weather.hour), clock = `${party.active ? 'Room ' + party.code + '   ' : ''}${h12}:${String(min).padStart(2, '0')} ${half}`; if ($('now').textContent !== clock) { $('now').textContent = clock; $('with').textContent = party.active ? `In room ${party.code}` : 'Make a room or join one'; }
  }
  stage.follow(model.group.position, 1.2);
  { const g = model.group, f = new T.Vector3(0, 0, -1).applyQuaternion(g.quaternion), s = car.spec, back = model.mid ?? 0; carShade.place.value.set(g.position.x - f.x * back, world.sample(g.position.x, g.position.z).h, g.position.z - f.z * back, Math.atan2(-f.x, -f.z)); carShade.size.value.set(s.width / 2, s.length / 2, s.track / 2, s.wheelbase / 2); }
  stage.reflect(model.group.position, model.group, (QUALITY[set.quality] ?? QUALITY.high)[4], dt, model.light);
  model.setNight?.(stage.dark, stage.covered); if (!playing) drawSongs(); const loud = muted || away ? 0 : 1; if (loud !== music.car || set.musicVolume !== music.boost) music.level(loud, set.musicVolume); music.speakers?.update(car.spec.id, playing && rig.name === 'cockpit', car.window ?? 0, set.speakers); music.tone?.update(set, Math.abs(car.speed)); if (!playing || rig.name === 'cockpit') dash.update(now, weather.hour); camera.updateMatrixWorld(); stage.highway.look(camera); stage.finish(camera, renderer.domElement.height, dt, weather, others.glints);
  { // glass, wipers and mirrors
    const inside = playing && rig.name === 'cockpit', now = weather.now, falls = Math.max(now.rain, now.snow * .7) * (1 - stage.covered), was = wipers.strokes; if (playing) wipers.update(dt, falls, now.snow > now.rain, car.vel.length());
    cabin.update(wipers, playing ? dt : 0, car.vel.length(), inside, stage.dark); if (inside && wipers.strokes !== was) sound.wipe(wipers.water, wipers.length);
    if (inside) { camera.updateMatrixWorld(); stage.highway.plainly(() => cabin.reflect(scene, camera, seatOf(car.spec, set, seat).setZ(seat.z - (model.mid ?? 0)), stage.glows, set.quality === 'ultra')); }
  }
  // Street lamps, headlights and tunnel lamps light the smoke too.
  effects.smokiness = set.smoke; effects.light.value = Math.max(stage.haze, .3) * (1 - stage.covered) + .95 * stage.covered; effects.sun.value.copy(stage.sun.position).normalize().transformDirection(camera.matrixWorldInverse); post.begin(); if (rig.fresh) post.fresh = true;
  // From the driver's seat, draw the world first and then the cabin over it: far hills and close buttons both stay crisp.
  for (const g of [model.glass, model.side]) if (g) g.depthWrite = !(playing && rig.name === 'cockpit'); // seen from outside the windows count as part of the car, so the motion blur leaves them sharp
  if (model.mats?.Banner) model.mats.Banner.visible = !(playing && rig.name === 'cockpit'); // a sun strip would hide half the road from the seat
  if (playing && rig.name === 'cockpit') {
    effects.flames.without(() => hollow(() => draw(.5, 40000))); post.mirror(camera, scene.fog.color, weather.wet); post.air(camera, dt, stage.sun.position, sunray(), playing ? set.blur : 0, moving(friends, k)); effects.flames.draw(renderer, camera, stage.glows); cabin.grab(post.scene); renderer.autoClear = false; renderer.shadowMap.autoUpdate = false; renderer.clearDepth(); const sky = scene.background; scene.background = null; scene.children.forEach(o => { if (!o.isLight && o !== model.group) { o.userData.was = o.visible; o.visible = false; } });
    draw(.04, 20); scene.children.forEach(o => { if (!o.isLight && o !== model.group) o.visible = o.userData.was; }); scene.background = sky; renderer.autoClear = true; renderer.shadowMap.autoUpdate = true;
  } else { effects.flames.without(() => draw(.3, 40000)); post.mirror(camera, scene.fog.color, weather.wet); post.air(camera, dt, stage.sun.position, sunray(), playing ? set.blur : 0, moving(friends, k)); effects.flames.draw(renderer, camera, stage.glows); }
  if (party.active) { camera.updateMatrixWorld(); party.names(camera, playing); }
  if (music.tube.frame) { camera.updateMatrixWorld(); dash.layVideo(camera, playing && rig.name === 'cockpit'); }
  post.finish(dt, set.brightness * (1 + weather.white * (1 - stage.dark) * (1 - stage.covered)), camera);
}

setCar(set.car); resize(); while (!stage.follow(car.pos, 40)) await new Promise(r => setTimeout(r)); // finish the scenery around the start before showing it
try { const code = sessionStorage.getItem('for-a-ride-room'); if (code) { sessionStorage.removeItem('for-a-ride-room'); party.join(code, false); } } catch { /* no storage, no joining again */ }
await rehearse({ renderer, scene, camera, target: () => post.scene, highway: stage.highway, model, more: [...cabin.mirrors.map(m => [m.mesh.geometry, m.m]), [new T.BoxGeometry(), MASK]], alone: [...post.later, cabin.copy.material, effects.flames.mesh, effects.flames.shine.points] }); // what is only seen later: tunnels, rain, fire, mirrors
window.ride = { maps, ears, KINDS, party, gauge, autopilot, car, input, force, feel, rig, set, effects, renderer, stage, post, world, traffic, others, weather, music, dash, cabin, wipers, pane, sound, scene, camera, get model() { return model; } }; // handy for testing from the console
requestAnimationFrame(frame);
if (__VERSION__) party.game.updates = watch(__VERSION__, changes);
trouble.tell = () => party.game.updates?.hint(); // a file that is gone may mean that this page is an old one
// The other cars' files, in the order the change-car button goes through them, so that changing cars stays quick.
setTimeout(() => { const all = ranked().map(q => q.c.id), i = all.indexOf(car.spec.id); ahead([...all.slice(i + 1), ...all.slice(0, i)].flatMap(id => [modelFile(id), ...soundFiles(id)])); }, 3e3);
