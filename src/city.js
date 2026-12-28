// The city: thousands of buildings dressed with photographed facades, plus signs facing the expressway.
import * as T from 'three';
import { smooth } from './world.js';
import { random } from './highway.js';
import { lit } from './lights.js';
import { depthFor } from './thrift.js';

const FLOORS = [9, 6, 6, 6, 15, 12, 15, 10], STOREY = 3.4, GRID = 46;
const SIGNS = ['カラオケ', 'ラーメン', '居酒屋', '薬局', 'ホテル', '電器館', '珈琲', '書店', '寿司', '写真館', '歯科', '不動産', '酒場', '銀行', '温泉', '駐車場'];
const ENGLISH = ['HOTEL', 'DINER', 'BANK', 'BOOKS', 'COFFEE', 'PIZZA', 'GYM', 'PARKING', 'MUSIC', 'TACOS', 'DENTIST', 'LAUNDRY', 'BAR', 'MOTEL', 'BAKERY', 'PHARMACY'];
const INK = [['#c8102e', '#fff'], ['#f6c700', '#1a1a1a'], ['#0b4ea2', '#fff'], ['#fff', '#c8102e'], ['#17864b', '#fff'], ['#1b1b1f', '#ffd34d'], ['#e85d04', '#fff'], ['#fff', '#0b4ea2']];

// How deep each front's windows sit behind its pillars and ledges, in metres.
const DEEP = [.35, .5, .6, .5, .7, .4, .7, .16];

// One picture for each of the eight kinds of front, in one stack.
function layers(pics, size, srgb) {
  const c = document.createElement('canvas'), x = c.getContext('2d', { willReadFrequently: true }), out = new Uint8Array(size * size * 4 * 8); c.width = c.height = size;
  pics.forEach((p, k) => { x.drawImage(p, 0, 0, size, size); out.set(x.getImageData(0, 0, size, size).data, k * size * size * 4); });
  const t = new T.DataArrayTexture(out, size, size, 8); t.format = T.RGBAFormat; if (srgb) t.colorSpace = T.SRGBColorSpace; t.wrapS = t.wrapT = T.RepeatWrapping; t.minFilter = T.LinearMipmapLinearFilter; t.magFilter = T.LinearFilter; t.generateMipmaps = true; t.anisotropy = 16; t.needsUpdate = true; return t;
}

