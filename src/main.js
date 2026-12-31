import * as T from 'three';
import { burn, Gauge } from './gauge.js';
import { CameraRig, inTube, seatOf } from './camera.js';
import { CARS, DEFAULT_MODS, fit } from './cars.js';
import { CarModel } from './carModel.js';
import { hasModel, loadModel, modelFile, RealCar } from './realCar.js';
import { ahead, trouble, until } from './stock.js';
import { hasPaddles } from './paddles.js';
import { G, underglow } from './lights.js';
import { GROUPS, keyName, label, layout, PRESETS, rebind } from './binds.js';
import { Input } from './input.js';
import { DIRECT, Feel, Guard, simagic, WHEEL_DEFAULTS, WHEEL_FIELDS } from './wheel.js';
import { WheelPage } from './wheelPage.js';
import { Force } from './force.js';
import RimWorker from './rimWorker.js?worker&inline';
import { Effects } from './effects.js';
import { carShade, loadKit } from './highway.js';
import { buildScene } from './scene.js';
import { Post } from './post.js';
import { CardClock, Pace } from './pace.js';
import { prepare, prepareAround, Sound, soundFiles, voiceOf } from './audio.js';
import { KINDS, Traffic } from './traffic.js';
import { loadTraffic, TrafficModel } from './trafficModel.js';
import { Weather, WEATHERS } from './weather.js';
import { Cabin } from './cabin.js';
import { AWAY, packDoors, SLOW } from './doorMotion.js';
import { Wipers, WIPERS } from './wipers.js';
import { Pane } from './pane.js';
import { Dash, dashColor } from './dash.js';
import { CabinState, COLORS, NAMES as LAMP_NAMES, packLamps } from './cabinState.js';
import { CabinButtons, nameOf } from './cabinButtons.js';
import { relay } from './cabinMotion.js';
import { aglow, hazards } from './hazards.js';
import { Beat } from './beat.js';
import { shades, UI_COLOR } from './uiColor.js';
import { Music, Tube } from './music.js';
import { Autopilot } from './autopilot.js';
import { Party, VOICE_FIELDS } from './party.js';
import { Police } from './police/menu.js';
import { RaceDay } from './raceDay.js';
import { Menu } from './menu.js';
import { rate, tuned } from './rating.js';
import { changes } from './changes.js';
import { watch } from './fresh.js';
import { keep as keepShaders, ready } from './ready.js';
import { rehearse } from './rehearse.js';
import { Showcase } from './showcase.js';
import { cleanCode } from './wire.js';
import { DEFAULT_TUNE, STEP, Vehicle } from './vehicle.js';
import { order } from './order.js';
import { World } from './world.js';
import { Canyon } from './canyon.js';
import { loadCanyon } from './gorge.js';
import { Backroad } from './backroad.js';
import { Ears } from './echo.js';
import { css, Maps } from './map.js';
import { changeOwner, keep, settle, TUNING, wear } from './garage.js';
import { card, GaragePage } from './garagePage.js';
import { cleanOutfit, dressCar, isStock, partsOf, sameOutfit, sendFor, standsOf, wearOutfit } from './outfit.js';

const $ = id => document.getElementById(id), STORE = 'for-a-ride-settings';
const DEFAULTS = {
  map: 'highway', spot: 0, minimap: 'on', mapCorner: 'bottom', ui: UI_COLOR, canyonEcho: 1, speakers: 1, musicVolume: 1, sub: 0, bass: 0, mids: 0, treble: 0, balance: 0, speedLoud: 0, car: 'm4', manual: false, view: 0, quality: 'high', sizing: 0, stats: 'off', volume: .7, rumble: 1, deadzone: .1, curve: 1.6,
  distance: 6.2, height: 2.5, chaseFov: 58, follow: 6, seatHeight: 0, seatBack: 0, cockpitFov: 66, shake: 1, tone: 0, crackle: 4, bangs: 1, crewCars: 1, trafficSound: 1, rainSound: 1, brightness: 1, blur: .5, smoke: 1, traffic: 1, hour: 15, minutes: 48, weather: 'auto', lights: 'auto', wipers: 'auto', mirrors: 'on', driver: 'on', name: '', binds: { preset: 'standard' }, ...VOICE_FIELDS, ...DEFAULT_TUNE, ...WHEEL_DEFAULTS, wheelSure: '', wheelLag: .05, wheelQuiet: false, wheelVia: 'browser', wheelKnown: false, wheelDirect: '', wheelBase: '', wheelSetup: null, rimless: 'off',
};
const set = { ...DEFAULTS, mods: structuredClone(DEFAULT_MODS) };
try { Object.assign(set, JSON.parse(localStorage.getItem(STORE))); } catch { /* storage may be blocked */ }
if (!set.wheelQuiet) { set.wheelEngine = 0; set.wheelQuiet = true; } // engine vibration used to be on from the start; strong wheels turn it into a buzz
wear(settle(set), set.car in set.mods ? set.car : set.car = CARS[0].id);
const save = () => { try { localStorage.setItem(STORE, JSON.stringify(set)); } catch { /* same */ } };

// Each car stands in the colour its player gave it; one with a livery wears that until then.
const colors = () => Object.fromEntries(CARS.map(c => [c.id, set.looks[c.id].paint ?? c.paints[0]])); let paints = colors();
// What it wears besides (rims, stance, cabin, kit: see outfit.js) goes into its handling too. With nothing of that chosen these are the very numbers it always had.
const clad = id => cleanOutfit(id, set.outfits[id], set.mods[id]);
function fitted(id, tried) { const base = CARS.find(c => c.id === id) ?? CARS[0], outfit = tried ? cleanOutfit(base.id, tried, set.mods[base.id]) : clad(base.id), mods = partsOf(set.mods[base.id], outfit, base.id); return { ...fit(base, mods, outfit.rims), paint: paints[base.id], look: set.looks[base.id], crew: set.crew, outfit, stands: standsOf(base.id, outfit, mods) }; }

const canvas = $('view');
const renderer = new T.WebGLRenderer({ canvas, antialias: false, alpha: true, powerPreference: 'high-performance' }); renderer.setClearColor(0, 1); // see-through only where a YouTube video shows, which lies behind the picture: post.js, `hole`
renderer.shadowMap.enabled = true; renderer.shadowMap.type = T.PCFShadowMap; renderer.setOpaqueSort(order);
const camera = new T.PerspectiveCamera(60, 1, .3, 40000);

prepare(voiceOf({ id: set.car, look: set.looks[set.car] })); prepareAround(); sendFor(set.car, clad(set.car)); // the sounds of the chosen car are fetched alongside its model; the other cars follow once the game runs (see the end)
const fine = set.quality === 'low' ? 2048 : 4096, [kit, vehicles, , canyon] = await Promise.all([loadKit(fine), loadTraffic(renderer, set.quality === 'high' || set.quality === 'ultra'), Promise.all([loadModel(set.car), loadModel('driver')]), set.map === 'canyon' ? loadCanyon(fine) : null]);
const world = canyon ? new Canyon(canyon.land, set.spot ? 1 : 0) : new World(), stage = buildScene(renderer, world, kit, canyon), { scene } = stage;
const effects = new Effects(scene, world), post = new Post(renderer), input = new Input(canvas, k => set[k]), sound = new Sound(), rig = new CameraRig(camera);
const car = new Vehicle(fitted(set.car), world, set);
const weather = new Weather(); weather.hour = set.hour; weather.minutes = +set.minutes; weather.choose(set.weather, true);
const traffic = canyon ? new Backroad(world) : new Traffic(world), others = new TrafficModel(scene, vehicles, stage.glows); traffic.amount = set.traffic; stage.coarse = others.fine;
car.manual = set.manual; rig.view = set.view % 3 || 0;
const music = new Music(new Tube()), dash = new Dash(music), cabin = new Cabin(renderer), wipers = new Wipers(); wipers.mode = set.wipers; cabin.on = set.mirrors !== 'off';
// The lights inside, worked by the car's own buttons, its screen, the keys and the Garage alike: see cabinState.js.
let kept; const lights = dash.lights = new CabinState({ id: () => car.spec.id, look: () => set.looks[car.spec.id], changed() { model?.shine?.(lights.all()); party.changed(); clearTimeout(kept); kept = setTimeout(save, 400); } }); // `kept`: a slider that is being dragged is saved once it rests
const pane = new Pane(); dash.pane = pane; dash.renderer = renderer; const autopilot = new Autopilot(world); weather.onStrike = away => party.strike(away);
let model, playing = false, muted = false, away = false; // away: another tab or program is in front

const QUALITY = { low: [.75, 1024, 0, 0, 0], medium: [1, 2048, 1, 4, 1], high: [1.5, 4096, 1, 4, 2], ultra: [2, 4096, 1, 4, 3] }; // picture scale, shadow detail, tree shadows, edge smoothing, sides of the reflection retaken per frame
const pace = new Pace(set.sizing), clock = new CardClock(renderer.getContext()); let counted = 0, spent = 0, work = 0, statsAt = 0;
const shrink = (smooth = (QUALITY[set.quality] ?? QUALITY.high)[3]) => { const { width, height } = renderer.domElement; post.setSize(Math.round(width * pace.scale), Math.round(height * pace.scale), smooth); effects.scale.value = post.scene.height; };
function resize() {
  const [ratio, shadow, trees, smooth] = QUALITY[set.quality] ?? QUALITY.high; stage.clouds.resize({ low: 1024, medium: 1792, high: 3072 }[set.quality] ?? 3840);
  renderer.setPixelRatio(ratio < 1 ? ratio : Math.min(devicePixelRatio, ratio)); renderer.setSize(innerWidth, innerHeight, false);
  camera.aspect = innerWidth / innerHeight; camera.updateProjectionMatrix();
  shrink(smooth);
  if (stage.sun.shadow.mapSize.x !== shadow) { stage.sun.shadow.mapSize.set(shadow, shadow); stage.sun.shadow.map?.dispose(); stage.sun.shadow.map = null; }
  stage.highway.setShadows(!!trees); stage.highway.closeTo.value = { low: 0, medium: 26, high: 36 }[set.quality] ?? 46; stage.highway.planted = null; if (stage.highway.grass) stage.highway.grass.thick = { low: 0, medium: .4, high: .75 }[set.quality] ?? 1;
}
addEventListener('resize', resize);

