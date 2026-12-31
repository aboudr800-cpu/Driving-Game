// Saves cars as the game draws them, without upgrades, as <id>.glb and <id>.json: nodes body, steering_wheel and, for FL, FR, RL, RR,
// wheel_* (origin at the hub) and caliper_*; and doorL, doorR, strapL, strapR (origin at the hinge or the pin), cut out of the body as the game cuts them when one is opened. Metres, y up, -z forward, ground at y = 0, the middle between the axles at the origin.
//   npm run dev, then: node tools/unreal/export_car.cjs <all | id,id,...> [folder] [address]
// m4+apex: the M4 with its Apex body kit, as m4_apex.glb. all: every car, and every kit there is.
// What moves in and around the cabin is cut free too: wiper0, wiper1, mirror0 to 2 (left, middle, right), window (the driver's), paddle0 and paddle1 (left, right; origin at the hinge), btn<n> (what a button of cabinButtons.json moves; origin at its pivot),
// sym<n> (its symbol, to be lit from behind), strips (the lines of light, a material for each) and stars. `cabin` in the .json says what each hangs on and how it moves; places there are in the same measure as the meshes.
// The models are those of the branch the dev server runs from.
const { chromium } = require('playwright'), fs = require('node:fs'), path = require('node:path');
const POLICE = ['viper', 'charger', 'explorer']; // the police's own cars: part of `all`, or `police` for these alone; their lights are the materials CopRed and CopBlue
const ALL = ['m4', 'svj', 'trackhawk', 'mclaren', 'gt2rs', 'nismo', 'rx7', 'nascar', 'gtd', 'huracan'];

