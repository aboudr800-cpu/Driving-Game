// Draws the traffic: every vehicle of one kind is drawn at once, with its own paint, turning wheels and lights.
import * as T from 'three';
import FILE from './scenery/traffic.bin?inline';
import { bytes } from './bytes.js';
import { lit } from './lights.js';
import { SEMI, shift, SPOTS } from './shapes.js';
import { STEP } from './vehicle.js';
import { depthFor, STAND } from './thrift.js';

const MAX = 300, SEEN = 1500; // most vehicles, and how far off they are drawn
const DETAIL = [48, 170]; // metres from the eye where a vehicle goes over to its simpler, and its simplest, shape
const STREAKS = 460; // how far off a lamp can still be mirrored in a wet road
// `fine` keeps the pictures at full size and hands them straight to the graphics card; otherwise they are halved first.
export async function loadTraffic(renderer, fine = true) {
  const packed = await bytes(FILE), buf = await new Response(new Blob([packed]).stream().pipeThrough(new DecompressionStream('gzip'))).arrayBuffer();
  const n = new DataView(buf).getUint32(0, true), head = JSON.parse(new TextDecoder().decode(new Uint8Array(buf, 4, n))), base = 4 + n, full = head.size, S = fine ? full : full / 2, count = head.images.length;
  const map = new T.DataArrayTexture(null, S, S, count); map.colorSpace = T.SRGBColorSpace; map.minFilter = T.LinearMipmapLinearFilter; map.magFilter = T.LinearFilter; map.wrapS = map.wrapT = T.RepeatWrapping; map.generateMipmaps = true; map.anisotropy = 16;
  const pictures = head.images.map(([at, len]) => createImageBitmap(new Blob([new Uint8Array(buf, base + at, len)], { type: 'image/webp' }), { premultiplyAlpha: 'none', colorSpaceConversion: 'none' }));
  if (fine) {
    map.source.dataReady = false; map.needsUpdate = true; renderer.initTexture(map); map.generateMipmaps = false; const at = new T.Vector3();
    for (let i = 0; i < count; i++) { const one = new T.Texture(await pictures[i]); one.flipY = false; one.generateMipmaps = false; one.minFilter = T.LinearFilter; one.colorSpace = T.SRGBColorSpace; map.generateMipmaps = i === count - 1; renderer.copyTextureToTexture(one, map, null, at.set(0, 0, i)); one.dispose(); one.image.close(); }
  } else {
    // Halve them on a scratch graphics card texture: an ordinary canvas would throw away colour where the mask is zero.
    const px = new Uint8Array(S * S * 4 * count), cv = document.createElement('canvas').getContext('webgl2'), fb = [cv.createFramebuffer(), cv.createFramebuffer()], into = cv.createTexture(); cv.pixelStorei(cv.UNPACK_COLORSPACE_CONVERSION_WEBGL, cv.NONE);
    cv.bindTexture(cv.TEXTURE_2D, into); cv.texStorage2D(cv.TEXTURE_2D, 1, cv.RGBA8, S, S); cv.bindFramebuffer(cv.FRAMEBUFFER, fb[1]); cv.framebufferTexture2D(cv.FRAMEBUFFER, cv.COLOR_ATTACHMENT0, cv.TEXTURE_2D, into, 0);
    for (let i = 0; i < count; i++) { const bmp = await pictures[i], t = cv.createTexture(); cv.bindTexture(cv.TEXTURE_2D, t); cv.texImage2D(cv.TEXTURE_2D, 0, cv.RGBA, cv.RGBA, cv.UNSIGNED_BYTE, bmp); cv.bindFramebuffer(cv.READ_FRAMEBUFFER, fb[0]); cv.framebufferTexture2D(cv.READ_FRAMEBUFFER, cv.COLOR_ATTACHMENT0, cv.TEXTURE_2D, t, 0); cv.bindFramebuffer(cv.DRAW_FRAMEBUFFER, fb[1]); cv.blitFramebuffer(0, 0, full, full, 0, 0, S, S, cv.COLOR_BUFFER_BIT, cv.LINEAR);
      cv.bindFramebuffer(cv.READ_FRAMEBUFFER, fb[1]); cv.readPixels(0, 0, S, S, cv.RGBA, cv.UNSIGNED_BYTE, px.subarray(i * S * S * 4, (i + 1) * S * S * 4)); cv.deleteTexture(t); bmp.close(); }
    cv.getExtension('WEBGL_lose_context')?.loseContext(); map.image.data = px; map.needsUpdate = true;
  }
  const models = head.models.map(m => {
    const g = new T.BufferGeometry(), raw = new Uint16Array(buf, base + m.pos, m.verts * 4), pos = new Float32Array(m.verts * 3), layer = new Float32Array(m.verts), uv = Float32Array.from(new Int16Array(buf, base + m.uv, m.verts * 2), v => v / 4096);
    for (let i = 0; i < m.verts; i++) { for (let k = 0; k < 3; k++) pos[i * 3 + k] = m.lo[k] + raw[i * 4 + k] / 65535 * m.size[k]; layer[i] = raw[i * 4 + 3]; }
    g.setAttribute('position', new T.BufferAttribute(pos, 3)); g.setAttribute('normal', new T.InterleavedBufferAttribute(new T.InterleavedBuffer(new Int8Array(buf, base + m.nor, m.verts * 4), 4), 3, 0, true)); g.setAttribute('uv', new T.BufferAttribute(uv, 2)); g.setAttribute('layer', new T.BufferAttribute(layer, 1));
    g.setAttribute('hub', new T.BufferAttribute(new Float32Array(buf, base + m.hub, m.verts * 3), 3)); g.setIndex(new T.BufferAttribute(new Uint16Array(buf, base + m.idx, m.tris * 3), 1)); let radius = .3; for (let i = 0; i < m.verts; i++) { const r = g.attributes.hub.getZ(i); if (r) { radius = 1 / r; break; } } return { ...m, radius, geo: g };
  });
  return { models, map, letters: head.letters };
}