export function buildCity(scene, world, highway, kit, env) {
  const rnd = random(77), tiles = new Map(), signs = [], beacons = [], pic = n => kit.textures[kit.names[n]].image, q = {}, group = new T.Group();
  const put = (x, z, w, h, d, y, yaw, layer, tint, bare, small) => { const k = small ? Math.floor(x / 420) + ',' + Math.floor(z / 420) + ',small' : Math.floor(x / 1200) + ',' + Math.floor(z / 1200); if (!tiles.has(k)) tiles.set(k, []); tiles.get(k).push({ x, z, w, h, d, y, yaw, layer, tint, bare }); };
  const inland = world.name === 'canyon', from = inland ? -6936 : 3000, until = inland ? 2000 : 6900, edge = inland ? 6100 : 11200; // the canyon map's town lies in its northern valley
  const centre = inland ? (x, z) => .75 * smooth(1500, 250, Math.hypot(x + 900, z + 3400)) : (x, z) => Math.max(smooth(2600, 300, Math.hypot(x + 900, (z - 5600) * 1.4)), .8 * smooth(1700, 200, Math.hypot(x - 4300, (z - 5500) * 1.3)), .7 * smooth(1500, 200, Math.hypot(x + 5400, (z - 5000) * 1.3)));
  const way = world.pts.filter((p, i) => i % 8 === 0 && (inland || p.z > 2300)), distance = (x, z) => { let m = 1e12; for (const p of way) { const v = (p.x - x) ** 2 + (p.z - z) ** 2; if (v < m) m = v; } return Math.sqrt(m); };
  // What makes a box a building: a wall round the roof, machines on it, ledges, fins, balconies, a canopy over the door, a pavement to stand on.
  // Near the expressway every building gets the lot; far away only what changes its outline.
  const dress = (x, z, w, h, d, y, layer, tint, base, tall, road) => {
    const top = y + h, near = road < 210, some = (p = .5) => rnd() < p, part = (dx, up, dz, a, b, c, t = tint, grey = .8) => put(x + dx, z + dz, a, b, c, y + up, 0, layer, t.map(v => v * grey), 1, b < 9 && Math.min(a, c) < 9), stone = [1.35, 1.3, 1.22], metal = [.95, 1, 1.05], dark = [.3, .31, .33];
    const rim = (up, high, out, thick, t, grey) => { for (const s of [-1, 1]) { part(0, up, s * (d / 2 + out - thick / 2), w + out * 2, high, thick, t, grey); part(s * (w / 2 + out - thick / 2), up, 0, thick, high, d + out * 2 - thick * 2, t, grey); } };
    if (road < 900 || base > 40) rim(h - .15, 1.15, .22, .35, stone, .8);
    let roof = h, rw = w, rd = d;
    if (base > 70 && some(.6)) for (let k = 0, n = 1 + Math.floor(rnd() * 2); k < n; k++) { rw *= .72; rd *= .72; const up = STOREY * (2 + Math.floor(rnd() * 3)); put(x, z, rw, up, rd, y + roof, 0, layer, tint); if (near) { for (const s of [-1, 1]) { part(0, roof + up - .1, s * rd / 2, rw + .5, .8, .4, stone, .75); part(s * rw / 2, roof + up - .1, 0, .4, .8, rd + .5, stone, .75); } } roof += up; }
    if (base > 40) { part(0, roof, 0, rw * .5, 3 + rnd() * 3, rd * .45, metal, .62); if (some(.6)) part(rw * .3, roof, -rd * .3, rw * .2, 3, rd * .18, metal, .8); if (base > 95 && some()) { const high = 12 + rnd() * 22; part(0, roof + 3, 0, .7, high * .6, .7, metal, .7); part(0, roof + 3, 0, .28, high, .28, metal, .7); } if (tall > .4 && some(.45)) { const up = STOREY * 4, a = w * 1.18, b = d * 1.18; put(x, z, a, up, b, y, 0, 1 + Math.floor(rnd() * 3), tint); part(0, up, 0, a + .7, .5, b + .7, stone, .85); } }
    if (road < 900) { // air conditioning, tanks and the hut over the stairs
      const n = near ? 3 + Math.floor(rnd() * 5) : 2; for (let k = 0; k < n; k++) { const a = 1 + rnd() * 2.2, b = 1 + rnd() * 2.2; part((rnd() - .5) * (w - 4), h, (rnd() - .5) * (d - 4), a, .9 + rnd() * 1.3, b, metal, .55 + rnd() * .4); }
      if (base < 40) { const s = some() ? 1 : -1; part(s * w * .28, h, d * .22, 3.4, 2.7, 4, stone, .7); if (some(.4)) { for (const [i, j] of [[-1, -1], [1, -1], [1, 1], [-1, 1]]) part(-s * w * .25 + i * .9, h, -d * .2 + j * .9, .16, 1.8, .16, dark, 1); part(-s * w * .25, h + 1.8, -d * .2, 2.4, 2.2, 2.4, stone, .85); } }
    }
    if (!near) return;
    if (base > 45) { // ledges every few floors, and fins or corner pillars all the way up
      const every = STOREY * (5 + Math.floor(rnd() * 5)); for (let up = every + 1.5; up < h - 6; up += every) rim(up, .45, .32, .4, stone, .72);
      const style = rnd(); if (style < .45) for (const [i, j] of [[-1, -1], [1, -1], [1, 1], [-1, 1]]) part(i * w / 2, 0, j * d / 2, 1.3, h + .6, 1.3, stone, .72);
      else if (style < .75) { const gap = 4.6 + rnd() * 2, a = Math.max(2, Math.round(w / gap)), b = Math.max(2, Math.round(d / gap)); for (const s of [-1, 1]) { for (let k = 0; k <= a; k++) part((k / a - .5) * w, STOREY * 2, s * (d / 2 + .2), .3, h - STOREY * 2, .5, metal, .7); for (let k = 1; k < b; k++) part(s * (w / 2 + .2), STOREY * 2, (k / b - .5) * d, .5, h - STOREY * 2, .3, metal, .7); } }
    } else if (h > 12) { // flats: a column of balconies, or a stair tower standing proud of the wall
      const s = some() ? 1 : -1; if (some(.55)) { const n = w > 22 ? 3 : 2, wide = w / n - 1.6; for (let k = 0; k < n; k++) for (let up = STOREY + 1.5; up < h - 2.5; up += STOREY) { const dx = ((k + .5) / n - .5) * w; part(dx, up - .1, s * (d / 2 + .6), wide, .18, 1.2, stone, .8); part(dx, up + .08, s * (d / 2 + 1.16), wide, .95, .08, stone, .95); } }
      else part((rnd() - .5) * w * .5, 0, s * (d / 2 + .5), 3.2, h + 2.2, 1, stone, .75);
      rim(STOREY + 1.1, .4, .25, .35, stone, .8);
    }
    { const s = some() ? 1 : -1, wide = Math.min(w * .5, 9); part(0, 3.9, s * (d / 2 + 1.1), wide, .3, 2.4, dark, 1.3); part(0, 0, s * (d / 2 + .1), wide * .8, 3.6, .3, dark, .7); } // the door and its canopy
    part(0, .75, 0, w + 7, .95, d + 7, stone, .55); // the pavement
  };
  for (let gx = -11200; gx < edge; gx += GRID) for (let gz = from; gz < until; gz += GRID) {
    if (Math.round(gx / GRID) % 5 === 0 || Math.round(gz / GRID) % 4 === 0) continue; // streets (highway.js paints them on the ground)
    const x = gx + rnd() * 9, z = gz + rnd() * 9, town = highway.urban(x, z); if (town < .45 || rnd() > .55 + town * .4) continue;
    const road = Math.abs(world.road(x, z, q).lat); if (road < 44 || world.inPad(x, z, world.pad.r + 34)) continue;
    const tall = centre(x, z), r = rnd(), y = world.terrain(x, z) - 1.5, base = tall > .25 && r < .18 + tall * .5 ? 45 + tall * (60 + 110 * rnd() ** 2) : r < .75 ? 9 + rnd() * 18 + tall * 22 : 6 + rnd() * 7;
    const layer = base > 60 ? [0, 4, 5, 6, 7, 0][Math.floor(rnd() * 6)] : base > 22 ? [1, 2, 3, 6, 4, 0][Math.floor(rnd() * 6)] : 1 + Math.floor(rnd() * 3), h = Math.round(base / STOREY) * STOREY;
    const w = base > 60 ? 24 + rnd() * 14 : 14 + rnd() * 20, d = base > 60 ? 24 + rnd() * 14 : 14 + rnd() * 20, tint = .72 + rnd() * .5, hue = rnd(), warm = [tint * (1 + (hue - .5) * .14), tint, tint * (1 - (hue - .5) * .16)];
    put(x, z, w, h + 1.5, d, y, 0, layer, warm); world.build?.(x, z, w / 2, d / 2);
    if (base > 105) for (const s of [-1, 1]) beacons.push({ x: x + s * w * .46, y: y + h + 3, z: z - s * d * .46 });
    dress(x, z, w, h + 1.5, d, y, layer, warm, base, tall, Math.min(road, distance(x, z)));
    // Signs on the walls that face the expressway, above the height of its barriers.
    if (road < 95 && h > 14 && rnd() < .75) { const p = world.pts[q.i], ax = p.x - x, az = p.z - z, side = Math.abs(ax) > Math.abs(az), s = Math.sign(side ? ax : az), up = y + h * (.55 + rnd() * .3), wide = rnd() < .45; signs.push({ x: x + (side ? s * (w / 2 + .35) : (rnd() - .5) * w * .5), z: z + (side ? (rnd() - .5) * d * .5 : s * (d / 2 + .35)), y: wide ? y + h + 4 : up, yaw: side ? s * Math.PI / 2 : s > 0 ? 0 : Math.PI, wide, k: Math.floor(rnd() * 16) }); }
  }

  const eight = part => FLOORS.map((_, k) => pic(`front${k}${part}`)), facade = layers(eight('c'), 2048, true), data = layers(eight('m'), 1024, false), relief = layers(eight('n'), 1024, false);
  const mat = new T.MeshStandardMaterial({ envMap: env, envMapIntensity: 1, roughness: .8 });
  mat.onBeforeCompile = s => {
    s.uniforms.facade = { value: facade }; s.uniforms.data = { value: data }; s.uniforms.relief = { value: relief };
    s.vertexShader = s.vertexShader.replace('#include <common>', '#include <common>\nattribute vec4 look; attribute vec3 size; varying vec4 vLook; varying vec3 vWall, vFace, vSpot; varying float vHigh;').replace('#include <begin_vertex>', `#include <begin_vertex>
      vLook = look; vHigh = (position.y) * size.y; bool side = abs(normal.x) > .5; float run = side ? size.z : size.x, tile = look.x < 0. ? 20. : size.y > 0. ? 1. : 1.;
      vWall = vec3((side ? position.z * -normal.x : position.x * normal.z) * run, vHigh, abs(normal.y)); vFace = normal; vSpot = (modelMatrix * instanceMatrix * vec4(position, 1.)).xyz;`);
    s.fragmentShader = s.fragmentShader.replace('#include <common>', `#include <common>\nprecision highp sampler2DArray; uniform sampler2DArray facade, data, relief; varying vec4 vLook; varying vec3 vWall, vFace, vSpot; varying float vHigh;\nconst float FL[8] = float[8](${FLOORS.map(f => f.toFixed(1)).join(',')}), DEEP[8] = float[8](${DEEP.map(f => f.toFixed(2)).join(',')}), COLS[8] = float[8](14., 6., 6., 6., 16., 16., 12., 14.);
      float sunk = 1., inShade = 0.; vec3 wallX, wallN, ray;`)
      .replace('#include <map_fragment>', `float layer = floor(abs(vLook.x) - .5), tall = FL[int(layer)] * ${STOREY}; vec3 at = vec3(vWall.x / tall + .13, vWall.y / tall, layer); bool roof = vWall.z > .5, bare = vLook.x < 0.;
        // Look into the wall: follow the line of sight down until it meets a ledge, a pillar or the glass behind them.
        vec2 gx = dFdx(at.xy), gy = dFdy(at.xy); vec3 away = vSpot - cameraPosition; float far = length(away); wallN = vFace; wallX = abs(vFace.x) > .5 ? vec3(0., 0., -vFace.x) : vec3(vFace.z, 0., 0.); ray = vec3(dot(away, wallX), away.y, max(-dot(away, wallN), .04 * far)) / far;
        float deep = DEEP[int(layer)] / tall * smoothstep(420., 260., far), sheer = smoothstep(.05, .2, ray.z);
        if (deep > 0. && !roof && !bare) {
          vec2 go = ray.xy / ray.z * deep * sheer; const float N = 14.; float was = 1., top = 1., h = 1.; for (float i = 0.; i <= N; i++) { top = 1. - i / N; h = textureGrad(relief, vec3(at.xy + go * i / N, layer), gx, gy).b; if (h >= top) break; was = h; }
          float over = h - top, under = top + 1. / N - was, t = 1. - top - (over > 0. && top < 1. ? over / (over + under) / N : 0.); at.xy += go * max(t, 0.); sunk = 1. - max(t, 0.);
          vec3 s = vec3(dot(gSun.xyz, wallX), gSun.y, dot(gSun.xyz, wallN)); // and up from there towards the sun
          if (gSun.w > .02 && s.z > .02 && far < 300.) { vec2 up = s.xy / max(s.z, .12) * deep; for (float i = 1.; i <= 7.; i++) { float k = i / 7. * (1. - sunk) + .02; inShade = max(inShade, smoothstep(.02, .1, textureGrad(relief, vec3(at.xy + up * k, layer), gx, gy).b - sunk - k)); } }
        }
        vec4 info = textureGrad(data, at, gx, gy);
        vec3 c = textureGrad(facade, at, gx, gy).rgb * mix(.62, 1., smoothstep(.0, .8, sunk)); if (roof || bare) { c = vec3(.34, .34, .33); info = vec4(0., .92, 0., 1.); float g = gNoise(vSpot.xz * .9 + vSpot.y * .7) * .5 + gNoise(vSpot.xz * 4.3 + vSpot.y * 3.) * .3 + gNoise(vSpot.xz * .13) * .4; c *= .62 + .62 * g; if (roof && !bare) c *= vec3(.62, .62, .6); } diffuseColor.rgb *= c * vLook.yzw; if (!roof && !bare) diffuseColor.rgb *= mix(.5, 1., smoothstep(0., 9., vHigh));`)
      .replace('#include <roughnessmap_fragment>', 'float roughnessFactor = clamp(info.g, .12, 1.);').replace('#include <metalnessmap_fragment>', 'float metalnessFactor = info.b * .7;')
      .replace('#include <emissivemap_fragment>', `#include <emissivemap_fragment>
        if (gAir.w > .01 && !roof && !bare) { // lamps on behind some of the windows
          vec2 room = (at.xy - (layer > .5 && layer < 3.5 ? .077 : 0.)) * vec2(COLS[int(layer)], FL[int(layer)]), id = floor(room) + floor(vLook.yz * 977.), w = abs(gx + gy) * vec2(COLS[int(layer)], FL[int(layer)]) * 1.4;
          float shop = step(vHigh, 6.), share = shop > .5 ? .7 : layer > .5 && layer < 3.5 ? .4 : .3, busy = gHash(vec2(id.y, vLook.w * 311.)), far_ = smoothstep(.12, .5, max(w.x, w.y)), h = gHash(id), on = mix(step(h, share * (.5 + busy)), share, far_), tone = gHash(id.yx + 7.);
          float glassy = 1. - smoothstep(.12, .3, info.g); vec3 lamp = mix(vec3(1., .66, .34), vec3(.86, .94, 1.), step(layer > .5 && layer < 3.5 ? .8 : .45, tone));
          { // a room behind the glass: where does the line of sight meet its walls, floor, ceiling or back?
            vec3 size = vec3(tall / COLS[int(layer)], tall / FL[int(layer)], 3.5 + 3. * gHash(id + 3.)), p = vec3(fract(room), 0.), d = ray / size, hit = (step(0., d) - p) / (d + vec3(1e-5)); float t = min(min(hit.x, hit.y), hit.z); vec3 q = p + d * t;
            float back = step(hit.z, t + 1e-4), flat_ = step(hit.y, t + 1e-4), drapes = step(gHash(id + 61.), .3); float tone_ = back > .5 ? .55 + .25 * step(.35, q.y) - .3 * step(q.y, .3) * step(gHash(id + floor(q.x * 3.)), .6) : flat_ > .5 ? (d.y > 0. ? .8 + 5. * smoothstep(.16, .1, abs(q.x - .5)) * smoothstep(.3, .25, abs(q.z - .5)) : .3) : .5;
            tone_ *= .55 + .45 * q.y; lamp *= mix(mix(tone_, (.2 + .3 * p.y) * (.8 + .2 * sin(p.x * 46.)), drapes), .42, far_); }
          totalEmissiveRadiance += lamp * on * glassy * (.18 + 1.25 * mix(pow(gHash(id + 31.), 2.2), .4, far_)) * (.06 + .22 * shop) * gAir.w; }
        totalEmissiveRadiance += diffuseColor.rgb * vec3(1., .82, .66) * (.012 + .03 * exp(-vHigh / 14.)) * gAir.w; // light from the streets below`);
    s.fragmentShader = s.fragmentShader.replace('#include <normal_fragment_maps>', `if (!roof && !bare && far < 500.) { vec2 n = textureGrad(relief, at, gx, gy).rg * 2. - 1.; normal = normalize((viewMatrix * vec4(wallN + (wallX * n.x + vec3(0., n.y, 0.)) * smoothstep(500., 250., far), 0.)).xyz); }`)
      .replace('#include <aomap_fragment>', '#include <aomap_fragment>\n{ float o = mix(.45, 1., smoothstep(0., .9, sunk)); reflectedLight.directDiffuse *= 1. - inShade; reflectedLight.directSpecular *= 1. - inShade; reflectedLight.indirectDiffuse *= o; }');
    lit(s, 'out');
  };
  const box = new T.BoxGeometry(1, 1, 1).translate(0, .5, 0), m = new T.Matrix4(), Q = new T.Quaternion(); let count = 0;
  const small = []; for (const [key, list] of tiles) {
    const g = box.clone(), look = new Float32Array(list.length * 4), size = new Float32Array(list.length * 3), mesh = new T.InstancedMesh(g, mat, list.length); count += list.length;
    list.forEach((b, i) => { mesh.setMatrixAt(i, m.compose(new T.Vector3(b.x, b.y, b.z), Q, new T.Vector3(b.w, b.h, b.d))); look.set([(b.layer + 1) * (b.bare ? -1 : 1), ...b.tint], i * 4); size.set([b.w, b.h, b.d], i * 3); });
    g.setAttribute('look', new T.InstancedBufferAttribute(look, 4)); g.setAttribute('size', new T.InstancedBufferAttribute(size, 3)); mesh.computeBoundingSphere(); mesh.castShadow = mesh.receiveShadow = true; group.add(depthFor(mesh)); if (key.endsWith('small')) small.push(mesh);
  }

  // One sheet of sixteen upright signs and sixteen wide ones.
  const c = document.createElement('canvas'), x = c.getContext('2d'); c.width = 2048; c.height = 1024; const font = '"Yu Gothic UI","Hiragino Sans","Noto Sans JP","IPAGothic",sans-serif';
  (inland ? ENGLISH : SIGNS).forEach((word, i) => { const [bg, fg] = INK[(i * 5) % 8]; x.textAlign = 'center'; x.textBaseline = 'middle'; x.fillStyle = bg; x.fillRect(i * 128, 0, 128, 512); x.fillStyle = fg; const n = word.length, s = Math.min(112, 480 / n); x.font = `700 ${s}px ${font}`; [...word].forEach((ch, k) => x.fillText(ch === 'ー' ? '｜' : ch, i * 128 + 64, 256 + (k - (n - 1) / 2) * s));
    const u = i % 8 * 256, v = 512 + Math.floor(i / 8) * 256; x.fillStyle = INK[(i * 3 + 1) % 8][0]; x.fillRect(u, v, 256, 256); x.fillStyle = INK[(i * 3 + 1) % 8][1]; const f = Math.min(110, 230 / n); x.font = `700 ${f}px ${font}`; x.fillText(word, u + 128, v + 128); });
  const map = new T.CanvasTexture(c); map.colorSpace = T.SRGBColorSpace; map.anisotropy = 16; const P = [], N = [], U = [], I = [];
  for (const s of signs) { const w = s.wide ? 9 : 2, h = s.wide ? 5 : 8, cx = Math.cos(s.yaw), sx = Math.sin(s.yaw), b = P.length / 3; for (const [a, v] of [[-1, 0], [1, 0], [1, 1], [-1, 1]]) { P.push(s.x + cx * a * w / 2, s.y + (v - .5) * h, s.z - sx * a * w / 2); N.push(sx, 0, cx); const u0 = s.wide ? s.k % 8 / 8 : s.k / 16, uw = s.wide ? 1 / 8 : 1 / 16, v0 = s.wide ? (s.k < 8 ? .25 : 0) : .5; U.push(u0 + (a + 1) / 2 * uw, v0 + v * (s.wide ? .25 : .5)); } I.push(b, b + 1, b + 2, b, b + 2, b + 3); }
  const g = new T.BufferGeometry(); g.setAttribute('position', new T.Float32BufferAttribute(P, 3)); g.setAttribute('normal', new T.Float32BufferAttribute(N, 3)); g.setAttribute('uv', new T.Float32BufferAttribute(U, 2)); g.setIndex(I);
  const board = new T.MeshStandardMaterial({ map, emissiveMap: map, emissive: 0xffffff, emissiveIntensity: .22, roughness: .4, side: T.DoubleSide, envMap: env, envMapIntensity: 1 }); group.add(new T.Mesh(g, board));
  scene.add(group); return { group, near(pos) { for (const m of small) { const s = m.boundingSphere; m.visible = s.center.distanceTo(pos) - s.radius < 750; } }, beacons, // rooftop machines and ledges are too small to see from further off
    board, count, signs: signs.length };
}
