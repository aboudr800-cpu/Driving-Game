// The city: thousands of buildings dressed with photographed facades, plus signs facing the expressway.
import * as T from 'three';
import { smooth } from './world.js';
import { random } from './highway.js';
import { lit } from './lights.js';

const FLOORS = [9, 6, 6, 6, 15, 12, 15, 10], STOREY = 3.4, GRID = 46;
const SIGNS = ['カラオケ', 'ラーメン', '居酒屋', '薬局', 'ホテル', '電器館', '珈琲', '書店', '寿司', '写真館', '歯科', '不動産', '酒場', '銀行', '温泉', '駐車場'];
const INK = [['#c8102e', '#fff'], ['#f6c700', '#1a1a1a'], ['#0b4ea2', '#fff'], ['#fff', '#c8102e'], ['#17864b', '#fff'], ['#1b1b1f', '#ffd34d'], ['#e85d04', '#fff'], ['#fff', '#0b4ea2']];

// Cuts the eight-in-one picture into separate layers, so far-away buildings never show a neighbour's edge.
function layers(image, size, srgb) {
  const c = document.createElement('canvas'), x = c.getContext('2d', { willReadFrequently: true }), out = new Uint8Array(size * size * 4 * 8); c.width = size * 4; c.height = size * 2; x.drawImage(image, 0, 0, c.width, c.height);
  for (let k = 0; k < 8; k++) out.set(x.getImageData(k % 4 * size, Math.floor(k / 4) * size, size, size).data, k * size * size * 4);
  const t = new T.DataArrayTexture(out, size, size, 8); t.format = T.RGBAFormat; if (srgb) t.colorSpace = T.SRGBColorSpace; t.wrapS = t.wrapT = T.RepeatWrapping; t.minFilter = T.LinearMipmapLinearFilter; t.magFilter = T.LinearFilter; t.generateMipmaps = true; t.anisotropy = 16; t.needsUpdate = true; return t;
}