async function bake(what) {
  const [id, kit] = what.split('+');
  const { GLTFExporter } = await import('/@id/three/examples/jsm/exporters/GLTFExporter.js'), source = (await import('/src/realCar.js?raw')).default;
  const table = name => Function('return ' + source.match(new RegExp(`${name} = (\\{[^{}]*\\})`))[1])();
  const SECOND = table('SECOND'), WHERE = table('WHERE'), CALIPER = table('CALIPER'), at0 = source.indexOf('const YELLOW'), { ACCENT, KINDS } = Function(source.slice(at0, source.indexOf('\n};', at0) + 3) + '; return { ACCENT, KINDS: [YELLOW, STITCH, SEATS, VIVID] }')();
  const cop = ['viper', 'charger', 'explorer'].includes(id) && await import('/src/police/policeCar.js'), own_ = cop && await cop.makePoliceCar(id); // not one of the player's cars, so the game makes one on the side
  const model = own_ || window.ride.model, car = own_ ? new window.ride.car.constructor(cop.spec(id), window.ride.car.world) : window.ride.car; // with its own wheelbase, or its wheels would stand where the player's are
  if (own_) own_.lights.group.removeFromParent(); const spec = car.spec, root = model.group, data = model.model; if (spec.id !== id || !data) throw new Error('the game shows ' + spec.id);
  model.setPaint(spec.paints[0]); model.update(car, false, 1, .016); // sets the wheels where they belong
  root.position.set(0, 0, 0); root.quaternion.identity(); root.updateMatrixWorld(true);
  const Vec = root.position.constructor, Group = root.constructor, Physical = model.glass.constructor, parts = new Map(data.parts.map(p => [p.geo, p])), meshes = [];
  // A body kit takes the place of some of the car's own triangles, and brings parts of its own.
  try { (await import('/src/interior.js')).undress(model); } catch {} // the cabin as the model has it, not in one of the game's colors: those are shaders of its own
  const seen = new Set(); root.traverse(o => { if (o.visible) seen.add(o); }); // what the kit hides stays out; what the game itself hides, such as the cabin seen from far off, does not
  if (kit && kit !== 'twin') { const K = await import('/src/kits.js'); await K.loadBodyKit(kit, true); const own = new K.BodyKit(model, kit, true); model.outfit = { ...(model.outfit ?? {}), busy: null, now: null, kit: own }; root.updateMatrixWorld(true); }
  // The doors, cut free but still shut. Whatever else is drawn on them in the game, such as strips of light, is no part of the model and stays away.
  const D = model.doors; if (D) { D.asked = null; if (!await D.ready()) throw new Error('no doors'); D.place(true); root.updateMatrixWorld(true); }
  const keyOf = new Map(Object.entries(model.mats).map(([k, m]) => [m, k])), extra = new Map();
  root.traverse(o => { if (!o.isMesh || seen.has(o) && !o.visible) return; let of = o.geometry; for (let up; (up = of.userData.cut?.of) && up !== of; ) of = up; const from = of.userData.from, whole = from ? data.parts[from.part] : of !== o.geometry && parts.get(of); if (whole) parts.set(o.geometry, whole); if (o.name === 'door made') parts.set(o.geometry, { geo: o.geometry, group: 'body', mat: keyOf.get(o.material) }); const name = o.name.match(/^kit (.*)/)?.[1]; if (name && name !== 'contact') { const own = keyOf.get(o.material); if (!own) extra.set('kit_' + name, o.material); parts.set(o.geometry, { geo: o.geometry, group: 'body', mat: own ?? 'kit_' + name }); } if (parts.has(o.geometry)) meshes.push(o); });
  // The buttons: which triangles of which part of the model belong to which of them.
  const cabin = { hangs: {}, buttons: [] }, shellAt = model.shell?.position, grab = async f => { try { return (await import(/* @vite-ignore */ f)); } catch { return null; } }, BT = own_ ? [] : (await grab('/src/cabinButtons.json'))?.default[id] ?? [], FIT = own_ ? null : (await grab('/src/cabinFittings.js'))?.fittings(id), taken = new Map(), signs = new Map(), at_ = (p, k) => p * 1e7 + k;
  if (FIT && model.fittings) { parts.set(model.fittings.geometry, { geo: model.fittings.geometry, group: 'body', mat: 'cabin_fittings' }); extra.set('cabin_fittings', model.fittings.material); }
  const mustOwn = new Map(), runs = l => { const o = []; for (let i = 0; i < l.length; i += 2) for (let k = 0; k < l[i + 1]; k++) o.push(l[i] + k); return o; };
  BT.forEach((b, i) => { const me = { do: b.do, at: b.at, n: b.n, wide: b.wide }; cabin.buttons.push(me); if (b.move) { Object.assign(me, { how: b.move.how, pivot: b.move.pivot, axis: b.move.axis, still: !!b.cap?.still }); for (const [q, ...l] of b.move.parts ?? []) for (const k of runs(l)) { const key = at_(q, k); if (taken.has(key)) me.with = taken.get(key); else taken.set(key, i); } }
    const own = FIT?.keys[i]; if (own) { if (b.move && !b.cap.still) mustOwn.set(i, own.corners); me.fitted = true; } else if (b.symbol) { const [q, ...l] = b.symbol; for (const k of runs(l)) signs.set(at_(q, k), i); } });
  const ownerOf = (p, g, k) => { if (p.mat === 'cabin_fittings') { const c = g.index.array[k * 3]; for (const [i, [a, b]] of mustOwn) if (c >= a && c < b) return i; return -1; } const q = data.parts.indexOf(p); return q < 0 ? -1 : taken.get(at_(q, g.userData.cut ? g.userData.cut.tris[k] : k)) ?? -1; };
  const signOf = (p, g, k) => { if (p.mat === 'cabin_fittings') { const c = g.index.array[k * 3]; for (const i in FIT.keys) { const l = FIT.keys[i].top; FIT.keys[i].set ??= new Set(l); if (FIT.keys[i].set.has(c) && FIT.keys[i].set.has(g.index.array[k * 3 + 1]) && FIT.keys[i].set.has(g.index.array[k * 3 + 2])) return +i; } return -1; } const q = data.parts.indexOf(p); return q < 0 ? -1 : signs.get(at_(q, g.userData.cut ? g.userData.cut.tris[k] : k)) ?? -1; };
  if (FIT && model.fittings && !meshes.includes(model.fittings)) meshes.push(model.fittings);
  const where = WHERE[id] && Function('x', 'y', 'z', 'const abs = Math.abs; return ' + WHERE[id].replace(/vAt\./g, ''));

  // The nodes and their origins.
  const corner = model.wheels.map(g => { const at = g.userData.spin.getWorldPosition(new Vec()); return { g, at, name: (at.z < 0 ? 'F' : 'R') + (at.x < 0 ? 'L' : 'R') }; });
  const nodes = { body: { at: new Vec(), list: [] }, steering_wheel: { at: model.steering.getWorldPosition(new Vec()), list: [] } };
  const hung = new Map(Object.entries(D?.groups ?? {}).filter(([k]) => k !== 'body').map(([k, g]) => [g, k.startsWith('strap') ? k : 'door' + k])); for (const [g, k] of hung) nodes[k] = { at: g.getWorldPosition(new Vec()), list: [] };
  for (const c of corner) { nodes['wheel_' + c.name] = { at: c.at, list: [], radius: 0 }; nodes['caliper_' + c.name] = { at: c.at, list: [] }; }
  const base0 = new Vec(0, 0, 0), swings = new Map((model.paddles?.sides ?? []).map((q, i) => [q.swing, 'paddle' + i])); for (const [g, k] of swings) { nodes[k] = { at: g.getWorldPosition(new Vec()), list: [] }; cabin.hangs[k] = 'steering_wheel'; }
  const shiftMesh = model.shift && meshes.find(o => o.geometry.attributes.color === model.shift.at); for (const [k, l] of model.shift ? model.shift.lamps.map(([v, i]) => [i, v]) : []) for (const v of l) shiftMesh?.geometry.attributes.uv?.setXY(v, (k + .5) / 10, .5);
  for (const o of meshes) {
    const p = parts.get(o.geometry); let name = 'body', up = o; while (up && up !== model.steering && !model.wheels.includes(up) && !hung.has(up) && !swings.has(up)) up = up.parent;
    if (swings.has(up)) name = swings.get(up); else if (up === model.steering) name = 'steering_wheel'; else if (hung.has(up)) name = hung.get(up); else if (up) name = (p.group.startsWith('caliper') ? 'caliper_' : 'wheel_') + corner.find(c => c.g === up).name;
    if (p.group.startsWith('wiper') && name.startsWith('door')) name = 'body'; if (/^(wiper[01]|mirror[012]|window)$/.test(p.group) && (name === 'body' || name.startsWith('door'))) { const n = p.group; nodes[n] ??= { at: name === 'body' ? null : nodes[name].at, list: [] }; cabin.hangs[n] = name; name = n; }
    nodes[name].list.push({ o, p, on: name }); if (name !== 'body' && !name.startsWith('door')) continue; const g = o.geometry, got = new Set(), lit = new Set(); for (let k = 0; k < g.index.count / 3; k++) { const a = ownerOf(p, g, k), b = signOf(p, g, k); if (a >= 0) got.add(a); if (b >= 0) lit.add(b); }
    for (const i of got) { const n = 'btn' + i; (nodes[n] ??= { at: null, pivot: BT[i].move.pivot, list: [] }).list.push({ o, p, only: i }); cabin.hangs[n] = name; cabin.buttons[i].moves = true; } for (const i of lit) { const n = 'sym' + i; (nodes[n] ??= { at: null, pivot: BT[i].move && !BT[i].cap?.still ? BT[i].move.pivot : undefined, list: [] }).list.push({ o, p, sign: i }); cabin.hangs[n] = BT[i].move && !BT[i].cap?.still ? 'btn' + i : name; cabin.buttons[i].sign = true; }
  }
  const radial = (o, at, f) => { const a = o.geometry.attributes.position, v = new Vec(); for (let i = 0; i < a.count; i++) f(Math.hypot(v.fromBufferAttribute(a, i).applyMatrix4(o.matrixWorld).y - at.y, v.z - at.z)); };
  for (const [k, n] of Object.entries(nodes)) if (k.startsWith('wheel')) for (const { o } of n.list) radial(o, n.at, r => { n.radius = Math.max(n.radius, r); });

  // The ground under the tyres and the middle between the axles.
  let ground = Infinity; const v = new Vec(); for (const [k, n] of Object.entries(nodes)) if (k.startsWith('wheel')) for (const { o } of n.list) { const a = o.geometry.attributes.position; for (let i = 0; i < a.count; i++) ground = Math.min(ground, v.fromBufferAttribute(a, i).applyMatrix4(o.matrixWorld).y); }
  const origin = new Vec(0, ground, (corner[0].at.z + corner[2].at.z) / 2);

  const shell = new Vec().copy(shellAt ?? base0).sub(origin); cabin.shell = shell.toArray(); for (const n of Object.values(nodes)) if (!n.at) n.at = n.pivot ? new Vec(...n.pivot).add(shellAt) : origin.clone();
  // The strips and the stars.
  const L = own_ ? null : model.leds; const Geo = data.parts[0].geo.constructor, Att = data.parts[0].geo.attributes.position.constructor, ghost = (geo, mat) => { const o = new meshes[0].constructor(geo, null); o.matrixWorld.makeTranslation(shellAt.x, shellAt.y, shellAt.z); return { o, p: { geo, group: 'body', mat }, on: 'made' }; };
  if (L?.strips?.geometry.index?.count) { const g = L.strips.geometry, on = g.attributes.strip, ends = g.attributes.ends, uv = new Float32Array(on.count * 2); for (let i = 0; i < on.count; i++) uv[i * 2] = Math.min(1, ends.getX(i) / .02); nodes.strips = { at: origin.clone(), list: [] }; for (let s = 0; s < 7; s++) { const ix = []; for (let i = 0; i < g.index.count; i += 3) if (Math.round(on.getX(g.index.array[i])) === s) ix.push(g.index.array[i], g.index.array[i + 1], g.index.array[i + 2]); if (!ix.length) continue; const q = new Geo(); q.setAttribute('position', g.attributes.position); q.setAttribute('normal', g.attributes.normal); q.setAttribute('uv', new Att(uv, 2)); q.setIndex(ix); extra.set('led' + s, new Physical()); nodes.strips.list.push(ghost(q, 'led' + s)); } }
  if (L?.stars?.geometry.attributes.position?.count) { const P = L.stars.geometry.attributes.position, S = L.stars.geometry.attributes.size, pos = [], nor = [], uv = [], ix = []; for (let i = 0; i < P.count; i++) { const h = Math.floor(((Math.sin(P.getX(i) * 127.1 + P.getZ(i) * 311.7) * 43758.5453) % 1 + 1) % 1 * 63.99), z = Math.round(S.getX(i) * 20), r = .00425 * z / 20; for (const [a, b] of [[0, 0], [1, 0], [1, 1], [0, 1]]) { pos.push(P.getX(i) + (a * 2 - 1) * r, P.getY(i), P.getZ(i) + (b * 2 - 1) * r); nor.push(0, -1, 0); uv.push(a * .98 + .01 + 2 * z, b * .98 + .01 + 2 * h); } const k = i * 4; ix.push(k, k + 1, k + 2, k, k + 2, k + 3); } const q = new Geo(); q.setAttribute('position', new Att(new Float32Array(pos), 3)); q.setAttribute('normal', new Att(new Float32Array(nor), 3)); q.setAttribute('uv', new Att(new Float32Array(uv), 2)); q.setIndex(ix); extra.set('stars', new Physical()); nodes.stars = { at: origin.clone(), list: [ghost(q, 'stars')] }; }
  // Parts that can be bolted on, each a node of its own that hangs on the body: mod_wing, mod_wide, mod_splitter, mod_skirts, mod_roof. The boxes are those of the constructor in realCar.js.
  if (!own_ && !kit) {
    const T = await import('/@id/three'), G = {}, put = (n, geo, mat) => { nodes['mod_' + n] ??= { at: origin.clone(), list: [] }; nodes['mod_' + n].list.push(ghost(geo, mat)); }, cloth = geo => { if (!geo.index) geo.setIndex([...Array(geo.attributes.position.count).keys()]); const p = geo.attributes.position, q = geo.attributes.normal, uv = new Float32Array(p.count * 2); for (let i = 0; i < p.count; i++) { const [a, b, c] = [q.getX(i), q.getY(i), q.getZ(i)].map(Math.abs); uv.set(b > a && b > c ? [p.getX(i), p.getZ(i)] : a > c ? [p.getZ(i), p.getY(i)] : [p.getX(i), p.getY(i)], i * 2); } geo.setAttribute('uv', new Att(uv, 2)); return geo; };
    extra.set('kit_carbon', new Physical({ color: 0x15161a, roughness: .35, clearcoat: 1 })); for (const [n, group] of [['wing', 'wing'], ['wide', 'kit']]) for (const p of data.parts) if (p.group === group) put(n, p.geo, p.mat);
    const BOX = { svj: [[1.36, .014, .1, 0, 1.105, 2.2, .3], [.012, .06, .07, -.5, 1.075, 2.18, 0], [.012, .06, .07, .5, 1.075, 2.18, 0]], trackhawk: [[1.24, .016, .2, 0, 1.7, 2.05, .1], [.014, .09, .13, -.45, 1.665, 2.02, 0], [.014, .09, .13, .45, 1.665, 2.02, 0]], mclaren: [[1.36, .012, .07, 0, .945, 2.13, .5]], gt2rs: [[1.5, .035, .008, 0, 1.325, 2.262, -.25]], rx7: [[1.44, .045, .008, 0, 1.068, 2.165, -.2]], gtd: [[1.56, .04, .008, 0, 1.305, 2.418, -.2]] };
    for (const [w, h, d, x, y, z, lean] of BOX[id] ?? []) put('wing', cloth(new T.BoxGeometry(w, h, d)).rotateX(lean).translate(x, y, z), 'kit_carbon');
    for (const [n, f] of [['splitter', 'splitter'], ['skirts', 'skirts']]) { const g = new T.Group(); model[f](g, null, { ...spec, drop: 0 }); for (const o of g.children) { o.updateMatrix(); const q = o.geometry.clone().applyMatrix4(o.matrix); put(n, cloth(q), 'kit_carbon'); } }
    if (id === 'm4') { const q = data.parts.find(p => p.group === 'body' && data.mats[p.mat].role === 'glass').geo, a = q.attributes.position, t = q.index.array, keep = []; for (let i = 0; i < t.length; i += 3) { const v = [t[i], t[i + 1], t[i + 2]], z = v.reduce((s, k) => s + a.getZ(k), 0) / 3, x = Math.max(...v.map(k => Math.abs(a.getX(k)))), y = Math.min(...v.map(k => a.getY(k))); if (z > -.17 && z < 1.235 && x < .56 && y > 1.24) keep.push(...v); } const g = new Geo(); for (const k of ['position', 'normal']) g.setAttribute(k, a === q.attributes[k] ? a.clone() : q.attributes[k].clone()); g.setIndex(keep); const p = g.attributes.position; for (let i = 0; i < p.count; i++) p.setY(i, p.getY(i) + .002); put('roof', cloth(g), 'kit_carbon'); }
  }
  const made = new Map(), materials = [];
  const material = (key, role) => {
    const tag = key + '/' + role; if (made.has(tag)) return made.get(tag);
    const d = data.mats[key] ?? {}, s = (role === 'symbol' || !model.mats[key] ? extra.get(key) : null) ?? model.mats[key], m = new Physical(); m.name = [...made.keys()].some(t => t.startsWith(key + '/')) ? key + '_' + role : key;
    const flat = s.isMeshBasicMaterial; // the screens, which the game draws on as it runs
    m.color.copy(flat ? m.color.set(0) : s.color); m.metalness = flat ? 0 : s.metalness; m.roughness = flat ? .2 : s.roughness; m.clearcoat = s.clearcoat ?? 0; m.clearcoatRoughness = s.clearcoatRoughness ?? 0;
    if (!flat) { for (const f of ['map', 'normalMap', 'emissiveMap']) m[f] = s[f]; if (s.normalMap) m.normalScale.copy(s.normalScale); if (s.emissive) m.emissive.copy(s.emissive); if (role === 'brakelight') m.emissive.set(0); m.alphaTest = s.alphaTest; m.transparent = s.transparent; m.opacity = s.opacity; }
    if (d.role === 'paint' && s.map) m.color.set(0xffffff); // the first paint is a livery, which replaces the colour
    m.side = s.side; made.set(tag, m);
    materials.push({ name: m.name, role, colour: '#' + m.color.getHexString(), metalness: +m.metalness.toFixed(3), roughness: +m.roughness.toFixed(3), clearCoat: m.clearcoat, opacity: m.opacity, textured: !!m.map, ...(role === 'accent' && { accent: [ACCENT[id][key][0], KINDS.indexOf(ACCENT[id][key][1]) + 1] }) });
    return m;
  };
  const roleOf = (key, node, o) => {
    if (/^led\d$/.test(key)) return 'led'; if (key === 'stars') return 'stars'; if (key === 'cabin_fittings') return 'interior'; if (o === shiftMesh) return 'shift'; if (/^mirror[012]$/.test(node)) return 'mirror'; if (node === 'window') return 'glass'; if (data.mats[key]?.role === 'cluster') return 'cluster';
    if (key.startsWith('kit_')) return key === 'kit_carbon' ? 'carbon' : key === 'kit_lamp' ? 'headlight' : 'other'; const d = data.mats[key], has = re => re.test(key);
    if (key === 'CopRed') return 'copred'; if (key === 'CopBlue') return 'copblue'; if (d.role === 'paint') return 'paint'; if (SECOND[id]?.includes(key)) return 'second'; if (CALIPER[id] === key) return 'caliper'; if (ACCENT[id]?.[key]) return 'accent'; if (d.role === 'trim') return 'trim'; if (d.role === 'rim') return 'rim';
    if (d.role === 'glass' || d.role === 'lens') return 'glass'; if (d.role === 'brake') return 'brakelight'; if (d.role === 'screen' || d.role === 'cluster') return 'screen'; if (d.role === 'mirror') return 'chrome';
    if (node.startsWith('wheel')) { let far = 0; radial(o, nodes[node].at, r => { far = Math.max(far, r); }); if (far > .97 * nodes[node].radius && !has(/disc|disk|nut|cap|(?<!svj)logo/i)) return 'tyre'; } // only the tyre reaches right out
    if (has(/licen[cs]e|number_?plate|^kenteken(?!licht)/i)) return 'plate'; if (has(/carbon/i)) return 'carbon'; if (has(/chrome/i) && !has(/non_ao/i) || has(/ext_chrome/i)) return 'chrome';
    if ((d.glow || has(/light|lamp|beam|drl|tail|^head|angle_?eye|achterlicht/i)) && !has(/shell|black|^int/i)) return 'light';
    if (d.role === 'trim' || node === 'steering_wheel' || has(/interior|^int_|carpet|seat|leather|alcantara|suede|hide|dash|airbag|belt/i)) return 'interior';
    return 'other';
  };

  const out = new Group(); out.name = id;
  for (const [name, node] of Object.entries(nodes)) {
    if (!node.list.length) continue;
    const by = new Map(); // material -> its triangles
    for (const { o, p, only, sign, on } of node.list) {
      const g = o.geometry, pos = g.attributes.position, nor = g.attributes.normal, uv = g.attributes.uv, index = g.index.array, matrix = o.matrixWorld, turn = matrix.determinant() < 0;
      const normal = new matrix.constructor().copy(matrix).invert().transpose(), base = roleOf(p.mat, name, o), seen = new Map(), a = new Vec();
      for (let t = 0; t < index.length; t += 3) {
        if (on !== 'made') { const mine = ownerOf(p, g, t / 3); if (sign !== undefined ? signOf(p, g, t / 3) !== sign : mine !== (only ?? -1)) continue; }
        const tri = [index[t], index[t + 1], index[t + 2]]; if (turn) tri.reverse();
        if (name === 'body' && tri.some(i => a.fromBufferAttribute(pos, i).applyMatrix4(matrix).y < ground - .01)) continue; // strays under the road
        const mid = [0, 1, 2].map(k => (pos.getComponent(tri[0], k) + pos.getComponent(tri[1], k) + pos.getComponent(tri[2], k)) / 3); // in the model's own coordinates, as WHERE is
        let role = sign !== undefined ? 'symbol' : base; if (role === 'second' && where && !where(...mid)) role = 'carbon';
        if (role === 'light') { let z = 0; for (const i of tri) z += a.fromBufferAttribute(pos, i).applyMatrix4(matrix).z / 3; role = z < origin.z ? 'headlight' : 'taillight'; }
        const m = material(p.mat, role); let to = by.get(m); if (!to) by.set(m, to = { position: [], normal: [], uv: [], index: [] });
        for (const i of tri) {
          let at = seen.get(m.name + i); if (at === undefined) { seen.set(m.name + i, at = to.position.length / 3);
            a.fromBufferAttribute(pos, i).applyMatrix4(matrix).sub(origin).sub(node.at).add(name === 'body' ? v.set(0, 0, 0) : origin); if (sign !== undefined) a.add(v.set(...BT[sign].n).multiplyScalar(.0003)); to.position.push(a.x, a.y, a.z);
            a.fromBufferAttribute(nor, i).applyMatrix4(normal).sub(v.setFromMatrixPosition(normal)); if (a.lengthSq() < 1e-12) a.set(0, 1, 0); a.normalize(); to.normal.push(a.x, a.y, a.z);
            to.uv.push(uv ? uv.getX(i) : 0, uv ? uv.getY(i) : 0); }
          to.index.push(at);
        }
      }
    }
    if (!by.size) { console.log('nothing in ' + name); continue; }
    const Geometry = data.parts[0].geo.constructor, Attribute = data.parts[0].geo.attributes.position.constructor, geo = new Geometry(), all = { position: [], normal: [], uv: [] }, index = [], mats = [];
    for (const [m, s] of by) {
      const from = all.position.length / 3; geo.addGroup(index.length, s.index.length, mats.push(m) - 1);
      for (const k in all) for (const x of s[k]) all[k].push(x); for (const i of s.index) index.push(from + i);
    }
    for (const k in all) geo.setAttribute(k, new Attribute(new Float32Array(all[k]), k === 'uv' ? 2 : 3)); geo.setIndex(index);
    const mesh = new node.list[0].o.constructor(geo, mats); mesh.name = name; mesh.position.copy(node.at); if (name !== 'body') mesh.position.sub(origin); out.add(mesh);
  }
  const buf = await new GLTFExporter().parseAsync(out, { binary: true, maxTextureSize: 4096 }); let s = ''; const u = new Uint8Array(buf); for (let i = 0; i < u.length; i += 32768) s += String.fromCharCode(...u.subarray(i, i + 32768));
  const xyz = p => [p.x, p.y, p.z].map(x => +x.toFixed(4)), hex = c => '#' + c.toString(16).padStart(6, '0');
  if (!own_) {
    const add = p => [p[0] + shell.x, p[1] + shell.y, p[2] + shell.z].map(x => +x.toFixed(5)), Q = window.ride.dash?.quad; for (const b of cabin.buttons) { b.at = add(b.at); if (b.pivot) b.pivot = add(b.pivot); } for (const k in cabin.hangs) cabin.hangs[k] = { on: cabin.hangs[k], at: xyz(nodes[k].at.clone().sub(origin)) };
    if (Q) cabin.screen = { at: add(Q[0].toArray()), across: Q[1].toArray(), up: Q[2].toArray() }; cabin.wipers = data.wipers ?? null; cabin.glass = data.screen ?? null; cabin.window = data.window ?? null; cabin.eye = add([...spec.eye]); cabin.paddles = (model.paddles?.sides ?? []).map(q => ({ up: q.up.toArray(), turn: q.turn })); cabin.right = spec.eye[0] > 0;
    cabin.mirrors = [0, 1, 2].map(i => { const n = nodes['mirror' + i]; if (!n) return null; const lo = new Vec(9, 9, 9), hi = new Vec(-9, -9, -9), q = new Vec(); for (const { o } of n.list) { const a = o.geometry.attributes.position; for (const j of new Set(o.geometry.index.array)) { q.fromBufferAttribute(a, j).applyMatrix4(o.matrixWorld).sub(origin); lo.min(q); hi.max(q); } } return { at: xyz(q.addVectors(lo, hi).multiplyScalar(.5)), size: xyz(hi.sub(lo)) }; });
  }
  const info = { id: kit ? id + '_' + kit : id, name: spec.name, paint: hex(spec.paints[0]), paints: spec.paints.map(hex), materials,
    cabin: own_ ? undefined : cabin, steering: { at: xyz(nodes.steering_wheel.at.clone().sub(origin)), axis: data.steering.axis },
    wheels: Object.fromEntries(corner.map(c => [c.name, { hub: xyz(c.at.clone().sub(origin)), axle: xyz(new Vec(1, 0, 0).applyQuaternion(c.g.userData.spin.parent.quaternion)), radius: +nodes['wheel_' + c.name].radius.toFixed(4) }])) };
  return { data: btoa(s), info };
}

