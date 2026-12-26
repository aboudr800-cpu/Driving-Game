// The camera: keeps full-range light, adapts to brightness like an eye, adds a soft glow and develops the picture like film.
import * as T from 'three';
import { FullScreenQuad } from 'three/addons/postprocessing/Pass.js';
import { UnrealBloomPass } from 'three/addons/postprocessing/UnrealBloomPass.js';

const VERTEX = 'varying vec2 vUv; void main() { vUv = uv; gl_Position = vec4(position.xy, 0., 1.); }';
const quad = (fragmentShader, uniforms) => new FullScreenQuad(new T.ShaderMaterial({ vertexShader: VERTEX, fragmentShader, uniforms, depthTest: false, depthWrite: false }));
const target = (size, o) => new T.WebGLRenderTarget(size, size, { type: T.HalfFloatType, depthBuffer: false, ...o });

export class Post {
  constructor(renderer) {
    this.renderer = renderer; renderer.toneMapping = T.AgXToneMapping; renderer.toneMappingExposure = 1;
    this.meter = target(64, { generateMipmaps: true, minFilter: T.LinearMipmapLinearFilter }); this.eyes = [0, 1].map(() => target(1, { type: T.FloatType, minFilter: T.NearestFilter, magFilter: T.NearestFilter }));
    this.measure = quad(`varying vec2 vUv; uniform sampler2D map; void main() { vec3 c = texture2D(map, vUv).rgb; uvec3 b = floatBitsToUint(c) & uvec3(0x7f800000u); if (b.x == 0x7f800000u || b.y == 0x7f800000u || b.z == 0x7f800000u) c = vec3(0.); c = clamp(c, 0., 4.); /* a broken pixel would read as blinding light */ float l = log2(max(dot(c, vec3(.2126, .7152, .0722)), .002)); gl_FragColor = vec4(l, 0., 0., 1.); }`, { map: { value: null } });
    // The meter reads the average of the scene. Eyes get used to light faster than to the dark, and never fully even it out.
    this.adapt = quad(`uniform sampler2D meter, last; uniform float dt; void main() { float seen = textureLod(meter, vec2(.5), 6.).r, was = texture2D(last, vec2(.5)).r, now = dt < 0. ? seen : was + (seen - was) * (1. - exp(-dt * (seen > was ? 2.6 : 1.3))); gl_FragColor = vec4(now, 0., 0., 1.); }`, { meter: { value: this.meter.texture }, last: { value: null }, dt: { value: -1 } });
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
    this.bloom = new UnrealBloomPass(new T.Vector2(256, 256), .035, .6, 1.4); this.fresh = true; this.samples = 4;
  }

  setSize(w, h, samples) {
    if (this.scene) { if (this.scene.width === w && this.scene.height === h && this.scene.samples === samples) return; this.scene.depthTexture?.dispose(); this.scene.dispose(); }
    this.scene = new T.WebGLRenderTarget(w, h, { type: T.HalfFloatType, samples, depthTexture: samples ? new T.DepthTexture(w, h, T.UnsignedIntType) : null }); for (const t of this.half) t.setSize(w >> 1, h >> 1); this.bloom.setSize(w, h); this.glow = samples > 0;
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