export function buildCity(scene, world, highway, kit, env) {
  const rnd = random(77), tiles = new Map(), signs = [], beacons = [], pic = n => kit.textures[kit.names[n]].image, q = {}, group = new T.Group();
  const put = (x, z, w, h, d, y, yaw, layer, tint, bare) => { const k = Math.floor(x / 1200) + ',' + Math.floor(z / 1200); if (!tiles.has(k)) tiles.set(k, []); tiles.get(k).push({ x, z, w, h, d, y, yaw, layer, tint, bare }); };
  const centre = (x, z) => Math.max(smooth(2600, 300, Math.hypot(x + 900, (z - 5600) * 1.4)), .8 * smooth(1700, 200, Math.hypot(x - 4300, (z - 5500) * 1.3)), .7 * smooth(1500, 200, Math.hypot(x + 5400, (z - 5000) * 1.3)));
  for (let gx = -11200; gx < 11200; gx += GRID) for (let gz = 3000; gz < 6900; gz += GRID) {
    if (Math.round(gx / GRID) % 5 === 0 || Math.round(gz / GRID) % 4 === 0) { if (rnd() < .8) continue; } // streets
    const x = gx + rnd() * 9, z = gz + rnd() * 9, town = highway.urban(x, z); if (town < .45 || rnd() > .55 + town * .4) continue;
    const road = Math.abs(world.road(x, z, q).lat); if (road < 44 || world.inPad(x, z, world.pad.r + 34)) continue;
    const tall = centre(x, z), r = rnd(), y = world.terrain(x, z) - 1.5, base = tall > .25 && r < .18 + tall * .5 ? 45 + tall * (60 + 110 * rnd() ** 2) : r < .75 ? 9 + rnd() * 18 + tall * 22 : 6 + rnd() * 7;
    const layer = base > 60 ? [0, 4, 5, 6, 7, 0][Math.floor(rnd() * 6)] : base > 22 ? [1, 2, 3, 6, 4, 0][Math.floor(rnd() * 6)] : 1 + Math.floor(rnd() * 3), h = Math.round(base / STOREY) * STOREY;
    const w = base > 60 ? 24 + rnd() * 14 : 14 + rnd() * 20, d = base > 60 ? 24 + rnd() * 14 : 14 + rnd() * 20, tint = .72 + rnd() * .5, hue = rnd(), warm = [tint * (1 + (hue - .5) * .14), tint, tint * (1 - (hue - .5) * .16)];
    put(x, z, w, h + 1.5, d, y, 0, layer, warm);
    if (base > 105) for (const s of [-1, 1]) beacons.push({ x: x + s * w * .46, y: y + h + 3, z: z - s * d * .46 });
    if (base > 40) { put(x, z, w * .55, 4 + rnd() * 4, d * .5, y + h + 1.5, 0, layer, [.6, .6, .6], 1); if (rnd() < .6) put(x + w * .3, z - d * .3, w * .2, 3, d * .18, y + h + 1.5, 0, layer, [.75, .75, .75], 1); if (tall > .4 && rnd() < .4) put(x, z, w * 1.18, STOREY * 4, d * 1.18, y, 0, 1 + Math.floor(rnd() * 3), warm); }
    else for (let k = 0; k < 3; k++) if (rnd() < .6) put(x + (rnd() - .5) * w * .6, z + (rnd() - .5) * d * .6, 2 + rnd() * 3, 1.4 + rnd() * 2.4, 2 + rnd() * 3, y + h + 1.5, 0, layer, [.7, .7, .68], 1);
    // Signs on the walls that face the expressway, above the height of its barriers.
    if (road < 95 && h > 14 && rnd() < .75) { const p = world.pts[q.i], ax = p.x - x, az = p.z - z, side = Math.abs(ax) > Math.abs(az), s = Math.sign(side ? ax : az), up = y + h * (.55 + rnd() * .3), wide = rnd() < .45; signs.push({ x: x + (side ? s * (w / 2 + .35) : (rnd() - .5) * w * .5), z: z + (side ? (rnd() - .5) * d * .5 : s * (d / 2 + .35)), y: wide ? y + h + 4 : up, yaw: side ? s * Math.PI / 2 : s > 0 ? 0 : Math.PI, wide, k: Math.floor(rnd() * 16) }); }
  }

  const facade = layers(pic('facade'), 1024, true), data = layers(pic('facade_m'), 512, false);
  const mat = new T.MeshStandardMaterial({ envMap: env, envMapIntensity: 1, roughness: .8 });
  mat.onBeforeCompile = s => {
    s.uniforms.facade = { value: facade }; s.uniforms.data = { value: data };
    s.vertexShader = s.vertexShader.replace('#include <common>', '#include <common>\nattribute vec4 look; attribute vec3 size; varying vec4 vLook; varying vec3 vWall; varying float vHigh;').replace('#include <begin_vertex>', `#include <begin_vertex>
      vLook = look; vHigh = (position.y) * size.y; bool side = abs(normal.x) > .5; float run = side ? size.z : size.x, tile = look.x < 0. ? 20. : size.y > 0. ? 1. : 1.;
      vWall = vec3((side ? position.z * -normal.x : position.x * normal.z) * run, vHigh, abs(normal.y));`);
    s.fragmentShader = s.fragmentShader.replace('#include <common>', `#include <common>\nprecision highp sampler2DArray; uniform sampler2DArray facade, data; varying vec4 vLook; varying vec3 vWall; varying float vHigh;\nconst float FL[8] = float[8](${FLOORS.map(f => f.toFixed(1)).join(',')});`)
      .replace('#include <map_fragment>', `float layer = floor(abs(vLook.x) - .5), tall = FL[int(layer)] * ${STOREY}; vec3 at = vec3(vWall.x / tall + .13, vWall.y / tall, layer); vec4 info = texture(data, at); bool roof = vWall.z > .5, bare = vLook.x < 0.;
        vec3 c = texture(facade, at).rgb; if (roof || bare) { c = vec3(.34, .34, .33); info = vec4(0., .95, 0., 1.); } diffuseColor.rgb *= c * vLook.yzw; if (!roof && !bare) diffuseColor.rgb *= mix(.5, 1., smoothstep(0., 9., vHigh));`)
      .replace('#include <roughnessmap_fragment>', 'float roughnessFactor = clamp(info.g, .12, 1.);').replace('#include <metalnessmap_fragment>', 'float metalnessFactor = info.b * .7;')
      .replace('#include <emissivemap_fragment>', `#include <emissivemap_fragment>
        if (gAir.w > .01 && !roof && !bare) { // lamps on behind some of the windows
          const float COLS[8] = float[8](14., 6., 6., 6., 16., 16., 12., 14.); vec2 room = (at.xy - (layer > .5 && layer < 3.5 ? .077 : 0.)) * vec2(COLS[int(layer)], FL[int(layer)]), id = floor(room) + floor(vLook.yz * 977.), w = fwidth(room);
          float shop = step(vHigh, 6.), share = shop > .5 ? .7 : layer > .5 && layer < 3.5 ? .4 : .3, busy = gHash(vec2(id.y, vLook.w * 311.)), far = smoothstep(.3, .9, max(w.x, w.y)), h = gHash(id), on = mix(step(h, share * (.5 + busy)), share, far), tone = gHash(id.yx + 7.);
          float glassy = 1. - smoothstep(.12, .3, info.g); vec3 lamp = mix(vec3(1., .66, .34), vec3(.86, .94, 1.), step(layer > .5 && layer < 3.5 ? .8 : .45, tone));
          totalEmissiveRadiance += lamp * on * glassy * (.35 + .65 * mix(gHash(id + 31.), .5, far)) * (.06 + .22 * shop) * gAir.w; }
        totalEmissiveRadiance += diffuseColor.rgb * vec3(1., .82, .66) * (.012 + .03 * exp(-vHigh / 14.)) * gAir.w; // light from the streets below`);
    lit(s, 'out');
  };
  const box = new T.BoxGeometry(1, 1, 1).translate(0, .5, 0), m = new T.Matrix4(), Q = new T.Quaternion(); let count = 0;
  for (const list of tiles.values()) {
    const g = box.clone(), look = new Float32Array(list.length * 4), size = new Float32Array(list.length * 3), mesh = new T.InstancedMesh(g, mat, list.length); count += list.length;
    list.forEach((b, i) => { mesh.setMatrixAt(i, m.compose(new T.Vector3(b.x, b.y, b.z), Q, new T.Vector3(b.w, b.h, b.d))); look.set([(b.layer + 1) * (b.bare ? -1 : 1), ...b.tint], i * 4); size.set([b.w, b.h, b.d], i * 3); });
    g.setAttribute('look', new T.InstancedBufferAttribute(look, 4)); g.setAttribute('size', new T.InstancedBufferAttribute(size, 3)); mesh.computeBoundingSphere(); mesh.castShadow = mesh.receiveShadow = true; group.add(mesh);
  }

  // One sheet of sixteen upright signs and sixteen wide ones.
  const c = document.createElement('canvas'), x = c.getContext('2d'); c.width = 2048; c.height = 1024; const font = '"Yu Gothic UI","Hiragino Sans","Noto Sans JP","IPAGothic",sans-serif';
  SIGNS.forEach((word, i) => { const [bg, fg] = INK[(i * 5) % 8]; x.textAlign = 'center'; x.textBaseline = 'middle'; x.fillStyle = bg; x.fillRect(i * 128, 0, 128, 512); x.fillStyle = fg; const n = word.length, s = Math.min(112, 480 / n); x.font = `700 ${s}px ${font}`; [...word].forEach((ch, k) => x.fillText(ch === 'ー' ? '｜' : ch, i * 128 + 64, 256 + (k - (n - 1) / 2) * s));
    const u = i % 8 * 256, v = 512 + Math.floor(i / 8) * 256; x.fillStyle = INK[(i * 3 + 1) % 8][0]; x.fillRect(u, v, 256, 256); x.fillStyle = INK[(i * 3 + 1) % 8][1]; const f = Math.min(110, 230 / n); x.font = `700 ${f}px ${font}`; x.fillText(word, u + 128, v + 128); });
  const map = new T.CanvasTexture(c); map.colorSpace = T.SRGBColorSpace; map.anisotropy = 16; const P = [], N = [], U = [], I = [];
  for (const s of signs) { const w = s.wide ? 9 : 2, h = s.wide ? 5 : 8, cx = Math.cos(s.yaw), sx = Math.sin(s.yaw), b = P.length / 3; for (const [a, v] of [[-1, 0], [1, 0], [1, 1], [-1, 1]]) { P.push(s.x + cx * a * w / 2, s.y + (v - .5) * h, s.z - sx * a * w / 2); N.push(sx, 0, cx); const u0 = s.wide ? s.k % 8 / 8 : s.k / 16, uw = s.wide ? 1 / 8 : 1 / 16, v0 = s.wide ? (s.k < 8 ? .25 : 0) : .5; U.push(u0 + (a + 1) / 2 * uw, v0 + v * (s.wide ? .25 : .5)); } I.push(b, b + 1, b + 2, b, b + 2, b + 3); }
  const g = new T.BufferGeometry(); g.setAttribute('position', new T.Float32BufferAttribute(P, 3)); g.setAttribute('normal', new T.Float32BufferAttribute(N, 3)); g.setAttribute('uv', new T.Float32BufferAttribute(U, 2)); g.setIndex(I);
  const board = new T.MeshStandardMaterial({ map, emissiveMap: map, emissive: 0xffffff, emissiveIntensity: .22, roughness: .4, side: T.DoubleSide, envMap: env, envMapIntensity: 1 }); group.add(new T.Mesh(g, board));
  scene.add(group); return { group, beacons, board, count, signs: signs.length };
}