const gl = { renderer, scene, camera, target: () => post.scene }, warm = m => ready(m, gl); let turn = 0, coming = null, first = null;
const build = spec => new (hasModel(spec.id) ? RealCar : CarModel)(spec), make = spec => dressCar(build(spec), spec); // the second one with everything on that it wears, which may have to be fetched first
// A different car is made ready first, while the one before it stays; only the last one asked for is used. Resolves to whether it was.
async function setCar(id) {
  if (first && !model) await first; // the very first car is still being dressed
  const mine = ++turn; let next = null, spec; coming = id; if (model && id !== car.spec.id) party.game.races?.stops('car'); $('cars').querySelectorAll('button').forEach(b => { b.ariaBusy = String(b.dataset.id === id && !!model && id !== car.spec.id); });
  if (model && (id !== car.spec.id || !isStock(clad(id)))) {
    const sounds = prepare(voiceOf({ id, look: set.looks[id] })); sendFor(id, clad(id)); await Promise.all([loadModel(id), loadModel('driver')]); if (mine !== turn) return false; // fetched now if it was not yet; if that fails, it is the stand-in for the time being
    spec = fitted(id); next = await make(spec); if (mine !== turn) { next.dispose(); return false; } await Promise.all([warm(next), sounds]); if (mine !== turn) { next.dispose(); return false; }
  }
  wear(set, id); for (const k of TUNING) { const el = $('s-' + k); if (el) { el.value = set[k]; el.nextElementSibling.value = set[k]; } }
  spec ??= fitted(id); if (!model && !isStock(spec.outfit)) next = await make(spec); const here = { x: car.pos.x, z: car.pos.z, yaw: 0 };
  const f = new T.Vector3(0, 0, -1).applyQuaternion(car.quat); here.yaw = Math.atan2(-f.x, -f.z);
  if (model) { keepShaders(renderer); scene.remove(model.group, model.light); model.dispose(); }
  car.setSpec(spec); car.place(here, !playing); model = next ?? build(spec); scene.add(model.group, model.light); dash.fit(model); cabin.fit(model, spec); settleIn();
  sound.setCar(spec); prepare(voiceOf(spec)); party.changed(); set.car = spec.id; save(); rig.fresh = true; coming = null;
  drawGarage(); if (!(model instanceof RealCar)) rebody(id); else if (!sameOutfit(clad(id), spec.outfit)) refit(); else complete(); return true; // something else was chosen while it was on its way
}
// The car's real body could not be had when it was needed. Once it can, it takes the stand-in's place, and nothing else about the car or its movement changes.
async function rebody(id) {
  const bare = () => car.spec.id === id && !(model instanceof RealCar); if (!await until(() => loadModel(id), bare) || !bare()) return;
  const { spec } = car, next = await make(spec); await warm(next); if (car.spec !== spec || !bare()) { next.dispose(); if (bare()) rebody(id); return; }
  replace(next, spec); dress(); complete();
}
// Another body for the same car, right where the old one is.
function replace(next, spec) { keepShaders(renderer); scene.remove(model.group, model.light); model.dispose(); model = next; scene.add(model.group, model.light); model.setPaint(spec.paint); dash.fit(model); cabin.fit(model, spec); settleIn(); }

// ---- The buttons in the cabin (cabinButtons.js), worked with the mouse: a click presses, a drag or the mouse wheel turns a knob, and a label says what a button does and how it stands.
let knobs = null, turning = null, relayed = 0, above = false, sat = false, greeted = -1e9, greetedIn = null; const beat = new Beat(music), tag = $('label');
function settleIn() { knobs?.dispose(); knobs = model.shell ? new CabinButtons(model) : null; turning = null; model.shine?.(lights.all()); }
const _ray = new T.Raycaster(), _mouse = new T.Vector2(), pointed = e => { if (!knobs) return null; _ray.setFromCamera(_mouse.set(e.clientX / innerWidth * 2 - 1, 1 - e.clientY / innerHeight * 2), camera); return knobs.at(_ray.ray, 16 * 2 * Math.tan(camera.fov * Math.PI / 360) / innerHeight); };
// Switches a light, and says so, as a key or a button of the steering wheel gives no other sign of it.
function flick(k, quietly) { if (!lights.has(k)) { tip(`No ${LAMP_NAMES[k].toLowerCase()} in this car`); return false; } lights.next(k); if (!quietly) tip(`${LAMP_NAMES[k]}: ${lights.say(k).toLowerCase()}`); return true; }
// Opens or shuts a door of the car one sits in. That only goes while it stands, or nearly: `side` is L or R as the car has it.
function swing(side) { const d = model.doors; if (!d) { tip(car.spec.netted ? 'This car has no doors' : 'The doors are not ready yet'); return; } if (!d.wanted[side] && Math.abs(car.speed) > SLOW) { tip('Stop the car to open a door'); return; } d.toggle(side); party.changed(); }
const mySide = () => car.spec.eye[0] < 0 ? 'L' : 'R', DOOR_KEYS = side => side === mySide() ? 'door' : 'doorPass';
const KEYED = { dome: 'dome', ambient: 'leds', led: 'ledColor', ledBright: 'ledBright', stars: 'stars', hazard: 'hazard', window: 'window', music: 'music', mute: 'mute', wipers: 'wipers' };
function touch(b) {
  const { do: act } = b, race = !!car.spec.netted; knobs.press(b); if (act.startsWith('door')) { swing(act.slice(4)); return; } sound.key(race ? 'toggle' : 'key'); if (act === 'volume') { turning = { b, moved: 0 }; return; }
  if (act.startsWith('color')) lights.set('led', COLORS[act.slice(5) - 1][0]); else if (lights.has(act)) lights.next(act); else if (act === 'screen') dash.sleep ? dash.sleep() : ACTIONS.mute(); else if (act === 'home' || act === 'music' && !race) dash.page = act; else ACTIONS[act]?.();
}
addEventListener('pointermove', e => { if (!turning) return; const by = (e.movementX - e.movementY) * .004; turning.moved += Math.abs(by); if (turning.moved < .012) return; louder(turning.b, by); });
for (const k of ['pointerup', 'pointercancel']) addEventListener(k, () => { if (!knobs?.held) return; const knob = turning; turning = null; knobs.release(); if (!car.spec.netted) sound.key('up'); if (knob && knob.moved < .012) ACTIONS.music(); });
function louder(b, by) { const was = music.volume; music.setVolume(was + by); knobs.spin(b, (music.volume - was) * 14); }
// The label over the button that is pointed at.
function caption() {
  const b = knobs?.over; tag.hidden = !b; if (!b) return; const { do: act } = b, door = act.startsWith('door') ? act.slice(4) : null, state = door ? model.doors?.wanted[door] ? 'Open' : 'Shut' : act === 'volume' ? dash.volume : act.startsWith('color') ? '' : act === 'window' ? pane.at < .02 ? 'Shut' : pane.at > .98 ? 'Open' : Math.round(pane.at * 100) + '%' : act === 'mute' ? muted ? 'On' : 'Off' : act === 'wipers' ? WIPERS.find(w => w[0] === set.wipers)[1] : lights.has(act) ? lights.say(act) : '', side = act.startsWith('map') && (act === 'mapL') === car.spec.eye[0] < 0, key = input.layout.keys[door ? DOOR_KEYS(door) : side ? 'mapLight' : KEYED[act]]?.[0];
  const say = [door ? door === mySide() ? 'Driver’s door' : 'Passenger’s door' : nameOf(car.spec.id, act), state, key ? keyName(key) : ''].join('|'); if (tag.dataset.say !== say) { tag.dataset.say = say; const [name, now, k] = say.split('|'); tag.children[0].textContent = name; tag.children[1].textContent = now; tag.children[2].textContent = k; tag.children[2].hidden = !k; }
  _f.copy(knobs.spot(b)).applyMatrix4(model.shell.matrixWorld).project(camera); tag.style.transform = `translate(-50%, calc(-100% - 16px)) translate(${((_f.x * .5 + .5) * innerWidth).toFixed(1)}px, ${((.5 - _f.y * .5) * innerHeight).toFixed(1)}px)`;
}
const accent = [1, 1, 1], _tone = new T.Color();
function cabinLights(now, dt, inside) {
  const L = lights, sit = inside && playing; if (sit && !sat && stage.dark > .35 && Math.abs(car.speed) < 2 && !(now - greeted < 9e4 && greetedIn === model)) { model.leds?.welcome(); greeted = now; greetedIn = model; } sat = sit; model.beat = L.get('mode') === 'music' && L.get('ambient') ? beat.read(dt) : 0; post.lid = inside ? (model.leds?.glow ?? 0) * Math.max(stage.dark, stage.covered) : 0;
  if (knobs) { if (!sit || rig.lean > .5 && !above) knobs.over = null; if (inside) knobs.update(dt, L, Math.max(stage.dark, stage.covered), model.dim, accent, now / 1000); else if (knobs.mesh) knobs.mesh.visible = false; if (sit || !tag.hidden) caption(); }
  if (L.get('hazard')) { const n = relay(now / 1000); if (n !== relayed && sit) sound.key(n % 2 ? 'tock' : 'tick'); relayed = n; }
}

