import * as T from 'three';
import { CameraRig } from './camera.js';
import { CARS, DEFAULT_MODS, ENGINES, fit, horsepower, MODS } from './cars.js';
import { CarModel } from './carModel.js';
import { hasModel, loadModels, RealCar } from './realCar.js';
import { CONTROL_LIST, Input } from './input.js';
import { Effects } from './effects.js';
import { carShade, loadKit } from './highway.js';
import { buildScene } from './scene.js';
import { Post } from './post.js';
import { prepare, Sound } from './audio.js';
import { Traffic } from './traffic.js';
import { loadTraffic, TrafficModel } from './trafficModel.js';
import { clock, Weather, WEATHERS } from './weather.js';
import { DEFAULT_TUNE, STEP, Vehicle } from './vehicle.js';
import { World } from './world.js';

const $ = id => document.getElementById(id), STORE = 'for-a-ride-settings';
const DEFAULTS = {
  car: 'm4', manual: false, view: 0, quality: 'high', volume: .7, rumble: 1, deadzone: .1, curve: 1.6,
  distance: 6.2, height: 2.5, chaseFov: 58, follow: 6, seatHeight: 0, seatBack: 0, cockpitFov: 66, shake: 1, brightness: 1, traffic: 1, hour: 15, minutes: 48, weather: 'auto', lights: 'auto', ...DEFAULT_TUNE,
};
const set = { ...DEFAULTS, mods: structuredClone(DEFAULT_MODS) };
try { Object.assign(set, JSON.parse(localStorage.getItem(STORE))); } catch { /* storage may be blocked */ }
const save = () => { try { localStorage.setItem(STORE, JSON.stringify(set)); } catch { /* same */ } };

// Each car starts in a random colour from its own list.
const paints = Object.fromEntries(CARS.map(c => [c.id, c.paints[Math.floor(Math.random() * c.paints.length)]]));
function fitted(id) { const base = CARS.find(c => c.id === id) ?? CARS[0]; return { ...fit(base, set.mods[base.id]), paint: paints[base.id] }; }

const canvas = $('view');
const renderer = new T.WebGLRenderer({ canvas, antialias: false, powerPreference: 'high-performance' });
renderer.shadowMap.enabled = true; renderer.shadowMap.type = T.PCFShadowMap;
const camera = new T.PerspectiveCamera(60, 1, .3, 40000);

const [kit, vehicles] = await Promise.all([loadKit(), loadTraffic(), loadModels()]);
const world = new World(), stage = buildScene(renderer, world, kit), { scene } = stage;
const effects = new Effects(scene, world), post = new Post(renderer), input = new Input(canvas), sound = new Sound(), rig = new CameraRig(camera);
const car = new Vehicle(fitted(set.car), world, set);
const weather = new Weather(); weather.hour = set.hour; weather.minutes = +set.minutes; weather.choose(set.weather, true);
const traffic = new Traffic(world), others = new TrafficModel(scene, vehicles, stage.glows); traffic.amount = set.traffic;
car.manual = set.manual; rig.view = set.view % 3 || 0;
let model, playing = false, muted = false;

const QUALITY = { low: [.75, 1024, 0, 0, 0], medium: [1, 2048, 1, 4, 1], high: [1.5, 2048, 1, 4, 2], ultra: [2, 4096, 1, 4, 3] }; // picture scale, shadow detail, tree shadows, edge smoothing, sides of the reflection retaken per frame
function resize() {
  const [ratio, shadow, trees, smooth] = QUALITY[set.quality] ?? QUALITY.high;
  renderer.setPixelRatio(ratio < 1 ? ratio : Math.min(devicePixelRatio, ratio)); renderer.setSize(innerWidth, innerHeight, false);
  camera.aspect = innerWidth / innerHeight; camera.updateProjectionMatrix();
  post.setSize(renderer.domElement.width, renderer.domElement.height, smooth);
  effects.scale.value = renderer.domElement.height;
  if (stage.sun.shadow.mapSize.x !== shadow) { stage.sun.shadow.mapSize.set(shadow, shadow); stage.sun.shadow.map?.dispose(); stage.sun.shadow.map = null; }
  stage.highway.setShadows(!!trees);
}
addEventListener('resize', resize);

function setCar(id) {
  const spec = fitted(id), here = { x: car.pos.x, z: car.pos.z, yaw: 0 };
  const f = new T.Vector3(0, 0, -1).applyQuaternion(car.quat); here.yaw = Math.atan2(-f.x, -f.z);
  if (model) { scene.remove(model.group); model.dispose(); }
  car.setSpec(spec); car.place(here); model = new (hasModel(spec.id) ? RealCar : CarModel)(spec); scene.add(model.group);
  sound.setCar(spec); prepare(spec.id); set.car = spec.id; save(); rig.fresh = true;
  document.querySelectorAll('#cars button').forEach(b => b.setAttribute('aria-pressed', b.dataset.id === spec.id));
  drawGarage();
}

