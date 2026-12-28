// The camera: keeps full-range light, adapts to brightness like an eye, adds a soft glow and develops the picture like film.
import * as T from 'three';
import { FullScreenQuad } from 'three/addons/postprocessing/Pass.js';
import { UnrealBloomPass } from 'three/addons/postprocessing/UnrealBloomPass.js';

const VERTEX = 'varying vec2 vUv; void main() { vUv = uv; gl_Position = vec4(position.xy, 0., 1.); }';
const quad = (fragmentShader, uniforms) => new FullScreenQuad(new T.ShaderMaterial({ vertexShader: VERTEX, fragmentShader, uniforms, depthTest: false, depthWrite: false }));
const target = (size, o) => new T.WebGLRenderTarget(size, size, { type: T.HalfFloatType, depthBuffer: false, ...o });

const MOVERS = 12, SHUTTER = 1 / 55, _v = new T.Vector3();

export class Post {
  constructor(renderer) {
    this.renderer = renderer; renderer.toneMapping = T.AgXToneMapping; renderer.toneMappingExposure = 1;
    this.meter = target(64, { generateMipmaps: true, minFilter: T.LinearMipmapLinearFilter }); this.eyes = [0, 1].map(() => target(1, { type: T.FloatType, minFilter: T.NearestFilter, magFilter: T.NearestFilter }));
    this.measure = quad(`varying vec2 vUv; uniform sampler2D map; void main() { vec3 c = texture2D(map, vUv).rgb; uvec3 b = floatBitsToUint(c) & uvec3(0x7f800000u); if (b.x == 0x7f800000u || b.y == 0x7f800000u || b.z == 0x7f800000u) c = vec3(0.); c = clamp(c, 0., 4.); /* a broken pixel would read as blinding light */ float l = log2(max(dot(c, vec3(.2126, .7152, .0722)), .002)), w = mix(1., .3, smoothstep(.42, .7, vUv.y)); gl_FragColor = vec4(l * w, w, 0., 1.); /* the road counts for more than the sky */ }`, { map: { value: null } });
    // The meter reads the average of the scene. Eyes get used to light faster than to the dark, and never fully even it out.
    this.adapt = quad(`uniform sampler2D meter, last; uniform float dt; void main() { vec2 all = textureLod(meter, vec2(.5), 6.).rg; float seen = all.x / all.y, was = texture2D(last, vec2(.5)).r, now = dt < 0. ? seen : was + (seen - was) * (1. - exp(-dt * (seen > was ? 2.6 : 1.3))); gl_FragColor = vec4(now, 0., 0., 1.); }`, { meter: { value: this.meter.texture }, last: { value: null }, dt: { value: -1 } });
    // Corners, seams and the ground under things get less light from the sky. Worked out at half size from how far away everything is.
    const see = `uniform sampler2D depth; uniform vec2 px, lens; uniform float near, far;
      float away(vec2 p) { float d = textureLod(depth, p, 0.).x; return near * far / (far - d * (far - near)); }`;
    this.corners = quad(`varying vec2 vUv; ${see} vec3 at(vec2 p) { float z = away(p); return vec3((p * 2. - 1.) * lens * z, -z); }
      void main() {
        vec3 p = at(vUv); float z = -p.z; if (z > 260.) { gl_FragColor = vec4(1., 0., 0., 1.); return; }
        vec3 r = at(vUv + vec2(px.x, 0.)) - p, l = p - at(vUv - vec2(px.x, 0.)), u = at(vUv + vec2(0., px.y)) - p, d = p - at(vUv - vec2(0., px.y)); vec3 n = normalize(cross(abs(r.z) < abs(l.z) ? r : l, abs(u.z) < abs(d.z) ? u : d));
        float reach = clamp(z * .13, .07, 1.6), wide = min(reach / (z * lens.y * 2.), .16), turn = 6.2831 * fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(.06711056, .00583715)))), sum = 0.;
        for (float i = 0.; i < 12.; i++) { float a = turn + i * 2.399963, s = sqrt((i + .5) / 12.) * wide; vec3 v = at(vUv + vec2(cos(a) * lens.y / lens.x, sin(a)) * s) - p; float q = dot(v, v), f = max(0., 1. - q / (reach * reach)); sum += f * f * max(0., dot(v, n) - .004 * z) / (sqrt(q) + .02 * reach); }
        gl_FragColor = vec4(mix(pow(max(0., 1. - sum / 12. * 2.6), 1.25), 1., smoothstep(140., 260., z)), 0., 0., 1.);
      }`, { depth: { value: null }, px: { value: new T.Vector2() }, lens: { value: new T.Vector2() }, near: { value: 1 }, far: { value: 2 } });
    this.soften = quad(`varying vec2 vUv; ${see} uniform sampler2D ao; void main() { float z = away(vUv), sum = 0., all = 0.; for (float x = -1.5; x < 2.; x++) for (float y = -1.5; y < 2.; y++) { vec2 p = vUv + vec2(x, y) * px; float w = exp(-abs(away(p) - z) / (z * .02 + .01)); sum += textureLod(ao, p, 0.).r * w; all += w; } gl_FragColor = vec4(all > .01 ? sum / all : 1., 0., 0., 1.); }`, { ...this.corners.material.uniforms, ao: { value: null } });
    this.develop = quad(`varying vec2 vUv; uniform sampler2D map, eye, ao; uniform float bright, shade; uniform vec2 dot_;
      float grain(vec2 p) { return fract(52.9829189 * fract(dot(p, vec2(.06711056, .00583715)))); }
      void main() {
        float seen = texture2D(eye, vec2(.5)).r, e = clamp(exp2(-2.45 - (seen + 2.45) * .72) / .183 * .47, .3, 5.5) * bright;
        vec3 c = texture2D(map, vUv).rgb;
        if (shade > 0.) { // crisper edges, never brighter or darker than what is next to them; then the corners
          vec3 a = texture2D(map, vUv + vec2(dot_.x, 0.)).rgb, b = texture2D(map, vUv - vec2(dot_.x, 0.)).rgb, d = texture2D(map, vUv + vec2(0., dot_.y)).rgb, f = texture2D(map, vUv - vec2(0., dot_.y)).rgb; c = clamp(c + (c - (a + b + d + f) * .25) * .55, min(c, min(min(a, b), min(d, f))), max(c, max(max(a, b), max(d, f))));
          c *= mix(1., texture2D(ao, vUv).r, shade * smoothstep(1.6, .5, dot(c, vec3(.2126, .7152, .0722)) * e)); }
        c *= e * vec3(1.03, 1., .94); vec2 v = vUv - .5; c *= 1. - .32 * smoothstep(.25, .95, dot(v, v) * 1.9);
        c = toneMapping(c); c = pow(max(c, 0.), vec3(1.28)); float l = dot(c, vec3(.2126, .7152, .0722)); c = clamp(mix(vec3(l), c, 1.2), 0., 1.);
        gl_FragColor = vec4(c, 1.);
        #include <colorspace_fragment>
        gl_FragColor.rgb += (grain(gl_FragCoord.xy) - .5) / 255.; // breaks up bands in smooth skies
      }`, { map: { value: null }, eye: { value: null }, bright: { value: 1 }, ao: { value: null }, shade: { value: 0 }, dot_: { value: new T.Vector2() } }); this.half = [0, 1].map(() => target(4, { type: T.UnsignedByteType, format: T.RedFormat }));
    this.wet = [0, 1].map(() => target(4)); this.trace = quad(`varying vec2 vUv; ${see} uniform sampler2D map; uniform vec3 sky; vec3 at(vec2 p) { float z = away(p); return vec3((p * 2. - 1.) * lens * z, -z); } vec2 seen(vec3 p) { return p.xy / (lens * -p.z) * .5 + .5; }
      void main() {
        gl_FragColor = vec4(0.); float much = 1. - textureLod(map, vUv, 0.).a; if (much < .015) return;
        vec3 p = at(vUv); float far_ = -p.z; if (far_ > 600.) return; vec2 o = px * 2.; vec3 r = at(vUv + vec2(o.x, 0.)) - p, l = p - at(vUv - vec2(o.x, 0.)), u = at(vUv + vec2(0., o.y)) - p, d = p - at(vUv - vec2(0., o.y)), n = normalize(cross(abs(r.z) < abs(l.z) ? r : l, abs(u.z) < abs(d.z) ? u : d));
        float grain = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(.06711056, .00583715)))), grain2 = fract(grain * 61.7 + .37);
        vec3 look = normalize(p), way = reflect(look, normalize(n + vec3((grain - .5) * .012, (grain2 - .5) * .03, 0.))); if (dot(way, n) < .002) way = normalize(way + n * .01);
        float step_ = .12 + far_ * .012, s = step_ * (.5 + grain), last = 0.; vec2 hit = vec2(-1.); vec3 q; vec2 e;
        for (int i = 0; i < 40; i++) {
          q = p + way * s; if (q.z > -near) break; e = seen(q); if (e.x < 0. || e.x > 1. || e.y > 1. || e.y < 0.) break; float gap = -q.z - away(e);
          if (gap > 0. && gap < max((s - last) * 2.2, .5 + s * .04)) { float a = last, b = s; for (int k = 0; k < 5; k++) { float m = (a + b) * .5; vec3 v = p + way * m; if (-v.z > away(seen(v))) b = m; else a = m; } e = seen(p + way * b); hit = e; break; }
          last = s; s = s * 1.17 + step_; if (s > 1800.) { hit = e; break; }
        }
        if (hit.x < 0.) return; vec2 edge = smoothstep(vec2(0.), vec2(.09, .06), hit) * smoothstep(vec2(1.), vec2(.91, .94), hit); vec3 c = min(textureLod(map, hit, 0.).rgb, vec3(5.));
        gl_FragColor = vec4(c - sky, 1.) * much * edge.x * edge.y * smoothstep(600., 350., far_);
      }`, { map: { value: null }, depth: { value: null }, px: { value: new T.Vector2() }, lens: { value: new T.Vector2() }, near: { value: 1 }, far: { value: 2 }, sky: { value: new T.Color() } });
    // Light in the air between things that stand before the sun: from each point towards the sun, how much open sky is there?
    this.shafts = quad(`varying vec2 vUv; uniform sampler2D depth; uniform vec2 sun; uniform float wide; void main() { vec2 way = (sun - vUv) * .85; float grain = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(.06711056, .00583715)))), sum = 0., all = 0.;
      for (float i = 0.; i < 26.; i++) { vec2 p = vUv + way * (i + grain) / 26.; float w = 1. - i / 40.; vec2 o = (p - sun) * vec2(wide, 1.); sum += (textureLod(depth, clamp(p, 0., 1.), 0.).x > .99999 ? 1. : 0.) * w * exp(-dot(o, o) * 7.); all += w; }
      vec2 o = (vUv - sun) * vec2(wide, 1.); gl_FragColor = vec4(vec3(sum / all * exp(-dot(o, o) * 1.3)), 1.); }`, { depth: { value: null }, sun: { value: new T.Vector2() }, wide: { value: 1 } });
    // Sunlight hanging in the air, seen from any side: along every line of sight, how much of the air is reached by the sun, and how much stands in the shade of trees and rock?
    // It asks the same shadow pictures as everything else. Thickest near the ground, brightest when looking towards the sun.
    this.haze = quad(`varying vec2 vUv; ${see} uniform sampler2DShadow shade; uniform mat4 there[2], back; uniform vec3 from, sun; uniform float ground;
      void main() {
        float z = away(vUv), grain = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(.06711056, .00583715)))), sum = 0., last = 0.; vec3 way = (back * vec4((vUv * 2. - 1.) * lens, -1., 0.)).xyz; float stretch = length(way), end = min(z, 150.); vec3 D = way / stretch;
        for (float i = 0.; i < 18.; i++) { float a = (i + grain) / 18., s = end * a * (.35 + .65 * a), part = s - last; last = s; vec3 p = from + way * s; vec4 q = there[s < 42. ? 0 : 1] * vec4(p, 1.); q.xyz /= q.w; float lit = q.z > 1. ? 1. : texture(shade, q.xyz); sum += lit * part * stretch * exp(-max(0., p.y - ground) / 22.) * exp(-s / 220.); }
        float c = max(0., dot(D, sun)); gl_FragColor = vec4(vec3(sum / 60. * (.3 + .5 * c * c + 2.4 * pow(c, 9.))), 1.);
      }`, { depth: { value: null }, shade: { value: null }, there: { value: [new T.Matrix4(), new T.Matrix4()] }, back: { value: new T.Matrix4() }, from: { value: new T.Vector3() }, sun: { value: new T.Vector3() }, ground: { value: 0 }, px: { value: new T.Vector2() }, lens: { value: new T.Vector2() }, near: { value: 1 }, far: { value: 2 } }); this.mist = [0, 1].map(() => target(4));
    // What moved while the shutter was open is smeared along its way. Everything stands still in the world except the cars, which come as boxes with their own speed;
    // so the road streams past while your own car, and those keeping up with you, stay sharp.
    // Motion blur. First how far each point of the picture moved, and which points are cars. Cars stay sharp, and nothing around them may borrow
    // their colours: otherwise a pale copy of the car hangs beside it at speed.
    this.flow = quad(`varying vec2 vUv; ${see} uniform vec4 box[CARS], ahead[CARS], rise[CARS]; uniform mat4 before; uniform float open; uniform int cars;
      void main() {
        float z = away(vUv); vec3 v = vec3((vUv * 2. - 1.) * lens * z, -z);
        if (z < 160.) for (int i = 0; i < cars; i++) { vec3 o = v - box[i].xyz, f = ahead[i].xyz, r = rise[i].xyz; if (abs(dot(o, f)) < box[i].w && abs(dot(o, cross(f, r))) < ahead[i].w && abs(dot(o, r)) < rise[i].w) { gl_FragColor = vec4(0., 0., 1., 1.); return; } }
        vec4 q = before * vec4(v, 1.); vec2 go = q.w > .05 ? (vUv - (q.xy / q.w * .5 + .5)) * open : vec2(0.); go *= min(1., .12 / max(length(go), 1e-6)); gl_FragColor = vec4(go, 0., 1.);
      }`.replaceAll('CARS', MOVERS), { depth: { value: null }, px: { value: new T.Vector2() }, lens: { value: new T.Vector2() }, near: { value: 1 }, far: { value: 2 }, open: { value: 0 }, cars: { value: 0 }, before: { value: new T.Matrix4() }, ...Object.fromEntries(['box', 'ahead', 'rise'].map(k => [k, { value: Array.from({ length: MOVERS }, () => new T.Vector4()) }])) });
    this.smear = quad(`varying vec2 vUv; ${see} uniform sampler2D map, rays, mist, flow; uniform vec3 sunlight, hanging; uniform float open;
      void main() {
        vec3 c = textureLod(map, vUv, 0.).rgb;
        if (open > 0.) { vec4 f = textureLod(flow, vUv, 0.); vec2 go = f.xy;
          if (f.z < .5 && dot(go / px, go / px) > .7) { float z = away(vUv), all = 1., grain = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(.06711056, .00583715)))) - .5; for (float i = 0.; i < 18.; i++) { vec2 p = vUv + go * ((i + .5 + grain) / 18. - .5); if (p.x < 0. || p.y < 0. || p.x > 1. || p.y > 1. || away(p) < z * .8 - .2 || textureLod(flow, p, 0.).z + textureLod(flow, p + px, 0.).z + textureLod(flow, p - px, 0.).z > 0.) continue; c += min(textureLod(map, p, 0.).rgb, vec3(60.)); all++; } c /= all; }
        }
        gl_FragColor = vec4(c + sunlight * textureLod(rays, vUv, 0.).r + hanging * textureLod(mist, vUv, 0.).r, 1.);
      }`, { map: { value: null }, rays: { value: null }, mist: { value: null }, hanging: { value: new T.Color() }, flow: { value: null }, depth: { value: null }, px: { value: new T.Vector2() }, lens: { value: new T.Vector2() }, near: { value: 1 }, far: { value: 2 }, sunlight: { value: new T.Color() }, open: { value: 0 } });
    this.copy = quad('varying vec2 vUv; uniform sampler2D map; void main() { gl_FragColor = texture2D(map, vUv); }', { map: { value: null } }); this.copy.material.blending = T.NoBlending; this.lastView = new T.Matrix4(); this.seen = false;
    this.blur = quad(`varying vec2 vUv; uniform sampler2D map; uniform vec2 px; void main() { vec4 c = vec4(0.); float all = 0.; for (float y = -3.; y < 4.; y++) for (float x = -1.; x < 2.; x++) { float w = exp(-x * x * .6 - y * y * .16); c += textureLod(map, vUv + vec2(x, y) * px, 0.) * w; all += w; } c /= all; vec3 b = c.rgb; if (!(b.x + b.y + b.z < 1000.)) b = vec3(0.); gl_FragColor = vec4(b, 0.); }`, { map: { value: null }, px: { value: new T.Vector2() } });
    this.lay = quad('varying vec2 vUv; uniform sampler2D map; void main() { gl_FragColor = vec4(texture2D(map, vUv).rgb, 0.); }', { map: { value: null } }); Object.assign(this.lay.material, { transparent: true, blending: T.CustomBlending, blendEquation: T.AddEquation, blendSrc: T.OneFactor, blendDst: T.OneFactor });
    this.bloom = new UnrealBloomPass(new T.Vector2(256, 256), .035, .6, 1.4); this.fresh = true; this.samples = 4;
  }