export class TrafficModel {
  constructor(scene, { models, map, letters }, glows) {
    this.glows = glows; this.glints = []; this.side = 1; this.eye = new T.Vector3(); this.zoom = 1;
    const paintwork = new T.MeshPhysicalMaterial({ roughness: .5, metalness: 0, clearcoat: 1, clearcoatRoughness: .06 }); this.time = { value: 0 }; this.lamps = { value: 0 };
    paintwork.onBeforeCompile = s => {
      s.uniforms.skins = { value: map }; s.uniforms.time = this.time; s.uniforms.lamps = this.lamps;
      s.vertexShader = s.vertexShader.replace('#include <common>', '#include <common>\nattribute float layer; attribute vec3 hub, paint; attribute vec3 state; varying vec3 vSkin, vPaint, vState, vSpot;')
        .replace('#include <beginnormal_vertex>', '#include <beginnormal_vertex>\nfloat spinA = -state.x * hub.z, spinC = cos(spinA), spinS = sin(spinA); mat2 spinM = mat2(spinC, spinS, -spinS, spinC); if (hub.z > 0.) objectNormal.yz = spinM * objectNormal.yz;')
        .replace('#include <begin_vertex>', '#include <begin_vertex>\nvSkin = vec3(uv, layer); vPaint = paint; vState = state; vSpot = position; if (hub.z > 0.) { transformed.yz = spinM * (transformed.yz - hub.xy) + hub.xy; vSpot.y = -1.; }');
      s.fragmentShader = s.fragmentShader.replace('#include <common>', '#include <common>\nuniform mediump sampler2DArray skins; uniform float time, lamps; varying vec3 vSkin, vPaint, vState, vSpot; float isPaint, isGlass, isLamp, isAmber, isWhite;')
        .replace('#include <map_fragment>', `vec4 skin = texture(skins, vec3(vSkin.xy, floor(vSkin.z + .5))); isPaint = smoothstep(.6, .95, skin.a); isGlass = 1. - smoothstep(.1, .4, skin.a); isAmber = isWhite = 0.;
          if (abs(vSkin.z - ${letters}.) < .5) { if (skin.a < .5) discard; isPaint = isGlass = 0.; } // signwriting
          if (vSkin.z < 1.5) { // lamp glass
            float top = max(skin.r, max(skin.g, skin.b)), sat = (top - min(skin.r, min(skin.g, skin.b))) / max(top, .02), warm = skin.g / max(skin.r, .02), red = smoothstep(.45, .7, sat) * step(skin.b, skin.r); isPaint = 0.; isGlass = 1.;
            isAmber = red * smoothstep(.1, .2, warm) * smoothstep(.02, .15, top); isLamp = vSpot.z > .8 ? red * (1. - smoothstep(.1, .2, warm)) * smoothstep(.02, .15, top) : 0.; isWhite = vSpot.z < -.8 && vSpot.y < 1.35 ? (1. - smoothstep(.3, .55, sat)) * smoothstep(.05, .3, top) : 0.;
          } else isLamp = vSpot.y > .3 && vSpot.z > .8 && vSkin.z > ${letters}.5 ? smoothstep(.12, .4, skin.r - max(skin.g, skin.b)) * (1. - isPaint) : 0.;
          diffuseColor.rgb = skin.rgb * mix(vec3(1.), vPaint * 1.15, isPaint);`)
        .replace('#include <roughnessmap_fragment>', 'float roughnessFactor = mix(mix(.72, .42, isPaint), .08, isGlass);')
        .replace('#include <clearcoat_normal_fragment_begin>', '#include <clearcoat_normal_fragment_begin>')
        .replace('#include <emissivemap_fragment>', `#include <emissivemap_fragment>
          { float blink = step(fract(time * 1.45), .5), mine = vState.z > 1.5 ? 1. : vState.z * vSpot.x > 0. ? 1. : 0.; totalEmissiveRadiance += isLamp * (vec3(1., .03, .015) * (.12 + .35 * lamps + 2.6 * vState.y * (1. - .5 * lamps)) + vec3(1., .16, .01) * 3. * blink * mine * step(.35, abs(vSpot.x)) * step(isAmber, .01));
            totalEmissiveRadiance += isAmber * vec3(1., .3, .015) * (.1 * lamps + 3.4 * blink * mine) + isWhite * vec3(1., .94, .84) * 5. * lamps; }`)
        .replace('#include <lights_physical_fragment>', '#include <lights_physical_fragment>\nmaterial.clearcoat = max(isPaint, isGlass);')
        // The underside and wheel wells sit in the vehicle's own shade.
        .replace('#include <aomap_fragment>', '#include <aomap_fragment>\n{ float low = mix(.3, 1., smoothstep(.0, .75, vSpot.y < 0. ? .4 : vSpot.y)); reflectedLight.indirectDiffuse *= low; reflectedLight.indirectSpecular *= low; }'); lit(s);
    };
    this.kinds = {};
    // Under a car the sky is hidden. The dark stays beneath the body and is gone a hand's width outside it; everything beyond that is
    // left to the real shadows. Street lamps reach under from all sides, so it is weaker at night.
    const flat = new T.PlaneGeometry(1, 1).rotateX(-Math.PI / 2), shade = new T.ShaderMaterial({ uniforms: { lamps: this.lamps }, transparent: true, depthWrite: false, polygonOffset: true, polygonOffsetFactor: -3, polygonOffsetUnits: -3,
      vertexShader: 'varying vec2 p; varying vec2 size; void main() { p = uv * 2. - 1.; size = vec2(length(instanceMatrix[0].xyz), length(instanceMatrix[2].xyz)); gl_Position = projectionMatrix * modelViewMatrix * instanceMatrix * vec4(position, 1.); }',
      fragmentShader: 'varying vec2 p; varying vec2 size; uniform float lamps; void main() { vec2 b = size * .5 - .2, d = abs(p) * size * .5 - b + .5; float out_ = length(max(d, 0.)) + min(max(d.x, d.y), 0.) - .5, a = smoothstep(.16, -.5, out_); gl_FragColor = vec4(0., 0., 0., a * mix(.8, .55, lamps)); }' });
    this.shade = new T.InstancedMesh(flat, shade, MAX * 2); this.shade.frustumCulled = false; this.shade.renderOrder = 1; this.shade.count = 0; this.group = new T.Group(); this.group.add(this.shade); scene.add(this.group);
    // Each vehicle's own headlights on the road ahead of it.
    this.pool = new T.InstancedMesh(new T.PlaneGeometry(1, 1).rotateX(-Math.PI / 2), new T.ShaderMaterial({ transparent: true, premultipliedAlpha: true, /* adds light and leaves alpha, which says how the road mirrors, alone */ depthWrite: false, blending: T.AdditiveBlending, polygonOffset: true, polygonOffsetFactor: -4, polygonOffsetUnits: -4, uniforms: { lamps: this.lamps },
      vertexShader: 'attribute vec3 wall; varying vec2 p; varying float d, clear; void main() { p = vec2(uv.x * 2. - 1., uv.y); clear = mix(wall.x, wall.y, p.y) + p.x * 4.25 * wall.z; vec4 v = modelViewMatrix * instanceMatrix * vec4(position, 1.); d = length(v.xyz); gl_Position = projectionMatrix * v; }',
      fragmentShader: 'varying vec2 p; varying float d, clear; uniform float lamps; void main() { if (clear < .3) discard; float w = .26 + .74 * p.y, a = exp(-p.x * p.x / (w * w) * 4.) * smoothstep(0., .12, p.y) * exp(-p.y * 3.4) * smoothstep(1., .7, p.y) * smoothstep(1., .75, abs(p.x)); gl_FragColor = vec4(vec3(1., .95, .87) * a * .034 * lamps * exp(-d * .0025), 0.); }' }), MAX);
    this.pool.geometry.setAttribute('wall', this.wall = new T.InstancedBufferAttribute(new Float32Array(MAX * 3), 3)); // metres from the middle of the road where the light starts and ends, and which way that grows: the barrier stops it
    this.pool.frustumCulled = false; this.pool.renderOrder = 2; this.pool.count = 0; this.group.add(this.pool);
    for (const m of models) {
      const g = m.geo; g.setAttribute('paint', new T.InstancedBufferAttribute(new Float32Array(MAX * 3), 3)); g.setAttribute('state', new T.InstancedBufferAttribute(new Float32Array(MAX * 3), 3));
      const mesh = new T.InstancedMesh(g, paintwork, MAX); mesh.frustumCulled = false; mesh.castShadow = mesh.receiveShadow = true; mesh.count = 0; mesh.instanceMatrix.setUsage(T.DynamicDrawUsage); this.kinds[m.name] = depthFor(mesh); mesh.userData = m; this.group.add(mesh);
    }
    // The finer shapes of each vehicle are only for the eye. Their shadows and reflections come from the next simpler one, standing in the same places.
    this.fine = []; for (const m of models) { const full = this.kinds[m.name], less = this.kinds[m.name.endsWith('~1') ? m.name.replace('~1', '~2') : m.name + '~1']; if (!less) continue; const g = new T.BufferGeometry(); g.setIndex(less.geometry.index); for (const k in less.geometry.attributes) g.setAttribute(k, (k === 'paint' || k === 'state' ? full : less).geometry.attributes[k]);
      const mesh = full.userData.stand = new T.InstancedMesh(g, paintwork, 1); mesh.instanceMatrix = full.instanceMatrix; mesh.count = 0; mesh.frustumCulled = false; mesh.castShadow = mesh.receiveShadow = true; mesh.layers.set(STAND); full.castShadow = false; this.group.add(depthFor(mesh)); this.fine.push(full); }
  }