// ---- What the car wears, from the garage's screens. `outfit` is all of it, as in outfit.js, and is made to fit. While a slider moves (live) only the picture follows, once a frame at most; without `live` it is settled: the car drives on it from
// now on, it is kept, and friends see it. The car stays where it is and keeps its speed. Resolves to whether everything could be had; what could not stays as the car came with it, and is put on once it can.
let trial = null, fitting = 0;
function change(outfit, { live = false } = {}) {
  const { id } = car.spec; if (live) { trial = cleanOutfit(id, outfit, set.mods[id]); return Promise.resolve(true); }
  trial = null; set.outfits[id] = cleanOutfit(id, outfit, set.mods[id], { asked: true }); save(); return refit();
}
async function refit() {
  const n = ++fitting, was = car.spec, spec = fitted(was.id), still = () => n === fitting && car.spec.id === was.id && coming === null; let done = true;
  if (model instanceof RealCar && (spec.mods.kit ?? null) !== (was.mods.kit ?? null)) { // a kit has another body under it, which is built out of sight
    const next = await make(spec); if (still()) await warm(next); if (!still()) { next.dispose(); return false; } spec.paint = paints[spec.id]; car.refit(spec); replace(next, spec); model.setLook(spec.look);
  } else { car.refit(spec); model.stand?.(spec); }
  party.changed(); drawFigures(); listed = false; if (model.shell) done = await wearOutfit(model, spec.outfit, gl); if (!done) complete(); return done;
}
// Keeps asking for what the car should be wearing and could not get.
function complete() { const { spec } = car, mine = model, ask = () => wearOutfit(mine, spec.outfit, gl); if (mine.shell && !isStock(spec.outfit)) ask().then(ok => { if (!ok) until(ask, () => model === mine && car.spec === spec); }); }

function drawGarage() { drawCard(); garage.draw(); }
// The car's name, its class and what it can do, beside the car itself.
const PHOTOS = import.meta.glob('./thumbs/*.webp', { query: '?inline', import: 'default', eager: true }), badge = r => `<span class="class" data-class="${r.name}"><i>${r.name}</i><b>${r.score}</b></span>`;
const ranked = () => CARS.map(c => ({ c, q: rate(tuned(fitted(c.id), set.tunes[c.id])) })).sort((a, b) => a.q.score - b.q.score); // the lowest class first
function drawCard() {
  drawFigures(); listed = true;
  $('cars').innerHTML = ranked().map(({ c, q }) => `<button data-id="${c.id}" aria-pressed="${c.id === car.spec.id}"><img src="${PHOTOS[`./thumbs/${c.id}.webp`]}" alt="">${badge(q)}<b>${c.name}</b><small>${c.note}</small></button>`).join('');
}
// `tried`: an outfit that a hand is still on. It goes on the card at once, but no more than a dozen times a second.
let figured = 0; function drawFigures(tried, exact = !tried) { const now = performance.now(); if (!exact && now - figured < 80) return; figured = now; $('card').ariaLive = tried ? 'off' : 'polite'; $('card').innerHTML = card(tried ? fitted(car.spec.id, tried) : car.spec, set, !exact); }

// Menu.
function dressCrew() { car.spec.crew = set.crew; model.setCrew?.(set.crew); party.changed(); }
function dress() { car.spec.look = set.looks[car.spec.id]; model.setLook?.(car.spec.look); model.outfit?.look(); party.changed(); }
function paintCar(hex) { paints[car.spec.id] = car.spec.paint = hex; model.setPaint(hex); party.changed(); }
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
// The page itself, with the guided setup, is in wheelPage.js. It asks for connections and tells when it wants to move the wheel; the forces themselves only ever leave from here.
const page = new WheelPage({ set, save, input, force, feel, guard, menu: () => menu, playing: () => playing, play: () => play(true), redraw: () => drawSettings(), helper: connectHelper, browser: connectForce, drop: async () => { await force.drop(); set.wheelVia = 'browser'; save(); wheel.span = null; page.notes(); },
  suit, surely, sure: () => set.wheelSure === surely() && force.state === 'on', direct: () => DD.test(base()) || simagic(wheel.main), flipped, aside: () => { opened = true; }, car: () => car.spec, nm: () => sentNm, rate: () => seenRate, facts });