function drawGarage() {
  const s = car.spec, m = s.mods;
  $('garage').innerHTML = `<p id="figures">${horsepower(s)} hp, ${Math.round(s.mass * 2.2046).toLocaleString('en-US')} lb</p>`
    + `<label class="row">Engine<select id="g-engine">${ENGINES.map((e, i) => `<option value="${i}"${i === m.engine ? ' selected' : ''}>${e}</option>`).join('')}</select></label>`
    + MODS.map(([id, label, note]) => `<label class="part"><input type="checkbox" id="g-${id}"${m[id] ? ' checked' : ''}><span>${label}<small>${note}</small></span></label>`).join('')
    + `<label class="row">Color<input type="color" id="g-paint" value="#${s.paint.toString(16).padStart(6, '0')}"></label><button id="g-random">Random color</button>`;
}

// Menu.
function paintCar(hex) { paints[car.spec.id] = car.spec.paint = hex; model.setPaint(hex); }
$('garage').oninput = e => { if (e.target.id === 'g-paint') paintCar(parseInt(e.target.value.slice(1), 16)); };
$('garage').onchange = e => {
  const id = e.target.id.slice(2), m = set.mods[car.spec.id];
  if (id === 'paint') return;
  m[id] = id === 'engine' ? +e.target.value : e.target.checked;
  setCar(car.spec.id); $(e.target.id)?.focus();
};
$('garage').onclick = e => { if (e.target.id === 'g-random') { paintCar(Math.floor(Math.random() * 0xffffff)); drawGarage(); $('g-random').focus(); } };
$('cars').innerHTML = CARS.map(c => `<button data-id="${c.id}"><b>${c.name}</b><small>${c.note}</small></button>`).join('');
$('cars').onclick = e => { const b = e.target.closest('button'); if (b) setCar(b.dataset.id); };
$('keys').innerHTML = CONTROL_LIST.map(r => `<tr>${r.map(x => `<td>${x}</td>`).join('')}</tr>`).join('');
const FIELDS = [
  ['Handling'], ['realism', 'Realism', 0, 1, .05], ['grip', 'Grip', .6, 1.6, .05], ['drift', 'Drift help', 0, 1.3, .05], ['steering', 'Steering speed', .5, 2, .05], ['stiffness', 'Suspension stiffness', .6, 2, .05], ['power', 'Power', .5, 2, .05],
  ['Time of day'], ['hour', 'Time', 0, 23.75, .25],
  ['Traffic'], ['traffic', 'Amount (0 is an empty road)', 0, 2, .1],
  ['Chase view'], ['distance', 'Distance', 3.5, 12, .1], ['height', 'Height', 1.2, 6, .1], ['chaseFov', 'Field of view', 40, 90, 1], ['follow', 'Follow speed', 2, 14, .5],
  ['First-person view'], ['seatHeight', 'Seat height', -.12, .15, .01], ['seatBack', 'Seat back', -.2, .25, .01], ['cockpitFov', 'Field of view', 45, 100, 1],
  ['Controller'], ['deadzone', 'Stick dead zone', 0, .35, .01], ['curve', 'Steering softness', 1, 3, .1], ['rumble', 'Rumble', 0, 1, .1],
  ['General'], ['brightness', 'Brightness', .5, 1.6, .05], ['volume', 'Volume', 0, 1, .05], ['shake', 'Camera shake', 0, 2, .1],
];
const show = (id, v) => id === 'hour' ? clock(v) : v;
function drawSettings() {
  const pick = (id, label, opts) => `<label>${label}<select id="s-${id}">${opts.map(([v, t]) => `<option value="${v}"${String(set[id]) === v ? ' selected' : ''}>${t}</option>`).join('')}</select></label>`;
  $('settings').innerHTML = pick('manual', 'Gearbox', [['false', 'Automatic'], ['true', 'Manual']]) + pick('quality', 'Graphics', ['low', 'medium', 'high', 'ultra'].map(q => [q, q[0].toUpperCase() + q.slice(1)])) + pick('weather', 'Weather', WEATHERS) + pick('minutes', 'A full day lasts', [['0', 'Time stands still'], ['24', '24 minutes'], ['48', '48 minutes'], ['96', '96 minutes'], ['1440', '24 hours']]) + pick('lights', 'Headlights', [['auto', 'Automatic'], ['on', 'On'], ['off', 'Off']])
    + FIELDS.map(([id, label, min, max, step]) => label ? `<label>${label}<input type="range" id="s-${id}" min="${min}" max="${max}" step="${step}" value="${set[id]}"><output>${show(id, set[id])}</output></label>` : `<h2>${id}</h2>`).join('')
    + '<button id="defaults">Reset settings</button>';
}
$('settings').oninput = e => {
  const id = e.target.id.slice(2);
  if (id === 'manual') car.manual = set.manual = e.target.value === 'true';
  else if (id === 'quality') { set.quality = e.target.value; resize(); }
  else if (id === 'weather') { set.weather = e.target.value; weather.choose(set.weather); }
  else if (id === 'minutes') weather.minutes = set.minutes = +e.target.value;
  else if (id === 'lights') set.lights = e.target.value;
  else { set[id] = +e.target.value; if (id === 'hour') weather.hour = set.hour; if (id === 'traffic') traffic.amount = set.traffic; e.target.nextElementSibling.value = show(id, set[id]); }
  save();
};
$('settings').onclick = e => { if (e.target.id !== 'defaults') return; Object.assign(set, DEFAULTS, { car: set.car, view: set.view }); car.manual = set.manual; traffic.amount = set.traffic; weather.hour = set.hour; weather.minutes = set.minutes; weather.choose(set.weather); save(); drawSettings(); resize(); };
drawSettings();