(async () => {
  const [, , which = 'all', folder = path.join(__dirname, '../../unreal/Import/Cars'), url = 'http://127.0.0.1:5173/'] = process.argv;
  const b = await chromium.launch({ args: ['--use-angle=swiftshader', '--use-gl=angle', '--enable-unsafe-swiftshader', '--ignore-gpu-blocklist'] });
  const stock = { engine: 0, exhaust: false, wing: false, wide: false, lowered: false, wheels: false, splitter: false, skirts: false, hood: false, roof: false }, twin = what => ({ ...stock, twin: what.endsWith('+twin') }); // the Huracan's turbos are part of its model, and hang where its bumper was: to Unreal a body kit like the others
  fs.mkdirSync(folder, { recursive: true });
  try {
    const KITS = which === 'all' ? await (async () => { const p = await b.newPage(); await p.goto(url); const l = await p.evaluate(async () => (await import('/src/kits/list.js')).KITS.map(k => k.car + '+' + k.id)); await p.close(); return [...l, 'huracan+twin']; })() : [];
    for (const what of which === 'all' ? [...ALL, ...KITS, ...POLICE] : which === 'police' ? POLICE : which.split(',')) {
      const [id] = what.split('+');
      const p = await b.newPage({ viewport: { width: 320, height: 200 } }); p.on('console', m => m.text().startsWith('nothing in') && console.log(what, m.text()));
      await p.addInitScript(([car, mods]) => { localStorage.setItem('for-a-ride-settings', JSON.stringify({ car, mods: { [car]: mods }, quality: 'low', minutes: 0, traffic: 0 })); window.requestAnimationFrame = () => 0; }, [POLICE.includes(id) ? 'gt2rs' : id, twin(what)]); // nothing needs to be drawn
      await p.goto(url); await p.waitForFunction(() => window.ride?.model, null, { timeout: 90000, polling: 300 });
      let clock; const got = await Promise.race([p.evaluate(bake, what), new Promise((_, no) => { clock = setTimeout(() => no(Error(what + ' takes more than ten minutes: something is stuck')), 600000); })]); clearTimeout(clock); const name = what.replace('+', '_'), file = path.join(folder, name + '.glb');
      fs.writeFileSync(file, Buffer.from(got.data, 'base64')); fs.writeFileSync(path.join(folder, name + '.json'), JSON.stringify(got.info, null, 1));
      console.log(file, fs.statSync(file).size); await p.close();
    }
  } finally { await b.close(); }
})().catch(e => { console.error(e); process.exit(1); });
