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
    this.measure = quad(`varying vec2 vUv; uniform sampler2D map; void main() { vec3 c = min(texture2D(map, vUv).rgb, vec3(4.)); float l = log2(max(dot(c, vec3(.2126, .7152, .0722)), .002)); gl_FragColor = vec4(l, 0., 0., 1.); }`, { map: { value: null } });
    // The meter reads the average of the scene. Eyes get used to light faster than to the dark, and never fully even it out.
    this.adapt = quad(`uniform sampler2D meter, last; uniform float dt; void main() { float seen = textureLod(meter, vec2(.5), 6.).r, was = texture2D(last, vec2(.5)).r, now = dt < 0. ? seen : was + (seen - was) * (1. - exp(-dt * (seen > was ? 2.6 : 1.3))); gl_FragColor = vec4(now, 0., 0., 1.); }`, { meter: { value: this.meter.texture }, last: { value: null }, dt: { value: -1 } });
    this.develop = quad(`varying vec2 vUv; uniform sampler2D map, eye; uniform float bright;
      float grain(vec2 p) { return fract(52.9829189 * fract(dot(p, vec2(.06711056, .00583715)))); }
      void main() {
        float seen = texture2D(eye, vec2(.5)).r, e = clamp(exp2(-2.45 - (seen + 2.45) * .72) / .183 * .47, .3, 5.5) * bright;
        vec3 c = texture2D(map, vUv).rgb * e * vec3(1.03, 1., .94); vec2 v = vUv - .5; c *= 1. - .32 * smoothstep(.25, .95, dot(v, v) * 1.9);
        c = toneMapping(c); c = pow(max(c, 0.), vec3(1.34)); float l = dot(c, vec3(.2126, .7152, .0722)); c = clamp(mix(vec3(l), c, 1.2), 0., 1.);
        gl_FragColor = vec4(c, 1.);
        #include <colorspace_fragment>
        gl_FragColor.rgb += (grain(gl_FragCoord.xy) - .5) / 255.; // breaks up bands in smooth skies
      }`, { map: { value: null }, eye: { value: null }, bright: { value: 1 } });
    this.bloom = new UnrealBloomPass(new T.Vector2(256, 256), .035, .6, 1.4); this.fresh = true; this.samples = 4;
  }

  setSize(w, h, samples) {
    if (this.scene) { if (this.scene.width === w && this.scene.height === h && this.scene.samples === samples) return; this.scene.dispose(); }
    this.scene = new T.WebGLRenderTarget(w, h, { type: T.HalfFloatType, samples }); this.bloom.setSize(w, h); this.glow = samples > 0;
  }

  begin() { this.renderer.setRenderTarget(this.scene); }

  finish(dt, bright) {
    const r = this.renderer, map = this.scene.texture, auto = r.autoClear; r.setRenderTarget(null);
    this.measure.material.uniforms.map.value = map; r.setRenderTarget(this.meter); this.measure.render(r);
    this.adapt.material.uniforms.last.value = this.eyes[0].texture; this.adapt.material.uniforms.dt.value = this.fresh ? -1 : dt; r.setRenderTarget(this.eyes[1]); this.adapt.render(r); this.eyes.reverse(); this.fresh = false;
    if (this.glow) this.bloom.render(r, null, this.scene, dt, false);
    const u = this.develop.material.uniforms; u.map.value = map; u.eye.value = this.eyes[0].texture; u.bright.value = bright; r.setRenderTarget(null); this.develop.render(r); r.autoClear = auto;
  }
}