let tipTimer;
function tip(text, ms = 2200) { $('tip').textContent = text; $('tip').style.opacity = 1; clearTimeout(tipTimer); tipTimer = setTimeout(() => { $('tip').style.opacity = 0; }, ms); }
function play(on) {
  playing = on; $('menu').hidden = on; $('hud').hidden = !on;
  if (on) { sound.start(car.spec, set.volume); document.activeElement?.blur(); tip(input.padName ? 'Menu button to pause' : 'W A S D to drive, Space for handbrake, Esc for menu', 5000); }
  else { set.hour = Math.round(weather.hour * 4) / 4 % 24; save(); drawSettings(); sound.pause(); $('drive').textContent = 'Keep driving'; $('drive').focus(); }
}
$('drive').onclick = () => play(true);
input.onBlur = () => { if (playing) play(false); };

const ACTIONS = {
  menu: () => play(!playing), camera: () => { rig.next(); set.view = rig.view; save(); }, reset: () => { car.reset(); traffic.clear(car.pos.x, car.pos.z, 22); effects.resetCones(); rig.fresh = true; },
  up: () => { if (!playing) play(true); else if (car.manual) car.shiftBy(1); }, down: () => { if (car.manual) car.shiftBy(-1); },
  gearbox: () => { car.manual = set.manual = !set.manual; if (!car.manual && car.gear < 0) car.gear = 1; save(); drawSettings(); tip(set.manual ? 'Manual gearbox' : 'Automatic gearbox'); },
  car: () => { setCar(CARS[(CARS.findIndex(c => c.id === car.spec.id) + 1) % CARS.length].id); tip(car.spec.name); }, mute: () => { muted = !muted; tip(muted ? 'Sound off' : 'Sound on'); },
};

