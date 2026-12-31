// The camera: keeps full-range light, adapts to brightness like an eye, adds a soft glow and develops the picture like film.
import * as T from 'three';
import { FullScreenQuad } from 'three/addons/postprocessing/Pass.js';

const VERTEX = 'varying vec2 vUv; void main() { vUv = uv; gl_Position = vec4(position.xy, 0., 1.); }';
const quad = (fragmentShader, uniforms) => new FullScreenQuad(new T.ShaderMaterial({ vertexShader: VERTEX, fragmentShader, uniforms, depthTest: false, depthWrite: false }));
const target = (size, o) => new T.WebGLRenderTarget(size, size, { type: T.HalfFloatType, depthBuffer: false, ...o });

const TAPS = 9, LEVELS = 6, MOVERS = 12, SHUTTER = 1 / 55, _v = new T.Vector3();

export class Post {
  constructor(renderer) {
    this.renderer = renderer; renderer.toneMapping = T.AgXToneMapping; renderer.toneMappingExposure = 1;
    this.meter = target(64, { generateMipmaps: true, minFilter: T.LinearMipmapLinearFilter }); this.eyes = [0, 1].map(() => target(1, { type: T.FloatType, minFilter: T.NearestFilter, magFilter: T.NearestFilter }));
    this.measure = quad(`varying vec2 vUv; uniform sampler2D map; uniform float cabin, lid; void main() { vec3 c = texture2D(map, vUv).rgb; uvec3 b = floatBitsToUint(c) & uvec3(0x7f800000u); if (b.x == 0x7f800000u || b.y == 0x7f800000u || b.z == 0x7f800000u) c = vec3(0.); c = clamp(c, 0., 4.); /* a broken pixel would read as blinding light */ float l = log2(max(dot(c, vec3(.2126, .7152, .0722)), .002)), w = 1.; if (cabin > .5 && lid > 0. && vUv.y < .5) l = min(l, mix(l, log2(.012), lid)); /* a lamp that is on in the cabin at night must not darken the road */ w = cabin > .5 ? mix(.5, 1., smoothstep(.42, .52, vUv.y)) : mix(1., .3, smoothstep(.42, .7, vUv.y)); // from the driver's seat, eyes are on what is outside
      gl_FragColor = vec4(l * w, w, 0., 1.); /* the road counts for more than the sky */ }`, { map: { value: null }, cabin: { value: 0 }, lid: { value: 0 } });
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
    this.develop = quad(`varying vec2 vUv; uniform sampler2D map, eye, ao, spill; uniform float bright, shade, grow; uniform vec2 dot_;
      // Where a video shows: on its place on the glass of the car's screen, and only if nothing stands before it. a, b: turn a point into a place on the video; n: its plane.
      uniform sampler2D deep; uniform vec4 n_, a_, b_; uniform vec2 lens, ends; uniform float open;
      float hole(vec2 uv) { vec3 way = vec3((uv * 2. - 1.) * lens, -1.); float t = n_.w / dot(n_.xyz, way); if (!(t > 0.)) return 0.; vec3 p = way * t; vec2 q = abs(vec2(dot(a_.xyz, p) + a_.w, dot(b_.xyz, p) + b_.w) - .5) * vec2(16., 9.) - vec2(7.78, 4.28); if (length(max(q, 0.)) > .2) return 0.;
        float z = ends.x * ends.y / (ends.y - texture2D(deep, uv).x * (ends.y - ends.x)); return step(t - .008, z); }
      float grain(vec2 p) { return fract(52.9829189 * fract(dot(p, vec2(.06711056, .00583715)))); }
      // A picture drawn smaller than the screen is enlarged along a smooth curve through its points instead of in straight lines between them.
      vec3 fine(vec2 uv) { vec2 p = uv / dot_, m = floor(p - .5) + .5, f = p - m, a = f * (-.5 + f * (1. - .5 * f)), b = 1. + f * f * (-2.5 + 1.5 * f), c = f * (.5 + f * (2. - 1.5 * f)), d = f * f * (-.5 + .5 * f), n = b + c; vec2 lo = (m - 1.) * dot_, hi = (m + 2.) * dot_, mid = (m + c / n) * dot_;
        vec3 s = texture2D(map, vec2(mid.x, lo.y)).rgb * n.x * a.y + texture2D(map, vec2(lo.x, mid.y)).rgb * a.x * n.y + texture2D(map, mid).rgb * n.x * n.y + texture2D(map, vec2(hi.x, mid.y)).rgb * d.x * n.y + texture2D(map, vec2(mid.x, hi.y)).rgb * n.x * d.y; return max(s / (n.x * a.y + a.x * n.y + n.x * n.y + d.x * n.y + n.x * d.y), 0.); }
      void main() {
        float seen = texture2D(eye, vec2(.5)).r, e = clamp(exp2(-2.45 - (seen + 2.45) * .72) / .183 * .5, .12, 5.5) * bright;
        vec3 c = grow > .5 ? fine(vUv) : texture2D(map, vUv).rgb;
        if (shade > 0.) { // crisper edges, never brighter or darker than what is next to them; then the corners
          vec3 a = texture2D(map, vUv + vec2(dot_.x, 0.)).rgb, b = texture2D(map, vUv - vec2(dot_.x, 0.)).rgb, d = texture2D(map, vUv + vec2(0., dot_.y)).rgb, f = texture2D(map, vUv - vec2(0., dot_.y)).rgb; c = clamp(c + (c - (a + b + d + f) * .25) * .55, min(c, min(min(a, b), min(d, f))), max(c, max(max(a, b), max(d, f))));
          c *= mix(1., texture2D(ao, vUv).r, shade * smoothstep(1.6, .5, dot(c, vec3(.2126, .7152, .0722)) * e)); c = mix(c, texture2D(spill, vUv).rgb, .035); }
        c *= e * vec3(1., 1., .985); vec2 v = vUv - .5; c *= 1. - .32 * smoothstep(.25, .95, dot(v, v) * 1.9);
        c = toneMapping(c); c = pow(max(c, 0.), vec3(1.36)) * 1.04; float l = dot(c, vec3(.2126, .7152, .0722)); c = clamp(mix(vec3(l), c, 1.16), 0., 1.);
        gl_FragColor = vec4(c, 1.);
        #include <colorspace_fragment>
        gl_FragColor.rgb += (grain(gl_FragCoord.xy) - .5) / 255.; // breaks up bands in smooth skies
        if (open > 0.) { vec2 h = dot_ * .4; gl_FragColor *= 1. - open * .25 * (hole(vUv + h) + hole(vUv - h) + hole(vUv + vec2(h.x, -h.y)) + hole(vUv + vec2(-h.x, h.y))); }
      }`, { map: { value: null }, eye: { value: null }, bright: { value: 1 }, ao: { value: null }, shade: { value: 0 }, spill: { value: null }, grow: { value: 0 }, dot_: { value: new T.Vector2() }, deep: { value: null }, open: { value: 0 }, lens: { value: new T.Vector2() }, ends: { value: new T.Vector2() }, n_: { value: new T.Vector4() }, a_: { value: new T.Vector4() }, b_: { value: new T.Vector4() } }); this.half = [0, 1].map(() => target(4, { type: T.UnsignedByteType, format: T.RedFormat }));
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
    // What moved while the shutter was open is smeared along its way. Everything stands still in the world except the cars, which come as boxes with their own speed;
    // so the road streams past while your own car, and those keeping up with you, stay sharp.
    // Motion blur. First how far each point of the picture moved, and which points are cars. Cars stay sharp, and nothing around them may borrow
    // their colours: otherwise a pale copy of the car hangs beside it at speed.
    this.flow = quad(`varying vec2 vUv; ${see} uniform vec4 box[CARS], ahead[CARS], rise[CARS]; uniform mat4 before; uniform float open; uniform int cars;
      bool car(vec2 p, float z) { if (z > 160.) return false; vec3 v = vec3((p * 2. - 1.) * lens * z, -z); for (int i = 0; i < cars; i++) { vec3 o = v - box[i].xyz, f = ahead[i].xyz, r = rise[i].xyz; if (abs(dot(o, f)) < box[i].w && abs(dot(o, cross(f, r))) < ahead[i].w && abs(dot(o, r)) < rise[i].w) return true; } return false; }
      void main() {
        // The edge of a car is mixed with what is behind it, so the points right next to a car count as car too.
        float z = away(vUv); vec4 far_ = vec4(away(vUv + vec2(px.x, 0.)), away(vUv - vec2(px.x, 0.)), away(vUv + vec2(0., px.y)), away(vUv - vec2(0., px.y))); vec2 d = z < far_.x && z < far_.y ? vec2(0.) : far_.x < far_.y ? vec2(px.x, 0.) : vec2(-px.x, 0.), e = z < far_.z && z < far_.w ? vec2(0.) : far_.z < far_.w ? vec2(0., px.y) : vec2(0., -px.y);
        if (car(vUv, z) || d.x != 0. && car(vUv + d, min(far_.x, far_.y)) || e.y != 0. && car(vUv + e, min(far_.z, far_.w))) { gl_FragColor = vec4(0., 0., 1., z); return; }
        vec4 q = before * vec4((vUv * 2. - 1.) * lens * z, -z, 1.); vec2 go = q.w > .05 ? (vUv - (q.xy / q.w * .5 + .5)) * open : vec2(0.); go *= min(1., .12 / max(length(go), 1e-6)); gl_FragColor = vec4(go, 0., z);
      }`.replaceAll('CARS', MOVERS), { depth: { value: null }, px: { value: new T.Vector2() }, lens: { value: new T.Vector2() }, near: { value: 1 }, far: { value: 2 }, open: { value: 0 }, cars: { value: 0 }, before: { value: new T.Matrix4() }, ...Object.fromEntries(['box', 'ahead', 'rise'].map(k => [k, { value: Array.from({ length: MOVERS }, () => new T.Vector4()) }])) });
    // The strongest movement in each small square of the picture and in the squares around it, so that a post rushing past can streak over the calm hills behind it.
    this.crowd = quad(`varying vec2 vUv; uniform sampler2D flow; uniform vec2 cell; void main() { vec2 best = vec2(0.); float most = 0.; for (float y = -1.5; y < 2.; y++) for (float x = -1.5; x < 2.; x++) { vec2 v = textureLod(flow, vUv + vec2(x, y) * cell * .25, 0.).xy; float m = dot(v, v); if (m > most) { most = m; best = v; } } gl_FragColor = vec4(best, 0., 1.); }`, { flow: { value: null }, cell: { value: new T.Vector2() } });
    this.spread = quad(`varying vec2 vUv; uniform sampler2D flow; uniform vec2 cell; void main() { vec2 best = vec2(0.); float most = 0.; for (float y = -1.; y < 2.; y++) for (float x = -1.; x < 2.; x++) { vec2 v = textureLod(flow, vUv + vec2(x, y) * cell, 0.).xy; float m = dot(v, v) * (x == 0. && y == 0. ? 1.02 : 1.); if (m > most) { most = m; best = v; } } gl_FragColor = vec4(best, 0., 1.); }`, { flow: { value: null }, cell: { value: new T.Vector2() } });
    // Run twice: first in nine wide steps, then in nine small ones that fill the gaps between them. Together that is as smooth as 81 steps, with no grain to hide any gaps.
    // A sample counts if it moved far enough to pass over this point, or if this point moved far enough to have looked past it.
    this.smear = quad(`varying vec2 vUv; uniform sampler2D map, rays, flow, crowd; uniform vec3 sunlight; uniform vec2 px; uniform float open, wide;
      void main() {
        vec3 c = textureLod(map, vUv, 0.).rgb;
        if (open > 0.) { vec4 f = textureLod(flow, vUv, 0.); vec2 way = textureLod(crowd, vUv, 0.).xy;
          if (f.z < .5 && dot(way / px, way / px) > .7) { float mine = length(f.xy), all = 1., z = f.w; if (mine > length(way) * .6) way = f.xy; float long_ = length(way);
            for (float i = 0.; i < TAPS.; i++) { float at = ((i + .5) / TAPS. - .5) * wide; vec2 p = vUv + way * at; if (p.x < 0. || p.y < 0. || p.x > 1. || p.y > 1.) continue; vec4 g = textureLod(flow, p, 0.); if (g.z > 0.) continue;
              float off = abs(at) * long_ * 2., near = clamp((z - g.w) / (z * .12 + .1), 0., 1.), over = smoothstep(1.05, .8, off / max(length(g.xy), 1e-6)), past = smoothstep(1.05, .8, off / max(mine, 1e-6)), w = mix(past, over, near); c += min(textureLod(map, p, 0.).rgb, vec3(60.)) * w; all += w; }
            c /= all; }
        }
        gl_FragColor = vec4(c + sunlight * textureLod(rays, vUv, 0.).r, 1.);
      }`.replaceAll('TAPS', TAPS), { map: { value: null }, rays: { value: null }, flow: { value: null }, crowd: { value: null }, px: { value: new T.Vector2() }, sunlight: { value: new T.Color() }, open: { value: 0 }, wide: { value: 1 } });
    this.copy = quad('varying vec2 vUv; uniform sampler2D map; void main() { gl_FragColor = texture2D(map, vUv); }', { map: { value: null } }); this.copy.material.blending = T.NoBlending; this.lastView = new T.Matrix4(); this.seen = false;
    this.blur = quad(`varying vec2 vUv; uniform sampler2D map; uniform vec2 px; void main() { vec4 c = vec4(0.); float all = 0.; for (float y = -3.; y < 4.; y++) for (float x = -1.; x < 2.; x++) { float w = exp(-x * x * .6 - y * y * .16); c += textureLod(map, vUv + vec2(x, y) * px, 0.) * w; all += w; } c /= all; vec3 b = c.rgb; if (!(b.x + b.y + b.z < 1000.)) b = vec3(0.); gl_FragColor = vec4(b, 0.); }`, { map: { value: null }, px: { value: new T.Vector2() } });
    this.lay = quad('varying vec2 vUv; uniform sampler2D map; void main() { gl_FragColor = vec4(texture2D(map, vUv).rgb, 0.); }', { map: { value: null } }); Object.assign(this.lay.material, { transparent: true, blending: T.CustomBlending, blendEquation: T.AddEquation, blendSrc: T.OneFactor, blendDst: T.OneFactor });
    // Light spills a little inside every lens and eye. The picture is halved again and again, then put back together, so that the glow is wide and soft. Single blinding dots are held back, or they would flicker.
    this.halve = quad(`varying vec2 vUv; uniform sampler2D map; uniform vec2 px; uniform float first; vec3 at(float x, float y) { vec3 c = textureLod(map, vUv + vec2(x, y) * px, 0.).rgb; if (!(c.x + c.y + c.z < 1e5)) c = vec3(0.); return min(c, vec3(80.)); } float calm(vec3 c) { return mix(1., 1. / (1. + max(c.r, max(c.g, c.b))), first); }
      void main() { vec3 a = at(-2., 2.), b = at(0., 2.), c = at(2., 2.), d = at(-2., 0.), e = at(0., 0.), f = at(2., 0.), g = at(-2., -2.), h = at(0., -2.), i = at(2., -2.), j = at(-1., 1.), k = at(1., 1.), l = at(-1., -1.), m = at(1., -1.);
        vec3 s0 = (j + k + l + m) * .25, s1 = (a + b + d + e) * .25, s2 = (b + c + e + f) * .25, s3 = (d + e + g + h) * .25, s4 = (e + f + h + i) * .25; float w0 = .5 * calm(s0), w1 = .125 * calm(s1), w2 = .125 * calm(s2), w3 = .125 * calm(s3), w4 = .125 * calm(s4); gl_FragColor = vec4((s0 * w0 + s1 * w1 + s2 * w2 + s3 * w3 + s4 * w4) / (w0 + w1 + w2 + w3 + w4), 1.); }`, { map: { value: null }, px: { value: new T.Vector2() }, first: { value: 0 } });
    this.double = quad(`varying vec2 vUv; uniform sampler2D map; uniform vec2 px; uniform float much; void main() { vec3 c = vec3(0.); for (float y = -1.; y < 2.; y++) for (float x = -1.; x < 2.; x++) c += textureLod(map, vUv + vec2(x, y) * px, 0.).rgb * (2. - abs(x)) * (2. - abs(y)); gl_FragColor = vec4(c / 16., much); }`, { map: { value: null }, px: { value: new T.Vector2() }, much: { value: .6 } });
    Object.assign(this.double.material, { transparent: true, blending: T.CustomBlending, blendEquation: T.AddEquation, blendSrc: T.SrcAlphaFactor, blendDst: T.OneMinusSrcAlphaFactor }); this.glows = Array.from({ length: LEVELS }, () => target(4)); this.fresh = true; this.samples = 4;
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
  air(camera, dt, sun, light, amount, movers) {
    if (!this.glow) return; const r = this.renderer, auto = r.autoClear, t = Math.tan(camera.fov * Math.PI / 360), u = this.smear.material.uniforms, w = this.scene.width, h = this.scene.height; camera.updateMatrixWorld(); _v.copy(sun).transformDirection(camera.matrixWorldInverse);
    const ahead = -_v.z, lit = ahead > .12 && Math.max(light.r, light.g, light.b) > .01, on = amount > 0 && dt > 0 && this.seen && !this.fresh; if (!lit && !on) { this.lastView.multiplyMatrices(camera.projectionMatrix, camera.matrixWorldInverse); this.seen = true; return; } r.autoClear = false;
    u.rays.value = this.wet[1].texture; u.sunlight.value.setRGB(0, 0, 0); if (lit) { const s = this.shafts.material.uniforms; s.depth.value = this.scene.depthTexture; s.sun.value.set(_v.x / ahead / t / camera.aspect * .5 + .5, _v.y / ahead / t * .5 + .5); s.wide.value = camera.aspect; r.setRenderTarget(this.wet[0]); this.shafts.render(r); const b = this.blur.material.uniforms; b.map.value = this.wet[0].texture; b.px.value.set(1 / this.wet[0].width, 1 / this.wet[0].height); r.setRenderTarget(this.wet[1]); this.blur.render(r); u.sunlight.value.copy(light).multiplyScalar(Math.min(1, (ahead - .12) * 3)); }
    u.map.value = this.scene.texture; u.px.value.set(1 / w, 1 / h); u.wide.value = 1; _v.setFromMatrixPosition(camera.matrixWorld); const pace = this.seenFrom && dt > 0 ? Math.min(120, _v.distanceTo(this.seenFrom) / dt) : 0; this.pace = (this.pace ?? 0) + (pace - (this.pace ?? 0)) * Math.min(1, dt * 6); (this.seenFrom ??= new T.Vector3()).copy(_v);
    const fast = Math.min(1, Math.max(0, (this.pace - 18) / 55)); u.open.value = on ? amount * SHUTTER * (.8 + 3.2 * fast * fast * (3 - 2 * fast)) / dt : 0; // the faster the world goes by, the longer it streaks
    if (on) { const f = this.flow.material.uniforms, m4 = camera.matrixWorldInverse, n = f.cars.value = Math.min(MOVERS, movers.length); f.depth.value = this.scene.depthTexture; f.px.value.set(1 / w, 1 / h); f.lens.value.set(t * camera.aspect, t); f.near.value = camera.near; f.far.value = camera.far; f.open.value = u.open.value; f.before.value.multiplyMatrices(this.lastView, camera.matrixWorld);
      for (let i = 0; i < n; i++) { const m = movers[i], half = m.height / 2, up = m.up; _v.set(m.x + up.x * half, m.y + half * up.y + .012, m.z + up.z * half).applyMatrix4(m4); f.box.value[i].set(_v.x, _v.y, _v.z, m.length / 2 + .3); if (m.fwd) _v.copy(m.fwd); else _v.set(-Math.sin(m.yaw), 0, -Math.cos(m.yaw)).addScaledVector(up, -(-Math.sin(m.yaw) * up.x - Math.cos(m.yaw) * up.z)).normalize(); _v.transformDirection(m4); f.ahead.value[i].set(_v.x, _v.y, _v.z, m.width / 2 + .3); _v.copy(up).transformDirection(m4); f.rise.value[i].set(_v.x, _v.y, _v.z, half); }
      const plain = { magFilter: T.NearestFilter, minFilter: T.NearestFilter }, cw = Math.ceil(w / 24), ch = Math.ceil(h / 24); this.flowing ??= target(4, plain); this.flowing.setSize(w, h); r.setRenderTarget(this.flowing); this.flow.render(r); u.flow.value = this.flowing.texture;
      this.rush ??= [0, 1].map(() => target(4)); for (const x of this.rush) x.setSize(cw, ch); for (const [q, from, k] of [[this.crowd, this.flowing, 0], [this.spread, this.rush[0], 1]]) { const v = q.material.uniforms; v.flow.value = from.texture; v.cell.value.set(1 / cw, 1 / ch); r.setRenderTarget(this.rush[k]); q.render(r); } u.crowd.value = this.rush[1].texture; }
    this.lastView.multiplyMatrices(camera.projectionMatrix, camera.matrixWorldInverse); this.seen = true;
    this.spare ??= [0, 1].map(() => target(4)); const pass = k => { this.spare[k].setSize(w, h); r.setRenderTarget(this.spare[k]); this.smear.render(r); this.shot = this.spare[k]; }; pass(0);
    if (on) { u.map.value = this.spare[0].texture; u.wide.value = 1 / TAPS; u.sunlight.value.setRGB(0, 0, 0); pass(1); } r.autoClear = auto;
  }

  // Puts the picture back where more can be drawn into it.
  resume() {
    if (this.shot === this.scene) return; const r = this.renderer, auto = r.autoClear; r.autoClear = false; this.copy.material.uniforms.map.value = this.shot.texture; r.setRenderTarget(this.scene); this.copy.render(r); r.autoClear = auto; this.shot = this.scene;
  }

  // Everything the lens spreads, from the finished picture.
  spill(map, w, h) {
    const r = this.renderer, u = this.halve.material.uniforms, v = this.double.material.uniforms; let from = map; for (const [k, g] of this.glows.entries()) { const a = Math.max(2, w >> k + 1), b = Math.max(2, h >> k + 1); g.setSize(a, b); u.map.value = from; u.px.value.set(.5 / a, .5 / b); u.first.value = k ? 0 : 1; r.setRenderTarget(g); this.halve.render(r); from = g.texture; }
    for (let k = LEVELS - 1; k > 0; k--) { const g = this.glows[k]; v.map.value = g.texture; v.px.value.set(1 / g.width, 1 / g.height); r.setRenderTarget(this.glows[k - 1]); this.double.render(r); } return this.glows[0].texture;
  }

  setSize(w, h, samples) {
    if (this.scene) { if (this.scene.width === w && this.scene.height === h && this.scene.samples === samples) return; this.scene.depthTexture?.dispose(); this.scene.dispose(); }
    this.scene = new T.WebGLRenderTarget(w, h, { type: T.HalfFloatType, samples, depthTexture: new T.DepthTexture(w, h, T.UnsignedIntType) }); for (const t of this.half) t.setSize(w >> 1, h >> 1); for (const t of this.wet) t.setSize(w >> 1, h >> 1); this.shot = this.scene; this.glow = samples > 0;
  }

  // What is not used in every picture: reflections in the wet, light in the air and motion blur.
  get later() { return this.glow ? ['trace', 'blur', 'lay', 'shafts', 'flow', 'crowd', 'spread', 'smear', 'copy'].map(k => this[k].material) : []; }

  // Opens the picture where a video lies behind it. `v`: its corner and two edges in the world, and how far it has faded in. Call before finish, with the camera the cabin was drawn with.
  hole(v, camera) {
    const u = this.develop.material.uniforms; u.open.value = v?.open ?? 0; if (!u.open.value) return; const m = camera.matrixWorldInverse, o = v.at.clone().applyMatrix4(m), x = v.across.clone().transformDirection(m).multiplyScalar(v.across.length()), y = v.down.clone().transformDirection(m).multiplyScalar(v.down.length()), n = new T.Vector3().crossVectors(x, y), t = Math.tan(camera.fov * Math.PI / 360);
    const a = new T.Vector3().crossVectors(y, n), b = new T.Vector3().crossVectors(n, x), put = (to, q, by) => { q.divideScalar(by); to.set(q.x, q.y, q.z, -q.dot(o)); }; put(u.a_.value, a, a.dot(x)); put(u.b_.value, b, b.dot(y)); n.normalize(); u.n_.value.set(n.x, n.y, n.z, n.dot(o)); u.lens.value.set(t * camera.aspect, t); u.ends.value.set(camera.near, camera.far); u.deep.value = this.scene.depthTexture;
  }

  begin() { this.shot = this.scene; this.renderer.setRenderTarget(this.scene); }

  finish(dt, bright, camera, inside = false) { this.measure.material.uniforms.cabin.value = inside ? 1 : 0; this.measure.material.uniforms.lid.value = this.lid ?? 0;
    const r = this.renderer, map = this.shot.texture, auto = r.autoClear; r.setRenderTarget(null); r.autoClear = false;
    this.measure.material.uniforms.map.value = map; r.setRenderTarget(this.meter); this.measure.render(r);
    this.adapt.material.uniforms.last.value = this.eyes[0].texture; this.adapt.material.uniforms.dt.value = this.fresh ? -1 : dt; r.setRenderTarget(this.eyes[1]); this.adapt.render(r); this.eyes.reverse(); this.fresh = false;
    const u = this.develop.material.uniforms; u.spill.value = this.glow ? this.spill(map, this.scene.width, this.scene.height) : null; u.shade.value = this.glow ? .85 : 0; u.dot_.value.set(1 / this.scene.width, 1 / this.scene.height); u.grow.value = r.domElement.width > this.scene.width ? 1 : 0;
    if (this.glow) { const v = this.corners.material.uniforms, t = Math.tan(camera.fov * Math.PI / 360); v.depth.value = this.scene.depthTexture; v.px.value.set(2 / this.scene.width, 2 / this.scene.height); v.lens.value.set(t * camera.aspect, t); v.near.value = camera.near; v.far.value = camera.far;
      r.setRenderTarget(this.half[0]); this.corners.render(r); this.soften.material.uniforms.ao.value = this.half[0].texture; r.setRenderTarget(this.half[1]); this.soften.render(r); u.ao.value = this.half[1].texture; }
    u.map.value = map; u.eye.value = this.eyes[0].texture; u.bright.value = bright; r.setRenderTarget(null); this.develop.render(r); r.autoClear = auto;
  }
}
