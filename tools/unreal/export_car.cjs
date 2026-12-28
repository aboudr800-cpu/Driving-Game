// Saves a car as the game draws it, paint, wheels and all, as a .glb for Blender or Unreal.
//   npm run dev, then: node tools/unreal/export_car.cjs <car id> <paint, as in ff0000> <out.glb> [address]
const { chromium } = require('playwright'), fs = require('node:fs');
(async () => {
  const [, , car = 'gt2rs', paint = 'b80f16', out = car + '.glb', url = 'http://127.0.0.1:5173/'] = process.argv;
  const b = await chromium.launch({ args: ['--use-angle=swiftshader', '--use-gl=angle', '--enable-unsafe-swiftshader', '--ignore-gpu-blocklist'] }), p = await b.newPage({ viewport: { width: 320, height: 180 } }); p.on('pageerror', e => console.log('page:', e.message));
  await p.addInitScript(car => { localStorage.setItem('for-a-ride-settings', JSON.stringify({ car, quality: 'low', minutes: 0, traffic: 0 })); window.requestAnimationFrame = () => 0; }, car); // nothing needs drawing
  await p.goto(url); await p.waitForFunction(() => window.ride?.model, null, { timeout: 90000, polling: 300 });
  const got = await p.evaluate(async hex => {
    const { GLTFExporter } = await import('/node_modules/three/examples/jsm/exporters/GLTFExporter.js'), { model } = window.ride, g = model.group; model.setPaint(parseInt(hex, 16)); model.update(window.ride.car, false, 1, .016); // sets the wheels where they belong
    g.position.set(0, 0, 0); g.quaternion.identity(); g.updateMatrixWorld(true); const names = new Map(), drop = [];
    g.traverse(o => { if (!o.isMesh) return; const m = o.material; if (!m || !m.isMeshStandardMaterial && !m.isMeshBasicMaterial || !o.visible) { drop.push(o); return; } if (m.isMeshBasicMaterial) { drop.push(o); return; } if (!names.has(m)) { const id = Object.entries(model.mats ?? {}).find(([, v]) => v === m)?.[0]; m.name = (model.paints?.includes(m) ? 'paint' : m === model.glass || m === model.side ? 'glass' : model.brakes?.includes(m) ? 'brake' : m.name || id || 'part') + '.' + names.size; names.set(m, m.name); }
      const geo = o.geometry = o.geometry.clone(); for (const k of Object.keys(geo.attributes)) if (!['position', 'normal', 'uv'].includes(k)) geo.deleteAttribute(k); const n = geo.attributes.normal, F = n.array.constructor, a = new Float32Array(n.count * 3); for (let i = 0; i < n.count; i++) { const x = n.getX(i), y = n.getY(i), z = n.getZ(i), l = Math.hypot(x, y, z) || 1; a.set([x / l, y / l, z / l], i * 3); } geo.setAttribute('normal', new geo.attributes.position.constructor(a, 3)); });
    for (const o of drop) o.removeFromParent();
    const buf = await new GLTFExporter().parseAsync(g, { binary: true, onlyVisible: true, maxTextureSize: 4096 }); let s = ''; const u = new Uint8Array(buf); for (let i = 0; i < u.length; i += 32768) s += String.fromCharCode(...u.subarray(i, i + 32768)); return { data: btoa(s), names: [...names.values()], spec: { cg: ride.car.spec.cgHeight, drop: ride.car.spec.drop, base: ride.car.spec.wheelbase, length: ride.car.spec.length, front: ride.car.spec.frontWeight } };
  }, paint);
  fs.writeFileSync(out, Buffer.from(got.data, 'base64')); console.log(out, fs.statSync(out).size, JSON.stringify(got.spec), got.names.join(' ')); await b.close();
})().catch(e => { console.error(e); process.exit(1); });