  // Everything a wet road mirrors: from each point the light is followed upwards and forwards until it meets something in the picture.
  // Call after the world is drawn, with the camera it was drawn with. `sky` is what the road already took its own reflection to be.
  mirror(camera, sky, wet) {
    if (!this.glow || wet < .03) return; const r = this.renderer, u = this.trace.material.uniforms, t = Math.tan(camera.fov * Math.PI / 360), auto = r.autoClear; r.setRenderTarget(null); r.autoClear = false;
    u.map.value = this.scene.texture; u.depth.value = this.scene.depthTexture; u.px.value.set(1 / this.scene.width, 1 / this.scene.height); u.lens.value.set(t * camera.aspect, t); u.near.value = camera.near; u.far.value = camera.far; u.sky.value.copy(sky);
    r.setRenderTarget(this.wet[0]); this.trace.render(r); const b = this.blur.material.uniforms; b.map.value = this.wet[0].texture; b.px.value.set(1 / this.wet[0].width, 1 / this.wet[0].height); r.setRenderTarget(this.wet[1]); this.blur.render(r); this.lay.material.uniforms.map.value = this.wet[1].texture; r.setRenderTarget(this.scene); this.lay.render(r); r.autoClear = auto;
  }

  // The open shutter and the light in the air. Call after the world is drawn, with the camera it was drawn with. `sun` is its direction, `light` its colour there,
  // `amount` how long the shutter stays open (0 to 1), and `movers` the cars: { x, y, z, yaw, length, width, vx, vy, vz }.
  // `shadow` is the sun's own, `hanging` the colour of light in the air and `ground` the height it is thickest at.
  air(camera, dt, sun, light, amount, movers, shadow, hanging, ground) {
    if (!this.glow) return; const r = this.renderer, auto = r.autoClear, t = Math.tan(camera.fov * Math.PI / 360), u = this.smear.material.uniforms, w = this.scene.width, h = this.scene.height; camera.updateMatrixWorld(); _v.copy(sun).transformDirection(camera.matrixWorldInverse);
    const ahead = -_v.z, lit = ahead > .12 && Math.max(light.r, light.g, light.b) > .01, on = amount > 0 && dt > 0 && this.seen && !this.fresh, misty = !!shadow?.map?.depthTexture && Math.max(hanging.r, hanging.g, hanging.b) > .001; if (!lit && !on && !misty) { this.lastView.multiplyMatrices(camera.projectionMatrix, camera.matrixWorldInverse); this.seen = true; return; } r.autoClear = false;
    u.rays.value = this.wet[1].texture; u.sunlight.value.setRGB(0, 0, 0); if (lit) { const s = this.shafts.material.uniforms; s.depth.value = this.scene.depthTexture; s.sun.value.set(_v.x / ahead / t / camera.aspect * .5 + .5, _v.y / ahead / t * .5 + .5); s.wide.value = camera.aspect; r.setRenderTarget(this.wet[0]); this.shafts.render(r); const b = this.blur.material.uniforms; b.map.value = this.wet[0].texture; b.px.value.set(1 / this.wet[0].width, 1 / this.wet[0].height); r.setRenderTarget(this.wet[1]); this.blur.render(r); u.sunlight.value.copy(light).multiplyScalar(Math.min(1, (ahead - .12) * 3)); }
    u.mist.value = this.mist[1].texture; u.hanging.value.setRGB(0, 0, 0); if (misty) { const s = this.haze.material.uniforms, b = this.blur.material.uniforms; s.depth.value = this.scene.depthTexture; s.shade.value = shadow.map.depthTexture; s.there.value.forEach((m, i) => m.copy(shadow._matrices[i])); s.back.value.copy(camera.matrixWorld); s.from.value.setFromMatrixPosition(camera.matrixWorld); s.sun.value.copy(sun).normalize(); s.ground.value = ground; s.lens.value.set(t * camera.aspect, t); s.near.value = camera.near; s.far.value = camera.far; r.setRenderTarget(this.mist[0]); this.haze.render(r); b.map.value = this.mist[0].texture; b.px.value.set(1 / this.mist[0].width, 1 / this.mist[0].height); r.setRenderTarget(this.mist[1]); this.blur.render(r); u.hanging.value.copy(hanging); }
    u.map.value = this.scene.texture; u.depth.value = this.scene.depthTexture; u.px.value.set(1 / w, 1 / h); u.lens.value.set(t * camera.aspect, t); u.near.value = camera.near; u.far.value = camera.far; _v.setFromMatrixPosition(camera.matrixWorld); const pace = this.seenFrom && dt > 0 ? Math.min(120, _v.distanceTo(this.seenFrom) / dt) : 0; this.pace = (this.pace ?? 0) + (pace - (this.pace ?? 0)) * Math.min(1, dt * 6); (this.seenFrom ??= new T.Vector3()).copy(_v);
    const fast = Math.min(1, Math.max(0, (this.pace - 18) / 55)); u.open.value = on ? amount * SHUTTER * (.8 + 3.2 * fast * fast * (3 - 2 * fast)) / dt : 0; // the faster the world goes by, the longer it streaks
    if (on) { const f = this.flow.material.uniforms, m4 = camera.matrixWorldInverse, n = f.cars.value = Math.min(MOVERS, movers.length); for (const k of ['depth', 'px', 'lens', 'near', 'far', 'open']) f[k].value = u[k].value; f.before.value.multiplyMatrices(this.lastView, camera.matrixWorld);
      for (let i = 0; i < n; i++) { const m = movers[i], half = m.height / 2, up = m.up; _v.set(m.x + up.x * half, m.y + half * up.y + .012, m.z + up.z * half).applyMatrix4(m4); f.box.value[i].set(_v.x, _v.y, _v.z, m.length / 2 + .3); if (m.fwd) _v.copy(m.fwd); else _v.set(-Math.sin(m.yaw), 0, -Math.cos(m.yaw)).addScaledVector(up, -(-Math.sin(m.yaw) * up.x - Math.cos(m.yaw) * up.z)).normalize(); _v.transformDirection(m4); f.ahead.value[i].set(_v.x, _v.y, _v.z, m.width / 2 + .3); _v.copy(up).transformDirection(m4); f.rise.value[i].set(_v.x, _v.y, _v.z, half); }
      this.flowing ??= target(4, { magFilter: T.LinearFilter, minFilter: T.LinearFilter }); this.flowing.setSize(w, h); r.setRenderTarget(this.flowing); this.flow.render(r); u.flow.value = this.flowing.texture; }
    this.lastView.multiplyMatrices(camera.projectionMatrix, camera.matrixWorldInverse); this.seen = true;
    this.spare ??= target(4); this.spare.setSize(w, h); r.setRenderTarget(this.spare); this.smear.render(r); this.copy.material.uniforms.map.value = this.spare.texture; r.setRenderTarget(this.scene); this.copy.render(r); r.autoClear = auto;
  }