async function lockWheel() { wheel.span = await force.range(set.wheelLock); const s = $('s-wheelSpan'); if (s) s.disabled = !!wheel.span; }
const turned = () => { wheel.scan(input.all()); wheel.sense(performance.now()); return wheel.angle; };
function surely() { return (force.name || 'yes') + ' 2'; } // the 2: checked with the newer way of sending forces, which is quicker than the one before
force.onChange = () => { if (!force.drive) page.stop('lost'); page.notes(); guard.fresh(); if (force.state === 'on') suit(); else if (playing && set.wheelVia === 'helper' && set.wheelKnown) tip('Force feedback lost. Trying again.'); if (set.wheelSure === surely()) { guard.left = 0; guard.known = true; feel.lag = guard.lag = set.wheelLag ?? .05; } if (force.state === 'on') lockWheel(); else wheel.span = null; }; // checked once, a wheel is not checked at every start
// A direct-drive base gets the settings that suit it once, where the player has not chosen any.
const base = () => force.name || wheel.main?.id || '', DD = /simagic|\balpha\b|moza|simucube|asetek|\bdd\b|podium|vrs|cammus/i;
function suit(all) {
  if (!all && (set.wheelDirect === base() || !DD.test(base()) && !simagic(wheel.main))) return; set.wheelDirect = base(); const was = { wheelMin: [.04], wheelSmooth: [.1, .15], wheelCatch: [.5] }; for (const [k, v] of Object.entries(DIRECT)) if (all || was[k]?.includes(set[k])) set[k] = v; save(); drawSettings();
}
// The helper may be opened after the game, or closed and opened again. Once it has worked on this computer the game looks for it by itself, less and less often.
let again = 0, pause = 1000; setInterval(async () => {
  if (set.wheelVia !== 'helper' || !set.wheelKnown || force.drive || force.calling || document.hidden || performance.now() < again) return; const was = force.state, why = force.why, ok = await force.helper(undefined, 8000); pause = ok ? 1000 : Math.min(10000, pause * 1.6); again = performance.now() + pause;
  if (ok) { if (playing) tip('Force feedback is back.'); } else if (was !== force.state || why !== force.why) page.notes();
}, 500);
async function connectHelper() { page.tried = true; while (force.calling) { page.notes(); await new Promise(r => setTimeout(r, 100)); } const asked = !!force.drive && set.wheelVia === 'helper' ? true : force.helper(); page.notes(); const ok = await asked; if (ok) { set.wheelVia = 'helper'; set.wheelKnown = true; save(); wheel.span = null; } page.notes(); }
async function connectForce() { set.wheelVia = 'browser'; save(); const ok = await force.choose().catch(e => { force.state = 'failed'; force.why = e.message; return false; }); if (ok) await lockWheel(); page.notes(); }
if (set.wheelVia === 'helper') force.helper().then(ok => { if (ok) { set.wheelKnown = true; save(); } page.notes(); }); else force.again();
// The forces run on a clock of their own, much faster than the picture, and the car with them (see pump). Nothing pushes in the menu, or when the window is left.
const steering = () => playing && !document.hidden && input.hands === 'wheel', wants = k => set[k]; let felt = performance.now(), pushed = 0, sentNm = 0;
function flipped(quietly) { force.flip = -force.flip; set.wheelFlip = force.flip < 0 ? 'on' : 'off'; save(); if ($('s-wheelFlip')) $('s-wheelFlip').value = set.wheelFlip; if (!quietly) tip('Force feedback was pushing the wrong way. Fixed.'); }
function press() {
  const now = performance.now(), gap = (now - felt) / 1000, dt = Math.min(.03, gap); if (gap < .001) return; felt = now; const steps = feel.batch.splice(0); if (page.motion) { move(page.motion, dt, gap, now); return; } sentNm = 0; if (!force.drive || force.testing) return;
  if (!steering()) { drove = false; feel.calm(); force.lit = 0; force.push(0, now); return; }
  const checking = guard.left > 0, check = set.wheelNm > 0 ? guard.update(dt, wheel.speed, set.wheelMost, flipped, gap, pushed, wheel.angle, feel.end = (wheel.span ?? set.wheelSpan) / 2) : null;
  if (checking && !guard.left) { if (guard.sure) { set.wheelSure = surely(); set.wheelLag = feel.lag = guard.lag; save(); } else feel.rim.trust = .6; } // not certain which way it pushes: strength comes in slowly, so there is time to feel it
  if (check !== null) { feel.calm(); feel.lag = guard.lag; force.push(check, now); return; }
  force.lit = set.wheelLights === 'on' ? Math.max(0, Math.min(1, (car.rpm / car.spec.redline - .6) / .34)) : 0;
  tally(now, gap); feel.stutter(dt, gap); hand(steps, feel.pull, feel.hold(car, wants), dt, now);
}
// Hands a pull on to the wheel. Where forces are played on a thread of their own (rimWorker.js), it gets the pulls step by step and does the rest itself; or else the rim is worked out here.
function hand(steps, pull, o, dt, now) {
  if (!force.drive.play) { feel.nm = feel.rim.update(dt, pull, wheel.angle, wheel.speed, o); pushed = feel.nm / set.wheelMost; force.push(pushed, now); return; }
  const b = wheel.map().steer, unit = b?.kind === 'axis' && b.dev === wheel.main?.id && !b.rest ? (wheel.span ?? set.wheelSpan) / 2 / 32767 * Math.sign(b.full) : 0, seen = force.drive.seen; if (seen?.nm !== undefined) { feel.nm = seen.nm; pushed = seen.nm; }
  force.play({ play: steps, o: { ...o, late: feel.lag + (seen?.wait ?? .006) }, angle: wheel.angle, speed: wheel.speed, unit, most: set.wheelMost, calm: feel.rim.soft === 0, trust: feel.rim.trust < .7 ? feel.rim.trust : 0 }); if (feel.rim.soft === 0) feel.rim.soft = 1; feel.rim.trust = 1;
}
// The setup page moves the wheel for a moment, to find out which way it pushes or to let the player feel the strength. Whether it still may is asked every time.
function move(m, dt, gap, now) {
  if (!page.safe()) { page.stop(force.drive && wheel.main ? 'left' : 'lost'); return; } if (force.testing) { sentNm = 0; return; }
  const x = m.tick(dt, gap, wheel.angle, wheel.speed, pushed); if (m.result) { page.ended(m); return; }
  if (x.pulls) { feel.stutter(dt, gap); hand(x.pulls, x.pull, m.hold(wants, feel.jank), dt, now); sentNm = feel.nm ?? 0; const n = force.drive.seen?.rate ?? 1 / Math.max(.001, dt); seenRate += (n - seenRate) * .02; return; }
  pushed = x.force ?? 0; sentNm = pushed * set.wheelMost; force.push(pushed, now); if (x.begin && m.kind === 'nudge') force.test(turned).then(r => { if (page.motion !== m || r === null) return; if (Math.abs(r) > 3) { set.wheelFlip = force.flip < 0 ? 'on' : 'off'; save(); if ($('s-wheelFlip')) $('s-wheelFlip').value = set.wheelFlip; } m.stop(Math.abs(r) > 3 ? 'sure' : 'unsure'); page.ended(m); });
}
setInterval(() => { if (force.drive && !force.testing || steering()) turned(); if (steering()) { input.state.steer = wheel.steer(); pump(performance.now()); } press(); }, 4);
document.addEventListener('visibilitychange', () => { if (document.hidden) force.letGo(); });
addEventListener('pagehide', () => { force.drop(); });
// What the forces have been doing: the numbers that help to set them.
let topNm = 0; const FACTS = { nm: 'Strongest force on the last drive', clip: 'Time spent at the limit', late: 'Delay measured', rate: 'Forces sent' };
function facts() {
  const seen = force.drive?.seen; if (force.state !== 'on' || !topNm) return null; return Object.entries({ nm: topNm.toFixed(1) + ' N·m of ' + set.wheelNm, clip: Math.round(atTop * 100) + '%' + (atTop > .05 ? ' (lower Tire force, or raise the strongest force)' : ''), late: set.wheelSure ? Math.round((set.wheelLag ?? .05) * 1000) + ' ms' : 'not yet: drive a few meters', rate: Math.round(seenRate) + ' a second' + (seen?.local ? ', steadied by the helper’s own reading of the wheel' : '') + (seen?.took ? `, ${seen.took.toFixed(1)} ms each` : '') }).map(([k, v]) => [FACTS[k], v]);
}
let atTop = 0, seenRate = 0, drove = false;
function tally(now, dt) { if (!drove) { drove = true; topNm = atTop = 0; } topNm = Math.max(topNm, Math.abs(feel.nm ?? 0)); const c = force.drive.seen?.clipped ?? feel.clipped; atTop += (c - atTop) * Math.min(1, dt / 20); const n = force.drive.seen?.rate ?? 1 / Math.max(.001, dt); seenRate += (n - seenRate) * .02; }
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
const CAR_SET = ['manual', 'lights', 'wipers', 'mirrors', 'driver', ...CAR_FIELDS.filter(f => f[1]).map(f => f[0])];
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
  $('settings').innerHTML = pick('quality', 'Graphics', ['low', 'medium', 'high', 'ultra'].map(q => [q, q[0].toUpperCase() + q.slice(1)])) + pick('sizing', 'Automatic resolution', [['0', 'Off, always full'], ['60', 'Hold 60 a second'], ['120', 'Hold 120 a second'], ['165', 'Hold 165 a second'], ['240', 'Hold 240 a second']]) + pick('stats', 'Show frame rate', [['off', 'No'], ['on', 'Yes']]) + pick('minimap', 'Mini map', [['on', 'On'], ['off', 'Off']]) + pick('mapCorner', 'Mini map corner', [['bottom', 'Bottom left'], ['top', 'Top right, friends bottom left']]) + `<label>Menu accent color<input type="color" id="s-ui" value="${set.ui}"></label>` + slides(FIELDS) + '<button id="defaults">Reset settings</button>';
  $('camera-set').innerHTML = slides(CAMERA) + '<button id="camera-defaults">Reset camera</button>';
  $('world-set').innerHTML = timeRow() + pick('minutes', 'A full day lasts', [['0', 'Time stands still'], ['24', '24 minutes'], ['48', '48 minutes'], ['96', '96 minutes'], ['1440', '24 hours']]) + pick('weather', 'Weather', WEATHERS) + slides([['traffic', 'Traffic (0 is an empty road)', 0, 2, .1]]) + '<button id="world-defaults">Reset world</button>';
  $('audio').innerHTML = slides(AUDIO); const yes = [['off', 'No'], ['on', 'Yes']];
  page.settings(pick, set);
  $('tuning').innerHTML = '<h2>Equipment</h2>' + pick('manual', 'Gearbox', [['false', 'Automatic'], ['true', 'Manual']]) + pick('lights', 'Headlights', [['auto', 'Automatic'], ['on', 'On'], ['off', 'Off']]) + pick('wipers', 'Wipers', WIPERS) + pick('mirrors', 'Mirrors', [['on', 'Working'], ['off', 'Plain (faster)']]) + pick('driver', 'Race driver in the car', [['on', 'Shown'], ['off', 'Removed']]) + slides(CAR_FIELDS); lockSettings();
}
// In a friend's room these four belong to the host.
function lockSettings() {
  const shared = party.guest; for (const el of $('time').querySelectorAll('select')) el.disabled = shared; showTime(); for (const id of ['weather', 'minutes', 'traffic']) { const el = $('s-' + id); if (!el) continue; el.disabled = shared; if (shared) { const v = { weather: weather.choice, minutes: weather.minutes, traffic: traffic.amount }[id]; el.value = v; if (el.nextElementSibling) el.nextElementSibling.value = Math.round(v * 10) / 10; } }
  $('world-defaults').disabled = shared; $('world-set').querySelector('.note')?.remove(); if (shared) $('world-set').insertAdjacentHTML('afterbegin', '<p class="note">The host sets the weather, time and traffic for the whole room.</p>');
}
const corner = () => $('hud').classList.toggle('swap', set.mapCorner === 'top'); corner(); // the mini map and the list of friends trade places
function accentUi() { const c = shades(set.ui), s = document.documentElement.style; s.setProperty('--go', c.go); s.setProperty('--go-bright', c.bright); s.setProperty('--go-soft', c.soft); s.setProperty('--on-go', c.on); dashColor(c.go, c.bright, c.on); _tone.set(c.go).toArray(accent); dash.drawn = ''; maps.mine = c.go; }
$('settings').oninput = $('camera-set').oninput = $('world-set').oninput = $('tuning').oninput = $('audio').oninput = $('wheel-set').oninput = e => {
  const id = e.target.id.slice(2);
  if (e.target.id.startsWith('t-')) weather.hour = set.hour = timeFrom(+$('t-hour').value, +$('t-min').value, $('t-half').value);
  else if (id === 'manual') car.manual = set.manual = e.target.value === 'true';
  else if (id === 'quality') { set.quality = e.target.value; resize(); }
  else if (id === 'sizing') { pace.aim(set.sizing = +e.target.value); resize(); }
  else if (id === 'stats') set.stats = e.target.value;
  else if (id === 'weather') { set.weather = e.target.value; weather.choose(set.weather); }
  else if (id === 'minutes') weather.minutes = set.minutes = +e.target.value;
  else if (id === 'minimap') set.minimap = e.target.value;
  else if (id === 'ui') { set.ui = e.target.value; accentUi(); }
  else if (id === 'mapCorner') { set.mapCorner = e.target.value; corner(); }
  else if (['wheelFlip', 'wheelLights', 'wheelDonuts', 'gateClutch', 'rimless'].includes(id)) { set[id] = e.target.value; force.flip = set.wheelFlip === 'on' ? -1 : 1; if (id === 'wheelFlip') { page.doubt(); guard.left = 0; } }
  else if (id === 'lights') set.lights = e.target.value;
  else if (id === 'wipers') wipers.mode = set.wipers = e.target.value;
  else if (id === 'mirrors') { set.mirrors = e.target.value; cabin.on = set.mirrors !== 'off'; }
  else if (id === 'driver') { set.driver = e.target.value; party.changed(); }
  else { set[id] = +e.target.value; if (id === 'traffic') traffic.amount = set.traffic; e.target.nextElementSibling.value = set[id]; if (TUNING.includes(id)) keep(set, car.spec.id); if (CAR_SET.includes(id)) drawFigures(); }
  party.hasty = true; save();
};
$('settings').onclick = e => { if (e.target.id !== 'defaults') return; Object.assign(set, DEFAULTS, Object.fromEntries(['car', 'map', 'spot', 'view', 'name', 'binds', 'wheelVia', 'rimless', 'wheelSure', 'wheelLag', 'wheelQuiet', 'wheelKnown', 'wheelDirect', 'wheelBase', 'wheelSetup', ...CAR_SET, ...SOUND_SET, ...CAMERA_SET, ...WORLD_SET, ...Object.keys(WHEEL_DEFAULTS)].map(k => [k, set[k]]))); party.options(); save(); drawSettings(); pace.aim(set.sizing); resize(); corner(); accentUi(); $('defaults').focus(); };
$('camera-set').onclick = e => { if (e.target.id !== 'camera-defaults') return; for (const k of CAMERA_SET) set[k] = DEFAULTS[k]; save(); drawSettings(); $('camera-defaults').focus(); };
$('world-set').onclick = e => { if (e.target.id !== 'world-defaults' || party.guest) return; for (const k of WORLD_SET) set[k] = DEFAULTS[k]; traffic.amount = set.traffic; weather.hour = set.hour; weather.minutes = set.minutes; weather.choose(set.weather); party.hasty = true; save(); drawSettings(); $('world-defaults').focus(); };
$('wheel-set').onclick = e => { if (e.target.id !== 'wheel-defaults') return; for (const [k] of WHEEL_FIELDS.filter(f => f[1])) set[k] = DEFAULTS[k]; set.wheelMost = page.limit; save(); lockWheel(); drawSettings(); $('wheel-defaults').focus(); };
$('wheel-set').onchange = e => { if (e.target.id === 's-wheelLock') lockWheel(); };
$('tuning').onchange = () => { drawCard(); garage.tuned(); };
// A name that has its own garage on this computer gets it back.
$('player').addEventListener('change', () => { const found = changeOwner(set, set.name); if (found) { paints = colors(); setCar(car.spec.id); drawCard(); tip(`${set.name || 'Driver'}’s garage`); } save(); });
$('quiet').onclick = () => { for (const k of SOUND_SET) set[k] = DEFAULTS[k]; music.setVolume(1); $('song-volume').value = 100; $('song-volume').nextElementSibling.value = '100%'; save(); drawSettings(); };