function draw(near, far) { camera.near = near; camera.far = far; camera.updateProjectionMatrix(); renderer.render(scene, camera); }
let last = performance.now(), bank = 0, lastV = 0, hudAt = 0, rumbleAt = 0, spin = 0;
function frame(now) {
  requestAnimationFrame(frame);
  const dt = Math.max(0, Math.min(.1, (now - last) / 1000)); last = now;
  const state = input.update(dt, car.vel.length(), set);
  for (const e of input.events.splice(0)) if (playing || ['menu', 'up', 'car'].includes(e)) ACTIONS[e]?.();
  if (playing) {
    bank += dt; car.hit = 0;
    while (bank >= STEP) { car.step(state); traffic.step(STEP, car); bank -= STEP; }
    const v = car.speed; car.accel = dt > 0 ? (car.accel ?? 0) * .9 + (v - lastV) / dt * .1 : 0; lastV = v;
  }
  // Draw between physics steps so motion is smooth at any refresh rate.
  const k = playing ? bank / STEP : 1;
  model.group.position.lerpVectors(car.prevPos, car.pos, k); model.group.quaternion.slerpQuaternions(car.prevQuat, car.quat, k);
  const braking = playing && (car.gear < 0 ? state.throttle : state.brake) > .05; model.update(car, braking, k, dt); model.setInside(playing && rig.name === 'cockpit');

  // The menu only hurries the weather along, so a choice made there shows at once; the clock waits.
  { const hold = weather.minutes; if (!playing) weather.minutes = 0; weather.step(dt); weather.minutes = hold; }
  others.lamps.value = stage.beams ?? 0; others.eye.copy(camera.position); world.slick = weather.slick; traffic.pace = weather.pace; stage.light(weather, dt, set.lights, model.group, car);
  others.update(traffic, k, playing ? dt : 0);

  if (playing) {
    const struck = effects.update(dt, car, weather.wet * (1 - stage.covered), traffic.list);
    if (car.hit > 1) { sound.hit(car.hit); rig.shake = Math.min(1.5, car.hit / 6); input.rumble(car.hit / 10 * set.rumble, .5 * set.rumble, 180); } else if (struck) sound.hit(Math.min(4, struck * .25));
    if (now - rumbleAt > 60 && set.rumble) {
      rumbleAt = now; const rough = car.wheels.some(w => w.grounded && !w.paved) ? Math.min(.35, car.vel.length() * .02) : 0;
      if (rough + car.slideSound > .1) input.rumble(rough * set.rumble, (car.slideSound * .35 + rough) * set.rumble);
    }
    sound.update(car, rig.name === 'cockpit', muted ? 0 : set.volume, stage.covered); sound.traffic(traffic, camera, dt, stage.covered, rig.name === 'cockpit');
    sound.weather(weather.now, weather.wet, car.vel.length(), stage.covered, rig.name === 'cockpit', weather.thunder(dt));
    rig.update(dt, car, model.group, input, set, world);
    if (now - hudAt > 33) {
      hudAt = now; const mph = Math.round(Math.abs(car.speed) * 2.23694), gear = car.gear < 0 ? 'R' : car.manual ? car.gear : 'D' + car.gear, r = Math.min(1, car.rpm / car.spec.redline);
      $('speed').textContent = mph; $('gear').textContent = gear; $('revs').firstElementChild.style.transform = `scaleX(${r})`; $('revs').classList.toggle('high', r > .92);
      if (rig.name === 'cockpit') model.drawCluster(car, mph, gear);
    }
  } else { // slow turn around the car behind the menu
    spin += dt * .15; const p = model.group.position, wide = innerWidth > 800 ? 1 : 0;
    camera.position.set(p.x + Math.sin(spin + 2.4) * 6.6, p.y + 1.1, p.z + Math.cos(spin + 2.4) * 6.6); camera.up.set(0, 1, 0); camera.lookAt(p.x, p.y + .1, p.z);
    camera.position.y = Math.max(camera.position.y, world.sample(camera.position.x, camera.position.z).h + .5);
    camera.translateX(-1.3 * wide); if (camera.fov !== 50) { camera.fov = 50; camera.updateProjectionMatrix(); }
    rig.fresh = true;
    $('pad').textContent = input.padName ? 'Controller ready. Press A or ✕ to drive.' : 'No controller found yet. Press any button on it, or use the keyboard.';
  }
  stage.follow(model.group.position, 1.2);
  { const g = model.group, f = new T.Vector3(0, 0, -1).applyQuaternion(g.quaternion), s = car.spec; carShade.place.value.set(g.position.x, world.sample(g.position.x, g.position.z).h, g.position.z, Math.atan2(-f.x, -f.z)); carShade.size.value.set(s.width / 2, s.length / 2, s.track / 2, s.wheelbase / 2); }
  stage.reflect(model.group.position, model.group, (QUALITY[set.quality] ?? QUALITY.high)[4]);
  model.setNight?.(stage.dark); stage.finish(camera, renderer.domElement.height, dt, weather, others.glints);
  effects.light.value = stage.haze * (1 - .8 * stage.covered); post.begin(); if (rig.fresh) post.fresh = true;
  // From the driver's seat, draw the world first and then the cabin over it: far hills and close buttons both stay crisp.
  if (playing && rig.name === 'cockpit') {
    draw(.5, 40000); renderer.autoClear = false; renderer.shadowMap.autoUpdate = false; renderer.clearDepth(); const sky = scene.background; scene.background = null; scene.children.forEach(o => { if (!o.isLight && o !== model.group) { o.userData.was = o.visible; o.visible = false; } });
    draw(.04, 20); scene.children.forEach(o => { if (!o.isLight && o !== model.group) o.visible = o.userData.was; }); scene.background = sky; renderer.autoClear = true; renderer.shadowMap.autoUpdate = true;
  } else draw(.3, 40000);
  post.finish(dt, set.brightness * (1 + weather.white * (1 - stage.dark) * (1 - stage.covered)));
}

setCar(set.car); resize(); while (!stage.follow(car.pos, 40)) await new Promise(r => setTimeout(r)); // finish the scenery around the start before showing it
window.ride = { car, input, rig, set, effects, renderer, stage, post, world, traffic, others, weather, scene, camera, get model() { return model; } }; // handy for testing from the console
requestAnimationFrame(frame);
