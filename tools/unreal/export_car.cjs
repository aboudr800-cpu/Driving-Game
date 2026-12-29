// Saves cars as the game draws them, without upgrades, as <id>.glb and <id>.json: nodes body, steering_wheel and, for FL, FR, RL, RR,
// wheel_* (origin at the hub) and caliper_*; and doorL, doorR, strapL, strapR (origin at the hinge or the pin), cut out of the body as the game cuts them when one is opened. Metres, y up, -z forward, ground at y = 0, the middle between the axles at the origin.
//   npm run dev, then: node tools/unreal/export_car.cjs <all | id,id,...> [folder] [address]
// m4+apex: the M4 with its Apex body kit, as m4_apex.glb. all: every car, and every kit there is.
// The models are those of the branch the dev server runs from.
const { chromium } = require('playwright'), fs = require('node:fs'), path = require('node:path');
const POLICE = ['viper', 'charger', 'explorer']; // the police's own cars: part of `all`, or `police` for these alone; their lights are the materials CopRed and CopBlue
const ALL = ['m4', 'svj', 'trackhawk', 'mclaren', 'gt2rs', 'nismo', 'rx7', 'nascar', 'gtd'];

async function bake(what) {
  const [id, kit] = what.split('+');
  const { GLTFExporter } = await import('/@id/three/examples/jsm/exporters/GLTFExporter.js'), source = (await import('/src/realCar.js?raw')).default;
  const table = name => Function('return ' + source.match(new RegExp(`${name} = (\\{[^{}]*\\})`))[1])();
  const SECOND = table('SECOND'), WHERE = table('WHERE'), CALIPER = table('CALIPER');
  const cop = ['viper', 'charger', 'explorer'].includes(id) && await import('/src/police/policeCar.js'), own_ = cop && await cop.makePoliceCar(id); // not one of the player's cars, so the game makes one on the side
  const model = own_ || window.ride.model, car = own_ ? new window.ride.car.constructor(cop.spec(id), window.ride.car.world) : window.ride.car; // with its own wheelbase, or its wheels would stand where the player's are
  if (own_) own_.lights.group.removeFromParent(); const spec = car.spec, root = model.group, data = model.model; if (spec.id !== id || !data) throw new Error('the game shows ' + spec.id);
  model.setPaint(spec.paints[0]); model.update(car, false, 1, .016); // sets the wheels where they belong
  root.position.set(0, 0, 0); root.quaternion.identity(); root.updateMatrixWorld(true);
  const Vec = root.position.constructor, Group = root.constructor, Physical = model.glass.constructor, parts = new Map(data.parts.map(p => [p.geo, p])), meshes = [];
  // A body kit takes the place of some of the car's own triangles, and brings parts of its own.
  try { (await import('/src/interior.js')).undress(model); } catch {} // the cabin as the model has it, not in one of the game's colors: those are shaders of its own
  const seen = new Set(); root.traverse(o => { if (o.visible) seen.add(o); }); // what the kit hides stays out; what the game itself hides, such as the cabin seen from far off, does not
  if (kit) { const K = await import('/src/kits.js'); await K.loadBodyKit(kit, true); const own = new K.BodyKit(model, kit, true); model.outfit = { ...(model.outfit ?? {}), busy: null, now: null, kit: own }; root.updateMatrixWorld(true); }
  // The doors, cut free but still shut. Whatever else is drawn on them in the game, such as strips of light, is no part of the model and stays away.
  const D = model.doors; if (D) { D.asked = null; if (!await D.ready()) throw new Error('no doors'); D.place(true); root.updateMatrixWorld(true); }
  const keyOf = new Map(Object.entries(model.mats).map(([k, m]) => [m, k])), extra = new Map();
  root.traverse(o => { if (!o.isMesh || seen.has(o) && !o.visible) return; let of = o.geometry; for (let up; (up = of.userData.cut?.of) && up !== of; ) of = up; const from = of.userData.from, whole = from ? data.parts[from.part] : of !== o.geometry && parts.get(of); if (whole) parts.set(o.geometry, whole); if (o.name === 'door made') parts.set(o.geometry, { geo: o.geometry, group: 'body', mat: keyOf.get(o.material) }); const name = o.name.match(/^kit (.*)/)?.[1]; if (name && name !== 'contact') { const own = keyOf.get(o.material); if (!own) extra.set('kit_' + name, o.material); parts.set(o.geometry, { geo: o.geometry, group: 'body', mat: own ?? 'kit_' + name }); } if (parts.has(o.geometry)) meshes.push(o); });
  const where = WHERE[id] && Function('x', 'y', 'z', 'const abs = Math.abs; return ' + WHERE[id].replace(/vAt\./g, ''));

  // The nodes and their origins.
  const corner = model.wheels.map(g => { const at = g.userData.spin.getWorldPosition(new Vec()); return { g, at, name: (at.z < 0 ? 'F' : 'R') + (at.x < 0 ? 'L' : 'R') }; });
  const nodes = { body: { at: new Vec(), list: [] }, steering_wheel: { at: model.steering.getWorldPosition(new Vec()), list: [] } };
  const hung = new Map(Object.entries(D?.groups ?? {}).filter(([k]) => k !== 'body').map(([k, g]) => [g, k.startsWith('strap') ? k : 'door' + k])); for (const [g, k] of hung) nodes[k] = { at: g.getWorldPosition(new Vec()), list: [] };
  for (const c of corner) { nodes['wheel_' + c.name] = { at: c.at, list: [], radius: 0 }; nodes['caliper_' + c.name] = { at: c.at, list: [] }; }
  for (const o of meshes) {
    const p = parts.get(o.geometry); let name = 'body', up = o; while (up && up !== model.steering && !model.wheels.includes(up) && !hung.has(up)) up = up.parent;
    if (up === model.steering) name = 'steering_wheel'; else if (hung.has(up)) name = hung.get(up); else if (up) name = (p.group.startsWith('caliper') ? 'caliper_' : 'wheel_') + corner.find(c => c.g === up).name;
    nodes[name].list.push({ o, p });
  }
  const radial = (o, at, f) => { const a = o.geometry.attributes.position, v = new Vec(); for (let i = 0; i < a.count; i++) f(Math.hypot(v.fromBufferAttribute(a, i).applyMatrix4(o.matrixWorld).y - at.y, v.z - at.z)); };
  for (const [k, n] of Object.entries(nodes)) if (k.startsWith('wheel')) for (const { o } of n.list) radial(o, n.at, r => { n.radius = Math.max(n.radius, r); });

  // The ground under the tyres and the middle between the axles.
  let ground = Infinity; const v = new Vec(); for (const [k, n] of Object.entries(nodes)) if (k.startsWith('wheel')) for (const { o } of n.list) { const a = o.geometry.attributes.position; for (let i = 0; i < a.count; i++) ground = Math.min(ground, v.fromBufferAttribute(a, i).applyMatrix4(o.matrixWorld).y); }
  const origin = new Vec(0, ground, (corner[0].at.z + corner[2].at.z) / 2);

  const made = new Map(), materials = [];
  const material = (key, role) => {
    const tag = key + '/' + role; if (made.has(tag)) return made.get(tag);
    const d = data.mats[key] ?? {}, s = model.mats[key] ?? extra.get(key), m = new Physical(); m.name = [...made.keys()].some(t => t.startsWith(key + '/')) ? key + '_' + role : key;
    const flat = s.isMeshBasicMaterial; // the screens, which the game draws on as it runs
    m.color.copy(flat ? m.color.set(0) : s.color); m.metalness = flat ? 0 : s.metalness; m.roughness = flat ? .2 : s.roughness; m.clearcoat = s.clearcoat ?? 0; m.clearcoatRoughness = s.clearcoatRoughness ?? 0;
    if (!flat) { for (const f of ['map', 'normalMap', 'emissiveMap']) m[f] = s[f]; if (s.normalMap) m.normalScale.copy(s.normalScale); if (s.emissive) m.emissive.copy(s.emissive); if (role === 'brakelight') m.emissive.set(0); m.alphaTest = s.alphaTest; m.transparent = s.transparent; m.opacity = s.opacity; }
    if (d.role === 'paint' && s.map) m.color.set(0xffffff); // the first paint is a livery, which replaces the colour
    m.side = s.side; made.set(tag, m);
    materials.push({ name: m.name, role, colour: '#' + m.color.getHexString(), metalness: +m.metalness.toFixed(3), roughness: +m.roughness.toFixed(3), clearCoat: m.clearcoat, opacity: m.opacity, textured: !!m.map });
    return m;
  };
  const roleOf = (key, node, o) => {
    if (key.startsWith('kit_')) return key === 'kit_carbon' ? 'carbon' : key === 'kit_lamp' ? 'headlight' : 'other'; const d = data.mats[key], has = re => re.test(key);
    if (key === 'CopRed') return 'copred'; if (key === 'CopBlue') return 'copblue'; if (d.role === 'paint') return 'paint'; if (SECOND[id]?.includes(key)) return 'second'; if (CALIPER[id] === key) return 'caliper'; if (d.role === 'rim') return 'rim';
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
    for (const { o, p } of node.list) {
      const g = o.geometry, pos = g.attributes.position, nor = g.attributes.normal, uv = g.attributes.uv, index = g.index.array, matrix = o.matrixWorld, turn = matrix.determinant() < 0;
      const normal = new matrix.constructor().copy(matrix).invert().transpose(), base = roleOf(p.mat, name, o), seen = new Map(), a = new Vec();
      for (let t = 0; t < index.length; t += 3) {
        const tri = [index[t], index[t + 1], index[t + 2]]; if (turn) tri.reverse();
        if (name === 'body' && tri.some(i => a.fromBufferAttribute(pos, i).applyMatrix4(matrix).y < ground - .01)) continue; // strays under the road
        const mid = [0, 1, 2].map(k => (pos.getComponent(tri[0], k) + pos.getComponent(tri[1], k) + pos.getComponent(tri[2], k)) / 3); // in the model's own coordinates, as WHERE is
        let role = base; if (role === 'second' && where && !where(...mid)) role = 'carbon';
        if (role === 'light') { let z = 0; for (const i of tri) z += a.fromBufferAttribute(pos, i).applyMatrix4(matrix).z / 3; role = z < origin.z ? 'headlight' : 'taillight'; }
        const m = material(p.mat, role); let to = by.get(m); if (!to) by.set(m, to = { position: [], normal: [], uv: [], index: [] });
        for (const i of tri) {
          let at = seen.get(m.name + i); if (at === undefined) { seen.set(m.name + i, at = to.position.length / 3);
            a.fromBufferAttribute(pos, i).applyMatrix4(matrix).sub(origin).sub(node.at).add(name === 'body' ? v.set(0, 0, 0) : origin); to.position.push(a.x, a.y, a.z);
            a.fromBufferAttribute(nor, i).applyMatrix4(normal).sub(v.setFromMatrixPosition(normal)); if (a.lengthSq() < 1e-12) a.set(0, 1, 0); a.normalize(); to.normal.push(a.x, a.y, a.z);
            to.uv.push(uv ? uv.getX(i) : 0, uv ? uv.getY(i) : 0); }
          to.index.push(at);
        }
      }
    }
    const first = node.list[0].o.geometry, Geometry = first.constructor, Attribute = data.parts[0].geo.attributes.position.constructor, geo = new Geometry(), all = { position: [], normal: [], uv: [] }, index = [], mats = [];
    for (const [m, s] of by) {
      const from = all.position.length / 3; geo.addGroup(index.length, s.index.length, mats.push(m) - 1);
      for (const k in all) for (const x of s[k]) all[k].push(x); for (const i of s.index) index.push(from + i);
    }
    for (const k in all) geo.setAttribute(k, new Attribute(new Float32Array(all[k]), k === 'uv' ? 2 : 3)); geo.setIndex(index);
    const mesh = new node.list[0].o.constructor(geo, mats); mesh.name = name; mesh.position.copy(node.at); if (name !== 'body') mesh.position.sub(origin); out.add(mesh);
  }
  const buf = await new GLTFExporter().parseAsync(out, { binary: true, maxTextureSize: 4096 }); let s = ''; const u = new Uint8Array(buf); for (let i = 0; i < u.length; i += 32768) s += String.fromCharCode(...u.subarray(i, i + 32768));
  const xyz = p => [p.x, p.y, p.z].map(x => +x.toFixed(4)), hex = c => '#' + c.toString(16).padStart(6, '0');
  const info = { id: kit ? id + '_' + kit : id, name: spec.name, paint: hex(spec.paints[0]), paints: spec.paints.map(hex), materials,
    steering: { at: xyz(nodes.steering_wheel.at.clone().sub(origin)), axis: data.steering.axis },
    wheels: Object.fromEntries(corner.map(c => [c.name, { hub: xyz(c.at.clone().sub(origin)), axle: xyz(new Vec(1, 0, 0).applyQuaternion(c.g.userData.spin.parent.quaternion)), radius: +nodes['wheel_' + c.name].radius.toFixed(4) }])) };
  return { data: btoa(s), info };
}