  put(kind, x, y, z, yaw, pitch, roll, paint, dist, brake, signal) {
    const e = this.eye, far = Math.hypot(e.x - x, e.y - y, e.z - z) * this.zoom, mesh = this.kinds[far > DETAIL[1] ? kind + '~2' : far > DETAIL[0] ? kind + '~1' : kind] ?? this.kinds[kind], i = mesh.count++, m = mesh.userData; _e.set(pitch, yaw, roll, 'YXZ'); _m.makeRotationFromEuler(_e); _m.setPosition(x, y, z); mesh.setMatrixAt(i, _m);
    _c.setHex(paint); mesh.geometry.attributes.paint.setXYZ(i, _c.r, _c.g, _c.b); mesh.geometry.attributes.state.setXYZ(i, dist % (2 * Math.PI * m.radius), brake, signal);
    _m.scale(_v.set(m.width + .4, 1, m.length + .4)); _m.elements[13] += .025; this.shade.setMatrixAt(this.shade.count++, _m);
  }

  // Glows for the lamps at both ends, and the beam on the road. `front` is false for a trailer, `rear` for the cab that pulls it.
  // `name` picks the lamps, `back` is how far behind x, z the middle of the model is, `sunk` how far it has been lowered.
  shine(c, name, len, x, y, z, yaw, pitch, front, rear, back = 0, sunk = 0) {
    const on = this.lamps.value, fx = -Math.sin(yaw), fz = -Math.cos(yaw), rx = -fz, rz = fx, spots = SPOTS[name], tilt = Math.sin(pitch), eye = this.eye, ex = eye.x - x, ez = eye.z - z, d = Math.hypot(ex, ez), facing = (ex * fx + ez * fz) / (d + .1), rise = tilt * len / 2; if (d > SEEN) return; const near = 1 - Math.min(1, Math.max(0, (d - 1120) / 180)); // lights grow out of the dark long before a car joins the road
    const lamp = ([w, h, b], s, r, g, bl, size, carry) => { const on = -b - back, come = near * Math.max(1, d / (size * 400)) ** carry; // a lamp smaller than a pixel still shines like one
      this.glows.add(x + fx * on + rx * w * s, y + h - sunk + tilt * on, z + fz * on + rz * w * s, r * come, g * come, bl * come, size); };
    const shone = ([w, h], end, power) => { power *= (1 - (d / STREAKS) ** 2) * Math.max(1, d / 80) ** .7; for (const s of [-1, 1]) this.glints.push([x + fx * end + rx * w * s, y + h, z + fz * end + rz * w * s, power, d, this.side]); }; // each lamp has its own streak on a wet road
    // Lamps point along the road: they fade as they turn side on, and a wet road only mirrors the ones that shine towards you.
    const turned = (f, from, to) => { const k = Math.min(1, Math.max(0, (f - from) / (to - from))); return k * k * (3 - 2 * k); };
    if (front && on > .03) {
      if (facing > .02) { const a = on * (.5 * turned(facing, .02, .4) + 4.2 * facing ** 6), m = turned(facing, .3, .85); for (const p of spots.front) for (const s of [-1, 1]) lamp(p, s, a, a * .94, a * .84, .62, .6); if (d < STREAKS && m > .01) shone(spots.front[0], len * .5, .8 * on * m); }
      if (d < 1000) { _e.set(pitch, yaw, 0, 'YXZ'); _m.makeRotationFromEuler(_e); _m.setPosition(x + fx * (len / 2 + 11), y + .035 + rise * 1.9 * (len / 2 + 11) / len, z + fz * (len / 2 + 11)); _m.scale(_v.set(8.5, 1, 22)); const near = this.world.road(x + fx * len / 2, z + fz * len / 2, _a), far = this.world.road(x + fx * (len / 2 + 22), z + fz * (len / 2 + 22), _b); this.wall.setXYZ(this.pool.count, near.lat < Infinity ? near.lat * this.side : 99, far.lat < Infinity ? far.lat * this.side : 99, near.lat < Infinity ? (rz * near.dx - rx * near.dz) * this.side : 0); this.pool.setMatrixAt(this.pool.count++, _m); }
    }
    const red = Math.max(on * .4, c.brake * (.5 + .4 * on)) * turned(-facing, -.02, .35), m = turned(-facing, .3, .85); if (rear && red > .02) { for (const p of spots.rear) for (const s of [-1, 1]) lamp(p, s, red * 1.5, red * .06, red * .03, .46, .95); if (d < STREAKS && m > .01) shone(spots.rear[0], -len * .5, -red * .22 * m); }
  }