  setSize(w, h, samples) {
    if (this.scene) { if (this.scene.width === w && this.scene.height === h && this.scene.samples === samples) return; this.scene.depthTexture?.dispose(); this.scene.dispose(); }
    this.scene = new T.WebGLRenderTarget(w, h, { type: T.HalfFloatType, samples, depthTexture: samples ? new T.DepthTexture(w, h, T.UnsignedIntType) : null }); for (const t of this.half) t.setSize(w >> 1, h >> 1); for (const t of [...this.wet, ...this.mist]) t.setSize(w >> 1, h >> 1); this.bloom.setSize(w, h); this.glow = samples > 0;
  }

  begin() { this.renderer.setRenderTarget(this.scene); }

  finish(dt, bright, camera) {
    const r = this.renderer, map = this.scene.texture, auto = r.autoClear; r.setRenderTarget(null);
    this.measure.material.uniforms.map.value = map; r.setRenderTarget(this.meter); this.measure.render(r);
    this.adapt.material.uniforms.last.value = this.eyes[0].texture; this.adapt.material.uniforms.dt.value = this.fresh ? -1 : dt; r.setRenderTarget(this.eyes[1]); this.adapt.render(r); this.eyes.reverse(); this.fresh = false;
    if (this.glow) this.bloom.render(r, null, this.scene, dt, false);
    const u = this.develop.material.uniforms; u.shade.value = this.glow ? .85 : 0; u.dot_.value.set(1 / this.scene.width, 1 / this.scene.height);
    if (this.glow) { const v = this.corners.material.uniforms, t = Math.tan(camera.fov * Math.PI / 360); v.depth.value = this.scene.depthTexture; v.px.value.set(2 / this.scene.width, 2 / this.scene.height); v.lens.value.set(t * camera.aspect, t); v.near.value = camera.near; v.far.value = camera.far;
      r.setRenderTarget(this.half[0]); this.corners.render(r); this.soften.material.uniforms.ao.value = this.half[0].texture; r.setRenderTarget(this.half[1]); this.soften.render(r); u.ao.value = this.half[1].texture; }
    u.map.value = map; u.eye.value = this.eyes[0].texture; u.bright.value = bright; r.setRenderTarget(null); this.develop.render(r); r.autoClear = auto;
  }
}