(async () => {
  const [, , which = 'all', folder = path.join(__dirname, '../../unreal/Import/Cars'), url = 'http://127.0.0.1:5173/'] = process.argv;
  const b = await chromium.launch({ args: ['--use-angle=swiftshader', '--use-gl=angle', '--enable-unsafe-swiftshader', '--ignore-gpu-blocklist'] });
  const stock = { engine: 0, exhaust: false, wing: false, wide: false, lowered: false, wheels: false, splitter: false, skirts: false, hood: false, roof: false };
  fs.mkdirSync(folder, { recursive: true });
  try {
    const KITS = which === 'all' ? await (async () => { const p = await b.newPage(); await p.goto(url); const l = await p.evaluate(async () => (await import('/src/kits/list.js')).KITS.map(k => k.car + '+' + k.id)); await p.close(); return l; })() : [];
    for (const what of which === 'all' ? [...ALL, ...KITS, ...POLICE] : which === 'police' ? POLICE : which.split(',')) {
      const [id] = what.split('+');
      const p = await b.newPage({ viewport: { width: 320, height: 200 } });
      await p.addInitScript(([car, mods]) => { localStorage.setItem('for-a-ride-settings', JSON.stringify({ car, mods: { [car]: mods }, quality: 'low', minutes: 0, traffic: 0 })); window.requestAnimationFrame = () => 0; }, [POLICE.includes(id) ? 'gt2rs' : id, stock]); // nothing needs to be drawn
      await p.goto(url); await p.waitForFunction(() => window.ride?.model, null, { timeout: 90000, polling: 300 });
      let clock; const got = await Promise.race([p.evaluate(bake, what), new Promise((_, no) => { clock = setTimeout(() => no(Error(what + ' takes more than ten minutes: something is stuck')), 600000); })]); clearTimeout(clock); const name = what.replace('+', '_'), file = path.join(folder, name + '.glb');
      fs.writeFileSync(file, Buffer.from(got.data, 'base64')); fs.writeFileSync(path.join(folder, name + '.json'), JSON.stringify(got.info, null, 1));
      console.log(file, fs.statSync(file).size); await p.close();
    }
  } finally { await b.close(); }
})().catch(e => { console.error(e); process.exit(1); });