  // k is how far the picture is between the last two physics steps.
  update(traffic, k, dt, friends = []) {
    this.world = traffic.world; this.time.value += dt; for (const m of Object.values(this.kinds)) m.count = 0; this.shade.count = this.pool.count = 0; this.glints.length = 0;
    for (const c of traffic.list) {
      if ((c.x - this.eye.x) ** 2 + (c.z - this.eye.z) ** 2 > SEEN * SEEN) continue; // near another player, far from us
      const x = c.px + (c.x - c.px) * k, z = c.pz + (c.z - c.pz) * k, yaw = c.pyaw + Math.atan2(Math.sin(c.yaw - c.pyaw), Math.cos(c.yaw - c.pyaw)) * k, q = traffic.world.road(x, z, _q); if (!(Math.abs(q.lat) < 40)) continue; this.side = q.lat < 0 ? -1 : 1;
      const w = traffic.world, slope = (w.pts[w.step(q.i, 1)].y - w.pts[q.i].y) / traffic.gap, along = -Math.sin(yaw) * q.dx - Math.cos(yaw) * q.dz, y = q.y + q.lat * q.bank, dist = c.roll - c.v * STEP * (1 - k);
      c.dive = (c.dive ?? 0) + ((c.loose ? -c.brake * 4 : c.acc) - (c.dive ?? 0)) * Math.min(1, dt * 5); const pitch = Math.atan(slope * along) + (c.heavy ? 0 : clamp(c.dive * .0045, -.03, .012)), roll = Math.atan(q.bank * along);
      if (!c.rig) { this.put(c.kind, x, y, z, yaw, pitch, roll, c.paint, dist, c.brake, c.signal); this.shine(c, c.kind, c.length, x, y, z, yaw, Math.atan(slope * along), true, true); continue; }
      // The semi's cab leads and its trailer follows the same road behind it.
      const m = this.kinds; for (const [kind, off] of SEMI) { const paint = kind === 'semi' ? c.paint : c.load;
        const p = w && traffic.spot(c.s - c.v * STEP * (1 - k) * c.side + off * c.side, c.lat * c.side, _p), h = Math.atan2(-p.dx * c.side, -p.dz * c.side) - (c.slip ?? 0); this.put(kind, p.x, p.y, p.z, h, Math.atan(p.slope * c.side), Math.atan(p.bank * c.side), paint, dist, c.brake, c.signal); this.shine(c, kind, m[kind].userData.length, p.x, p.y, p.z, h, Math.atan(p.slope * c.side), kind === 'semi', kind !== 'semi');
      }
    }
    // Friends' cars have their own detailed models; here they only get lights and shade.
    for (const { car: c, model } of friends) { // lamps follow the body as it is drawn, so they can never sit beside it
      const p = model.group.position, s = c.spec, f = _v.set(0, 0, -1).applyQuaternion(model.group.quaternion).clone(), yaw = Math.atan2(-f.x, -f.z), pitch = Math.asin(clamp(f.y, -1, 1)), y = p.y - s.cgHeight; this.side = traffic.world.road(p.x, p.z, _q).lat < 0 ? -1 : 1; this.shine({ brake: c.braking ? 1 : 0 }, s.id, s.length, p.x, y, p.z, yaw, pitch, c.beams, true, shift(s), s.drop);
      _e.set(pitch, yaw, 0, 'YXZ'); _m.makeRotationFromEuler(_e); _m.setPosition(p.x, y + .03, p.z); _m.scale(_v.set(s.width + .3, 1, s.length + .4)); this.shade.setMatrixAt(this.shade.count++, _m);
    }
    for (const m of Object.values(this.kinds)) { const s = m.userData.stand; if (s) { s.count = m.count; s.visible = m.count > 0; } if (!(m.visible = m.count > 0)) continue; for (const a of [m.instanceMatrix, m.geometry.attributes.paint, m.geometry.attributes.state]) { a.clearUpdateRanges(); a.addUpdateRange(0, m.count * a.itemSize); a.needsUpdate = true; } } this.shade.instanceMatrix.needsUpdate = this.pool.instanceMatrix.needsUpdate = true; this.wall.needsUpdate = true; this.pool.visible = this.lamps.value > .03;
  }
}
const clamp = (x, a, b) => Math.max(a, Math.min(b, x)), _m = new T.Matrix4(), _e = new T.Euler(), _v = new T.Vector3(), _c = new T.Color(), _p = {}, _q = {}, _a = {}, _b = {};