let tipTimer, opened = true, listed = true; const menu = new Menu(() => play(true)), show = new Showcase(canvas, input), facing = () => { const f = new T.Vector3(0, 0, -1).applyQuaternion(car.quat); return Math.atan2(-f.x, -f.z); }; show.reset(facing()); menu.centre = () => { if (show.bay) garage.attend(); else show.reset(facing()); };
// The Garage's own page (garagePage.js), which has the camera to itself while it is open. `sunny`: the side of the car that the sun, or by night the moon, does not leave in the dark.
const garage = new GaragePage({ set, save, menu, playing: () => playing, view: show, spec: () => car.spec, wheels: () => model?.wheels, change, crew: dressCrew, window: on => pane.set(on ? 1 : 0), figures: drawFigures, rebuild: () => setCar(car.spec.id), paint: paintCar, dress, sunny: () => new T.Vector3(1, 0, 0).applyQuaternion(car.quat).dot(_f.copy(stage.sun.position).normalize()) > .12 ? -1 : 1,
  tune: { get: () => Object.fromEntries(CAR_SET.map(k => [k, set[k]])), plain: () => CAR_SET.every(k => set[k] === DEFAULTS[k]), put(v = DEFAULTS) { for (const k of CAR_SET) set[k] = v[k]; keep(set, car.spec.id); car.manual = set.manual; wipers.mode = set.wipers; cabin.on = set.mirrors !== 'off'; party.changed(); save(); drawSettings(); drawCard(); } }, voice: () => { prepare(voiceOf(car.spec)).then(() => { sound.setCar(car.spec); party.changed(); }); } });
function enter() { const on = !playing && menu.tab === 'workshop', was = show.bay; if (on === was) return; show.enter(on, facing()); if (on) garage.enter(); else garage.leave(); } // into the Garage, and out of it by whatever door
menu.onshow = tab => { enter(); if (tab === 'showroom' && !listed) drawCard(); }; menu.onpart = sub => garage.turn(sub); menu.up = () => garage.up(); menu.busy = k => page.press(k);
addEventListener('keydown', e => { if (playing || e.repeat || input.capture || e.ctrlKey || e.metaKey || e.target.matches?.('input:not([type=range],[type=checkbox]),select')) return; if (e.code === 'KeyH') menu.hide(!menu.clear); else if (e.code === 'KeyR') menu.centre(); });
function tip(text, ms = 2200) { $('tip').textContent = text; $('tip').style.opacity = 1; clearTimeout(tipTimer); tipTimer = setTimeout(() => { $('tip').style.opacity = 0; }, ms); }
function play(on) {
  playing = input.live = on; enter(); if (on && input.capture) { input.capture = null; $('bind-note').textContent = ''; drawBinds(); } $('menu').hidden = on; $('hud').hidden = !on; opened = !on; show.open = !on; input.mouse.x = input.mouse.y = 0; menu.hide(false); if (!on && !show.bay) menu.centre();
  if (on) { input.events = input.events.filter(e => e !== 'race'); /* the Enter that chose Drive asks nobody for a race */ sound.start(car.spec, set.volume); music.connect(sound); music.hold(false); document.activeElement?.blur(); tip(input.padName ? 'Menu button to pause' : `${['throttle', 'left', 'brake', 'right'].map(a => label({ ...input.layout, keys: { [a]: (input.layout.keys[a] ?? []).slice(0, 1) } }, 'keys', a)).join(' ')} to drive, ${label(input.layout, 'keys', 'handbrake')} for handbrake, Esc for menu`, 5000); }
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
const party = new Party({ lamps: () => packLamps(lights.all()) | packDoors(model?.doors?.wanted) << 4, warm, gl, travel, car, world, traffic, weather, sound, music, scene, stage, set, save, tip, play, locked: () => lockSettings(), fresh: () => { rig.fresh = true; }, together(on) { if (on) { music.connect(sound); if (!playing) autopilot.begin(car); } else if (!playing) { music.hold(true); sound.pause(); } else music.hold(false); } });
const police = new Police({ car, world, traffic, scene, stage, sound, set, save, tip, warm, rig, home: () => ACTIONS.home(), party: () => party, playing: () => playing, play: () => play(true) });
const races = party.game.races = new RaceDay({ car, set, save, tip, traffic, scene, sound, world, warm, input, party: () => party, playing: () => playing, maps: () => maps, still: () => feel.calm(), fill: () => { car.fuel = 1; }, fresh: () => { rig.fresh = true; } });
let hidden; document.addEventListener('visibilitychange', () => { hidden?.terminate(); hidden = null; if (document.hidden && party.active) try { hidden = new Worker(URL.createObjectURL(new Blob(['setInterval(() => postMessage(0), 25)']))); hidden.onmessage = () => { if (document.hidden) advance(performance.now()); }; } catch { /* not allowed here */ } });
// The game goes quiet as soon as another tab or program is in front, and comes back with it. Friends' voices stay on, so a call goes on.
function leave() {
  const now = document.hidden || !document.hasFocus(); if (now === away) return; away = now; sound.hush(away); party.voice?.leave(away); const say = () => music.level(muted || away ? 0 : 1, set.musicVolume); say(); setTimeout(say, 120); // the video player drops what it is told too quickly
}
for (const e of ['focus', 'blur']) addEventListener(e, () => setTimeout(leave)); document.addEventListener('visibilitychange', leave);
drawSettings(); if (/[?&]room=/.test(location.search)) { menu.show('friends', false); $('code').value = cleanCode(location.href); }
input.onBlur = () => { // a click on the video takes the keyboard away for a moment; take it back instead of pausing
  if (playing) setTimeout(() => { if (document.activeElement?.id === 'tube') setTimeout(() => { document.activeElement?.blur(); window.focus(); }, 250); else if (!document.hasFocus()) play(false); }); };
// The video lies behind the game's picture. While the mouse is over it, the picture lets it through, so that YouTube's own buttons can be pressed.
addEventListener('pointermove', e => { const s = canvas.style, to = !e.buttons && seated() && dash.onVideo(dash.under(e, camera)) ? 'none' : ''; if (s.pointerEvents !== to) s.pointerEvents = to; });
// The dash screen, worked with the mouse from the driver's seat.
// The dash has the music sliders too; both change the same settings.
const KNOBS = ['musicVolume', 'bass', 'mids', 'treble', 'sub', 'balance', 'speakers', 'speedLoud'];
dash.knobs = { list: KNOBS.map(k => AUDIO.find(f => f[0] === k)), get: id => set[id], base: id => DEFAULTS[id], set(id, v) { if (set[id] === v) return; set[id] = v; save(); const e = $('s-' + id); if (e) { e.value = v; e.nextElementSibling.value = v; } } }; for (const e of ['pointerup', 'pointercancel']) addEventListener(e, () => dash.release());
dash.host = { fine: () => set.quality === 'high' || set.quality === 'ultra', act: what => { if (what !== 'headlights') { ACTIONS[what]?.(); return; } set.lights = { auto: 'on', on: 'off', off: 'auto' }[set.lights] ?? 'auto'; save(); drawSettings(); },
  car: () => ({ wipers: { auto: 'Auto', off: 'Off', slow: 'Slow', fast: 'Fast' }[set.wipers] ?? 'Auto', headlights: { on: 'On', off: 'Off' }[set.lights] ?? 'Auto', gearbox: car.manual ? 'Manual' : 'Automatic', fuel: Math.round((car.fuel ?? 1) * 100) / 100 }) };
// Leaning in to the screen, the cross, A and B of a controller work the screen instead of the car, and so do the cross, choose and back of a steering wheel (wheel.js keeps their other jobs quiet meanwhile). Shifting stays on the paddles.
const CROSS = new Set([0, 1, 12, 13, 14, 15]); let bent = false;
function reach(dt) {
  dash.lean(rig.name === 'cockpit' && rig.lean > .5 && !above); const on = playing && rig.glance && !above && rig.name === 'cockpit' && !maps.open && !!dash.quad;
  if (on !== bent) { bent = input.leaning = on; const l = layout(set.binds); input.bind(on ? { preset: 'custom', keys: l.keys, pad: Object.fromEntries(Object.entries(l.pad).map(([a, b]) => [a, a === 'glance' || a === 'menu' ? b : b.filter(i => !CROSS.has(i))])) } : set.binds); for (const i of CROSS) input.pressed[i] = 1e9; }
  if (on && dash.steer(input.menuPad(), dt) === 'out') rig.glance = false;
}
const seated = () => playing && rig.name === 'cockpit';
input.onPress = e => { if (!seated() || e.button !== 0) return false; const p = dash.under(e, camera); if (p) { dash.press(p); return true; } const b = pointed(e); if (b) touch(b); return !!b; };
input.onHover = e => { const on = seated() && dash.point(dash.under(e, camera)); if (knobs) knobs.over = turning?.b ?? (seated() && !on ? pointed(e) : null); canvas.style.cursor = on || knobs?.over ? 'pointer' : ''; };
canvas.addEventListener('wheel', e => { if (seated() && dash.under(e, camera)) { e.preventDefault(); dash.wheel(e.deltaY); } else if (seated() && knobs?.over?.do === 'volume') { e.preventDefault(); louder(knobs.over, -Math.sign(e.deltaY) * .05); } }, { passive: false });

// Music in the menu: adding songs and links needs a file picker and a keyboard.
let shown = -1;
function drawSongs() {
  if (shown === music.version) return; shown = music.version; const rows = (kind, list) => list.map((s, i) => `<li><span></span><button data-kind="${kind}" data-i="${i}">Remove</button></li>`).join('');
  $('songs').innerHTML = rows('mine', music.mine); $('links').innerHTML = rows('youtube', music.links); [...music.mine, ...music.links.map(l => music.label(l))].forEach((s, i) => { $('music').querySelectorAll('li span')[i].textContent = s.title + (s.artist ? ', ' + s.artist : ''); });
  $('song-volume').value = Math.round(music.volume * 100); $('song-volume').nextElementSibling.value = dash.volume + '%';
  $('tube-note').textContent = music.tube.blocked ? 'YouTube is blocked on this copy of the game. Links you add are kept, and play on the game’s own website.' : '';
}
async function addSongs(files) { const n = await music.addFiles(files); $('song-note').textContent = n ? `Added ${n} ${n === 1 ? 'song' : 'songs'}. ${music.note}` : 'No music files found in that selection.'; if (n && !music.playing) { music.tab = 'mine'; dash.page = 'music'; } }
$('add-songs').onclick = () => $('song-files').click(); $('song-files').onchange = e => { addSongs([...e.target.files]); e.target.value = ''; };
addEventListener('dragover', e => e.preventDefault()); addEventListener('drop', e => { e.preventDefault(); if (e.dataTransfer.files.length) addSongs([...e.dataTransfer.files]); });
$('link-form').onsubmit = e => { e.preventDefault(); const ok = music.addLink($('link').value); $('link-note').textContent = ok ? 'Added. Pick it on the YouTube page of the car’s screen.' : 'That does not look like a YouTube link.'; if (ok) { $('link').value = ''; music.tab = 'youtube'; music.open = -1; dash.page = 'music'; } };
$('song-volume').oninput = e => { music.setVolume(+e.target.value / 100); $('song-volume').nextElementSibling.value = dash.volume + '%'; };
$('music').onclick = e => { const b = e.target.closest('[data-kind]'); if (b) music.remove(b.dataset.kind, +b.dataset.i); };
dash.onAdd = tab => { play(false); menu.show('music', false); const to = $(tab === 'youtube' ? 'link' : 'add-songs'); to.scrollIntoView({ block: 'center' }); to.focus(); };

const seat = new T.Vector3();
const maps = new Maps(world, $('minimap'), $('bigmap').firstElementChild, (x, z) => canyon ? world.urban(x, z) : stage.highway.urban(x, z)), heading = f => Math.atan2(-f.x, -f.z); accentUi();
{ // the big map with a mouse: the wheel zooms where it points, dragging moves the map
  const big = $('bigmap').firstElementChild; big.addEventListener('wheel', e => { e.preventDefault(); const r = big.getBoundingClientRect(); maps.closer(-Math.sign(e.deltaY) * .5, { x: (e.clientX - r.left) / r.width, y: (e.clientY - r.top) / r.height }); }, { passive: false });
  big.addEventListener('pointerdown', e => big.setPointerCapture(e.pointerId)); big.addEventListener('pointermove', e => { if (big.hasPointerCapture(e.pointerId)) maps.drag(e.movementX, e.movementY); });
}
const mine = () => { const p = model.group.position, f = _f.set(0, 0, -1).applyQuaternion(model.group.quaternion); return { x: p.x, z: p.z, yaw: heading(f), look: heading(camera.getWorldDirection(_f)), speed: Math.abs(car.speed) }; }, theirs = () => police.marks([...party.crew.values()].filter(f => f.car.heard && f.car.quiet < 6).map(f => ({ x: f.car.pos.x, z: f.car.pos.z, yaw: heading(f.car.fwd), name: f.name, color: css(f.want?.paint ?? 0x2f9bff) })));
// A manual changes gear in every car; an automatic listens too where there are paddles to pull.
const paddle = way => { if (!playing || !car.manual && !hasPaddles(car.spec.id)) return; car.shiftBy(way); };
const ACTIONS = {
  map: () => { maps.open = !maps.open; Object.assign(maps.view, { zoom: 1, want: 1, own: false }); $('map-hint').textContent = (input.padName ? 'Right stick up and down to zoom, ' : 'Mouse wheel or + and − to zoom, drag to move, ') + [label(input.layout, 'keys', 'map'), input.padName && label(input.layout, 'pad', 'map')].filter(Boolean).join(' or ') + ' to close'; }, minimap: () => { set.minimap = set.minimap === 'off' ? 'on' : 'off'; save(); drawSettings(); tip(set.minimap === 'off' ? 'Mini map off' : 'Mini map on'); },
  menu: () => { if (playing && maps.open) maps.open = false; else play(!playing); }, camera: () => { rig.next(); set.view = rig.view; save(); }, home: () => { party.home(); feel.calm(); car.fuel = 1; traffic.clear(car.pos.x, car.pos.z, 22); effects.resetCones(); rig.fresh = true; tip(canyon ? `At the ${world.home ? 'south' : 'north'} station` : 'Back at the start'); }, reset: () => { car.reset(); feel.calm(); traffic.clear(car.pos.x, car.pos.z, 22); effects.resetCones(); rig.fresh = true; },
  go: () => { if (!playing) play(true); }, up: () => paddle(1), down: () => paddle(-1),
  gearbox: () => { car.manual = set.manual = !set.manual; if (!car.manual && car.gear < 0) car.gear = 1; save(); drawSettings(); tip(set.manual ? 'Manual gearbox' : 'Automatic gearbox'); },
  car: () => { const all = ranked(), next = all[(all.findIndex(q => q.c.id === (coming ?? car.spec.id)) + 1) % all.length].c; tip(next.name); setCar(next.id); }, mute: () => { muted = !muted; tip(muted ? 'Sound off' : 'Sound on'); },
  wipers: () => { const i = WIPERS.findIndex(w => w[0] === set.wipers); set.wipers = wipers.mode = WIPERS[(i + 1) % WIPERS.length][0]; save(); drawSettings(); tip('Wipers: ' + WIPERS.find(w => w[0] === set.wipers)[1].toLowerCase()); },
  window: () => { pane.press(); tip(pane.moving ? pane.way > 0 ? 'Window opening' : 'Window closing' : 'Window stopped'); },
  door: () => swing(mySide()), doorPass: () => swing(mySide() === 'L' ? 'R' : 'L'),
  dome: () => flick('dome'), mapLight: () => flick(car.spec.eye[0] < 0 || !lights.has('mapR') ? 'mapL' : 'mapR'), leds: () => flick('ambient'), ledColor: () => flick('led'), ledBright: () => flick('ledBright'), stars: () => flick('stars'), hazard: () => flick('hazard'),
  lookUp: () => { if (rig.name !== 'cockpit' || !knobs?.overhead()) { tip(rig.name === 'cockpit' ? 'No lamps in this roof' : 'Switch to the driver’s seat to see the lights'); return; } if (above && rig.glance) rig.glance = false; else rig.glance = above = true; },
  glance: () => { if (rig.name === 'cockpit') { rig.glance = !rig.glance || above; above = false; } else tip('Switch to the driver’s seat to see the dash'); },
  music: () => { music.toggle(); dash.page = 'music'; tip(music.playing ? `Playing ${music.now?.title ?? ''}` : 'Music paused'); }, track: () => { music.go(1); tip(music.now?.title ?? ''); }, trackBack: () => { music.go(-1); tip(music.now?.title ?? ''); },
  race: () => races.key(), raceType: () => races.next(),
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
// What friends sound like must never cost the picture: an error in there would come back in every frame, and the game would stand still for as long as they are here.
let deaf = false; function hearFriends(dt, seat) { try { party.hear(dt, camera, seat, stage.covered, input.talk); } catch (e) { if (!deaf) console.error('Could not play friends\u2019 sound', e); deaf = true; } }
// Whether the car's own dials are in the picture. Leaning over to the screen they mostly are not, and need no drawing then.
const _sight = new T.Frustum(), _sightAs = new T.Matrix4(); let dialsOf, dials = [];
function dialsSeen() {
  if (dialsOf !== model) { dialsOf = model; dials = []; model.group.traverse(o => { if (o.isMesh && o.material === model.dials) dials.push(o); }); } if (!dials.length) return true;
  camera.updateMatrixWorld(); return dials.some(o => { o.updateWorldMatrix(true, false); if (!o.geometry.boundingBox) o.geometry.computeBoundingBox(); return _sight.setFromProjectionMatrix(_sightAs.multiplyMatrices(camera.projectionMatrix, camera.matrixWorldInverse).multiply(o.matrixWorld)).intersectsBox(o.geometry.boundingBox); });
}
function draw(near, far) { camera.near = near; camera.far = far; camera.updateProjectionMatrix(); renderer.render(scene, camera); }
const gauge = new Gauge($('gauge'));
// Light hanging in the air towards the sun, strongest when it stands low; and the cars near enough to matter to the motion blur, which leaves them sharp, ours first.
const ray = new T.Color(), sunray = () => { const low = 1 - Math.min(1, Math.max(0, stage.sun.position.y) * 1.25); return ray.copy(stage.sunlight).multiplyScalar(stage.shafts * (.012 + .075 * low)); };
// In the air or on its side a car no longer stands on the ground below it, so its box goes by the car itself.
function aloft(box, at, quat, s, back = 0) { const u = new T.Vector3(0, 1, 0).applyQuaternion(quat), f = new T.Vector3(0, 0, -1).applyQuaternion(quat), h = s.cgHeight + .1, y = at.y - u.y * h, off = y - box.y; if (off < .12 && u.dot(box.up) > .995) return box; return Object.assign(box, { x: at.x - u.x * h - f.x * back, y: y - f.y * back, z: at.z - u.z * h - f.z * back, up: u, fwd: f, height: s.height + .5 }); }
function moving(friends, k) {
  const p = model.group.position, f = _f.set(0, 0, -1).applyQuaternion(model.group.quaternion), back = model.mid ?? 0, up = (x, z) => world.normal(x, z, new T.Vector3()), list = [{ x: p.x - f.x * back, y: world.sample(p.x, p.z).h, z: p.z - f.z * back, yaw: Math.atan2(-f.x, -f.z), length: car.spec.length, width: car.spec.width + .2 + (model.doors?.ajar ?? 0) * 2, height: car.spec.height + .9, up: up(p.x, p.z) }]; aloft(list[0], p, model.group.quaternion, car.spec, back);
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
  while (bank >= STEP) { if (drawn) { car.hit = 0; car.hitAt = undefined; drawn = false; } car.step(races.hands(police.hands(drive))); races.keep(STEP); if (felt_) feel.road(STEP, car, wants); car.fuel = burn(car.fuel ?? 1, car, STEP); traffic.step(STEP, car, police.cars(party.others)); party.step(STEP); police.step(STEP); bank -= STEP; }
}
// Moves the world on to this moment, without drawing.
function advance(now) {
  const dt = Math.max(0, Math.min(.1, (now - seenAt) / 1000)); seenAt = now;
  input.inMenu = !playing; const state = input.update(dt, car.vel.length(), set);
  if (playing && maps.open) { const h = c => input.down.has(c), by = (h('Equal') || h('NumpadAdd') ? 1 : 0) - (h('Minus') || h('NumpadSubtract') ? 1 : 0) - input.look.y; if (by) maps.closer(by * 2.4 * dt); input.look.x = input.look.y = 0; }
  for (const e of input.events.splice(0)) if ((playing || e === 'menu' || e === 'car') && !(police.filming && e !== 'menu') && !(e === 'menu' && page.press('menu')) && !races.stops(e)) ACTIONS[e]?.();
  // A gear put in with the H-shifter means the driver wants to change gears by hand.
  if (playing && state.gate && state.gate !== wheel.gateWas && !car.manual) ACTIONS.gearbox(); wheel.gateWas = state.gate; car.rimTurn = playing && input.hands === 'wheel' ? Math.max(-set.wheelLock, Math.min(set.wheelLock, wheel.angle * 2)) * Math.PI / 360 : undefined;
  const rolling = playing || party.active, drive = playing ? state : rolling ? autopilot.drive(car, traffic, party.others, dt) : state;
  pane.update(dt, playing && (input.pane || knobs?.held?.do === 'window')); car.window = car.spec.netted ? .6 : pane.at; sound.winding = pane.moving;
  { const d = model.doors, w = d?.wanted; car.ajar = d?.ajar ?? 0; const shown = garage.ajar ? model : null; if (shown !== ajarFor) { ajarFor = shown; d?.set({ L: garage.ajar, R: garage.ajar }); party.changed(); } if (d && rolling && (w.L || w.R) && Math.abs(car.speed) > AWAY) { d.set({ L: false, R: false }); party.changed(); } } // whoever drives off shuts the doors; in the Garage its button works both
  if (rolling) {
    races.tick(dt); pump(now, drive); traffic.tidy(); if (car.pos.y < 0 && world.sea?.(car.pos.x, car.pos.z)) { car.reset(); rig.fresh = true; tip('Out of the water'); } party.send(now, drive);
    const v = car.speed; car.accel = dt > 0 ? (car.accel ?? 0) * .9 + (v - lastV) / dt * .1 : 0; lastV = v; if (document.hidden) drawn = true;
  } else last = Math.max(last, now);
  { const hold = weather.minutes; if (!rolling) weather.minutes = 0; weather.step(dt); weather.minutes = hold; } // the menu only hurries the weather along, so a choice made there shows at once; the clock waits
  world.slick = weather.slick; traffic.pace = weather.pace; return { dt, rolling, drive };
}
// What the menu itself needs for every picture: the page of the steering wheel, a controller that moves about in it, the line at the bottom and the clock.
function desk(now, dt) {
  page.tick(now); if (!input.capture) menu.pad(input.menuPad(), dt, opened); opened = false; if (wheel.main && !met) { met = true; if (menu.tab !== 'controls') menu.page('wheel'); } // someone with a wheel finds its page first
  const hint = page.shown ? page.keysLine(!!input.padName, !fingers.matches) : input.padName ? menu.clear ? 'Right stick  Turn     Left stick  Move     LB RB  Down, up     Triggers  Zoom     R3  Center     Y  Show menu' : 'LB RB  Change page     A  Select     B  Back     Right stick and triggers  Camera     Y  Hide menu' : menu.clear ? 'Drag  Turn     W A S D  Move     Q E  Down, up     Wheel  Zoom     R  Center     H  Show menu' : 'Esc  Drive     Drag and wheel  Camera     H  Hide menu'; if ($('pad').textContent !== hint) $('pad').textContent = hint;
  const [h12, min, half] = timeParts(weather.hour), clock = `${party.active ? 'Room ' + party.code + '   ' : ''}${h12}:${String(min).padStart(2, '0')} ${half}`; if ($('now').textContent !== clock) { $('now').textContent = clock; $('with').textContent = party.active ? `In room ${party.code}` : 'Make a room or join one'; }
}
let ajarFor = null, met = false; const fingers = matchMedia('(hover: none) and (pointer: coarse)');
// How fast it runs, for the frame rate shown in the corner and for the automatic resolution.
function timing(now, ms) {
  const card = clock.read(), began = performance.now(); if (pace.tick(ms, card)) shrink(); $('stats').hidden = set.stats !== 'on'; if (set.stats !== 'on') return began; counted++; spent += ms; if (card !== null) work = work ? work * .95 + card * .05 : card;
  if (now - statsAt > 500) { $('stats').textContent = `${Math.round(counted * 1000 / spent)} fps   processor ${busyMs.toFixed(1)} ms${work ? `   graphics ${work.toFixed(1)} ms` : ''}   ${post.scene.width} x ${post.scene.height}`; counted = spent = 0; statsAt = now; } return began;
}
let busyMs = 0;
function frame(now) {
  const watched = set.sizing || set.stats === 'on', began = watched ? timing(now, now - seenAt) : 0; $('stats').hidden ||= !watched; if (watched) clock.start(); try { paint(now); } finally { clock.stop(); } if (watched) busyMs = busyMs * .95 + (performance.now() - began) * .05;
}
function paint(now) {
  requestAnimationFrame(frame); const { dt, rolling, drive: state } = advance(now); if (rolling) press();
  // The page of the steering wheel covers the car completely. Nothing is drawn behind it then, which leaves all the time to the forces.
  if (!playing && !rolling && page.open()) { desk(now, dt); rig.fresh = post.fresh = true; return; }
  // Draw between physics steps so motion is smooth at any refresh rate. With a steering wheel the car may already be a little ahead of this picture: then it is drawn that much further back.
  const k = rolling ? (bank - (last - now) / 1000) / STEP : 1;
  model.group.position.lerpVectors(car.prevPos, car.pos, k); model.group.quaternion.slerpQuaternions(car.prevQuat, car.quat, k);
  if (trial) { const t = trial; trial = null; wearOutfit(model, t, gl); } if (!rolling) for (const w of car.wheels) if (w.front) { const to = garage.turned ? show.side * .4 : 0; w.steer += (to - w.steer) * (show.calm.matches ? 1 : 1 - Math.exp(-dt * 7)); w.prevSteer = w.steer; } const braking = rolling && (car.gear < 0 ? state.throttle : state.brake) > .05; car.braked = rolling ? car.gear < 0 ? state.throttle : state.brake : 0; model.update(car, braking, k, dt); if (model.doors) for (const h of model.doors.heard.splice(0)) sound.door(h); if (model.paddles?.clicked) { model.paddles.clicked = false; sound.click(); } const seated_ = playing ? rig.name === 'cockpit' : show.inside; cabinLights(now, dt, seated_); model.setInside(seated_, seated_ && playing ? seatOf(car.spec, set, seat) : null, playing && set.rimless === 'on', set.driver !== 'off' && !(seated_ && !playing)); // nobody sits in the way while the cabin is looked at in the Garage
  model.outfit?.watch(camera.position, seated_); if (model.steering) model.steering.visible = !(playing && rig.name === 'cockpit' && set.rimless === 'on');

  others.lamps.value = stage.beams ?? 0; others.eye.copy(camera.position); stage.light(weather, dt, set.lights, model.group, car, camera.position); if (playing) show.mix = 0; else show.shine(G, model.group, stage.dark, stage.covered); // the Garage's lamps stay in the Garage
  const friends = police.place(k, dt, camera, party.place(k, dt, camera)); others.update(traffic, k, rolling ? dt : 0, friends);

  for (const f of friends) if (f.model.doors?.heard.length) { const away = f.model.group.position.distanceTo(camera.position); for (const h of f.model.doors.heard.splice(0)) sound.door(h, 1 / (1 + (away / 5) ** 2)); }
  underglow([model, ...friends.map(f => f.model)], camera.position, stage.dark, stage.covered);

  { const cars = [model, ...friends.map(f => f.model)]; aglow(stage.glows, cars, camera.position, Math.max(stage.dark, stage.covered)); const warn = cars.filter((m, i) => m.shell && m.group.visible && (i ? friends[i - 1].lamps?.hazard : lights.get('hazard'))).map(m => ({ id: m.spec.id, shell: m.shell })); if (warn.length) hazards(stage.glows, warn, camera.position, stage.dark, now / 1000); }
  effects.flames.update(dt, [{ car, group: model.group }, ...friends.map(f => ({ car: f.car, group: f.model.group }))], stage.dark);
  if (rolling) {
    const struck = effects.update(dt, car, weather.wet * (1 - stage.covered), traffic.list, friends), seat = playing && rig.name === 'cockpit';
    drawn = true; if (car.hit > 1) { sound.hit(car.hit); rig.shake = Math.min(1.5, car.hit / 6); input.rumble(car.hit / 10 * set.rumble, .5 * set.rumble, 180); } else if (struck) sound.hit(Math.min(4, struck * .25));
    if (now - rumbleAt > 60 && set.rumble) {
      rumbleAt = now; const rough = car.wheels.some(w => w.grounded && !w.paved) ? Math.min(.35, car.vel.length() * .02) : 0;
      if (rough + car.slideSound > .1) input.rumble(rough * set.rumble, (car.slideSound * .35 + rough) * set.rumble);
    }
    if (sound.toneTaste !== set.tone) sound.setTone(set.tone); sound.crackle = set.crackle; sound.hard = set.bangs; sound.update(car, seat, muted || away ? 0 : set.volume * music.room, stage.covered); sound.traffic(traffic, camera, dt, stage.covered, seat, friends.map(f => f.sound), set.trafficSound);
    sound.town(canyon ? world.urban(car.pos.x, car.pos.z) * .8 : 1 - Math.min(1, Math.max(0, (Math.hypot(car.pos.x - world.pad.x, car.pos.z - world.pad.z) - 110) / 420)), stage.covered, seat); sound.rainLevel = set.rainSound; if (ears) { sound.echoes = set.canyonEcho; sound.canyon(ears.look(car.pos), _right.setFromMatrixColumn(camera.matrixWorld, 0), dt, stage.covered, seat, car.window ?? 0); } sound.weather(weather.now, weather.wet, car.vel.length(), stage.covered, seat, weather.thunder(dt)); hearFriends(dt, seat);
  }
  races.show(playing); reach(dt); if (playing) {
    rig.panel = rig.name === 'cockpit' ? above ? knobs?.overhead() ?? null : dash.panel() : null; rig.aim = !!(knobs?.over || knobs?.held); rig.busy = !!knobs?.held; rig.update(dt, car, model.group, input, set, world); police.film(dt, camera); if (rig.going && knobs && !knobs.held && Math.abs(input.mouse.x) + Math.abs(input.mouse.y) > .02) knobs.over = null; dash.went(Math.abs(car.speed), dt);
    gauge.turn(car); maps.update(now, set.minimap !== 'off', mine, theirs);
    if (now - hudAt > 33) {
      hudAt = now; party.hud(); const mph = Math.round(Math.abs(car.speed) * 2.23694), gear = car.gear < 0 ? 'R' : car.manual ? car.gear : 'D' + car.gear;
      gauge.draw(car, mph); $('gauge').hidden = rig.name === 'cockpit'; // the car's own dials show it
      if (rig.name === 'cockpit' && dialsSeen()) model.drawCluster(car, mph, gear);
    }
  } else { // the player's own camera behind the menu
    show.update(dt, camera, model.group, world, input.pad(), menu.clear, menu.tab === 'showroom' ? .75 : .4, car.spec); if (!show.inside) inTube(camera.position, model.group.position, world); else if (now - hudAt > 33) { hudAt = now; model.drawCluster?.(car, 0, 'N'); }
    rig.fresh = true; if (party.active && now - hudAt > 400) { hudAt = now; party.draw(); }
    desk(now, dt);
  }
  stage.follow(model.group.position, 1.2); police.shine(camera);
  { const g = model.group, f = new T.Vector3(0, 0, -1).applyQuaternion(g.quaternion), s = car.spec, back = model.mid ?? 0; carShade.place.value.set(g.position.x - f.x * back, world.sample(g.position.x, g.position.z).h, g.position.z - f.z * back, Math.atan2(-f.x, -f.z)); carShade.size.value.set(s.width / 2, s.length / 2, s.stands ? (s.stands[0] + s.stands[1]) / 2 : s.track / 2, s.wheelbase / 2); }
  effects.flames.without(() => stage.reflect(model.group.position, model.group, (QUALITY[set.quality] ?? QUALITY.high)[4], dt, model.light)); // a backfire would flash up in everything that mirrors, such as chrome badges
  model.setNight?.(stage.dark, stage.covered); if (!playing) drawSongs(); const loud = muted || away ? 0 : 1; if (loud !== music.car || set.musicVolume !== music.boost) music.level(loud, set.musicVolume); music.speakers?.update(car.spec.id, playing && rig.name === 'cockpit', car.window ?? 0, set.speakers); music.tone?.update(set, Math.abs(car.speed)); if (!playing || rig.name === 'cockpit') dash.update(now, weather.hour); camera.updateMatrixWorld(); stage.highway.look(camera); stage.finish(camera, post.scene.height, dt, weather, others.glints);
  { // glass, wipers and mirrors
    const inside = playing && rig.name === 'cockpit', now = weather.now, falls = Math.max(now.rain, now.snow * .7) * (1 - stage.covered), was = wipers.strokes; if (playing) wipers.update(dt, falls, now.snow > now.rain, car.vel.length());
    cabin.update(wipers, playing ? dt : 0, car.vel.length(), inside, stage.dark); if (inside && wipers.strokes !== was) sound.wipe(wipers.water, wipers.length);
    if (inside) { camera.updateMatrixWorld(); stage.highway.plainly(() => effects.flames.mirrored(() => cabin.reflect(scene, camera, seatOf(car.spec, set, seat).setZ(seat.z - (model.mid ?? 0)), stage.glows, set.quality === 'ultra'))); }
  }
  // Street lamps, headlights and tunnel lamps light the smoke too.
  effects.smokiness = set.smoke; effects.light.value = Math.max(stage.haze, .3) * (1 - stage.covered) + .95 * stage.covered; effects.sun.value.copy(stage.sun.position).normalize().transformDirection(camera.matrixWorldInverse); post.begin(); if (rig.fresh) post.fresh = true;
  // From the driver's seat, draw the world first and then the cabin over it: far hills and close buttons both stay crisp.
  for (const g of [model.glass, model.side]) if (g) g.depthWrite = !seated_; // seen from outside the windows count as part of the car, so the motion blur leaves them sharp
  if (model.mats?.Banner) model.mats.Banner.visible = !seated_; // a sun strip would hide half the road from the seat
  if (seated_) {
    effects.flames.without(() => hollow(() => draw(.5, 40000))); post.mirror(camera, scene.fog.color, weather.wet); post.air(camera, dt, stage.sun.position, sunray(), playing ? set.blur : 0, moving(friends, k)); post.resume(); effects.flames.draw(renderer, camera, stage.glows); cabin.grab(post.scene); renderer.autoClear = false; renderer.shadowMap.autoUpdate = false; renderer.clearDepth(); const sky = scene.background; scene.background = null; scene.children.forEach(o => { if (!o.isLight && o !== model.group) { o.userData.was = o.visible; o.visible = false; } });
    draw(.04, 20); scene.children.forEach(o => { if (!o.isLight && o !== model.group) o.visible = o.userData.was; }); scene.background = sky; renderer.autoClear = true; renderer.shadowMap.autoUpdate = true;
  } else { effects.flames.without(() => draw(playing ? rig.near ?? .3 : .3, 40000)); post.mirror(camera, scene.fog.color, weather.wet); post.air(camera, dt, stage.sun.position, sunray(), playing ? set.blur : 0, moving(friends, k)); if (effects.flames.burning) { post.resume(); effects.flames.draw(renderer, camera, stage.glows); } }
  if (party.active) { camera.updateMatrixWorld(); party.names(camera, playing); }
  if (music.tube.frame) { camera.updateMatrixWorld(); dash.layVideo(camera, playing && rig.name === 'cockpit'); } post.hole(music.tube.frame ? dash.hole : null, camera);
  post.finish(dt, set.brightness * (1 + weather.white * (1 - stage.dark) * (1 - stage.covered)), camera, playing && rig.name === 'cockpit');
}

resize(); await (first = setCar(set.car)); while (!stage.follow(car.pos, 40)) await new Promise(r => setTimeout(r)); // finish the scenery around the start before showing it
try { const code = sessionStorage.getItem('for-a-ride-room'); if (code) { sessionStorage.removeItem('for-a-ride-room'); party.join(code, false); } } catch { /* no storage, no joining again */ }
await rehearse({ renderer, scene, camera, target: () => post.scene, highway: stage.highway, model, more: [...cabin.mirrors.map(m => [m.mesh.geometry, m.m]), [new T.BoxGeometry(), MASK], ...knobs?.mesh ? [[knobs.mesh.geometry, knobs.mat], [model.leds.strips.geometry, model.leds.tube]] : []], alone: [...post.later, cabin.copy.material, ...effects.flames.all] }); // what is only seen later: tunnels, rain, fire, mirrors
window.ride = { races, police, change, garage, show, menu, maps, ears, KINDS, party, gauge, autopilot, car, input, force, feel, rig, set, effects, renderer, stage, post, world, traffic, others, weather, music, dash, cabin, wipers, pane, sound, scene, camera, lights, get hand() { return knobs; }, get model() { return model; } }; // handy for testing from the console
requestAnimationFrame(frame);
if (__VERSION__) party.game.updates = watch(__VERSION__, changes);
trouble.tell = () => party.game.updates?.hint(); // a file that is gone may mean that this page is an old one
// The other cars' files, in the order the change-car button goes through them, so that changing cars stays quick.
setTimeout(() => { const all = ranked().map(q => q.c.id), i = all.indexOf(car.spec.id); ahead([...all.slice(i + 1), ...all.slice(0, i)].flatMap(id => [modelFile(id), ...soundFiles(voiceOf({ id, look: set.looks[id] }))])); }, 3e3);
