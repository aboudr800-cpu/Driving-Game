// Stars in the ceiling and LED strips along the doors, the dash and the middle console, and under the dash for the feet, for the cars that have them. The strips light the cabin round them.
import * as T from 'three';
import PLACES from './cabinLights.json' with { type: 'json' };

export const hasLights = id => id in PLACES;
const LAMPS = 7;
// What the cabin's materials need to be lit by the strips. Each lamp is a straight line of light from A to B, in the car's own coordinates; A.w is how strong it is.
export const LED_HEAD = `\n#define LEDS ${LAMPS}\nuniform vec4 ledA[LEDS]; uniform vec3 ledB[LEDS], ledC;
vec3 ledLight(vec3 p, vec3 n) { float sum = .3; for (int i = 0; i < LEDS; i++) { vec3 A = ledA[i].xyz, E = ledB[i] - A, d = A + E * clamp(dot(E, p - A) / dot(E, E), 0., 1.) - p; float r2 = dot(d, d); sum += ledA[i].w * clamp(dot(n, d) / sqrt(r2 + 1e-6) * .8 + .22, 0., 1.) / (.014 + r2 * (1. + .8 * r2)); } return ledC * sum; }\n`;
export const LED_ADD = '\nif (ledC.r + ledC.g + ledC.b > 0.) reflectedLight.directDiffuse += BRDF_Lambert(material.diffuseContribution + .03) * ledLight(vAt, normalize(vFace));';

export class CabinLights {
  constructor(id) {
    const { stars, strips } = PLACES[id], own = this.owned = [], g = this.group = new T.Group(), keep = o => { own.push(o); return o; };
    const end = k => [strips[k][0], strips[k].at(-1)], lines = [['doorL', .055], ['doorR', .055], ['dashR', .05], ['consoleL', .03], ['consoleR', .03], ['feetL', .36], ['feetR', .6]].map(([k, w]) => [...end(k), w]);
    this.uniforms = { ledA: { value: lines.map(([a, , w]) => new T.Vector4(...a, w)) }, ledB: { value: lines.map(([, b]) => new T.Vector3(...b)) }, ledC: { value: new T.Color(0, 0, 0) } };

    // The strips: thin tubes, one even colour from end to end.
    const mat = this.tube = keep(new T.MeshBasicMaterial({ toneMapped: false }));
    this.strips = new T.Group(); g.add(this.strips);
    for (const line of Object.values(strips)) { const pts = line.map(p => new T.Vector3(...p)), curve = new T.CatmullRomCurve3(pts), long = curve.getLength(), n = Math.round(long / .012), geo = keep(new T.TubeGeometry(curve, n, .0028, 6)); this.strips.add(new T.Mesh(geo, mat)); }

    // The stars: ends of glass fibre in the cloth, white, a few of them larger. They never shrink below a pixel or so, and dim instead.
    const at = [], size = []; for (let i = 0; i < stars.length; i += 4) { at.push(stars[i], stars[i + 1], stars[i + 2]); size.push(stars[i + 3]); }
    const geo = keep(new T.BufferGeometry()); geo.setAttribute('position', new T.Float32BufferAttribute(at, 3)); geo.setAttribute('size', new T.Float32BufferAttribute(size, 1));
    this.sky = keep(new T.ShaderMaterial({ transparent: true, depthWrite: false, blending: T.AdditiveBlending, uniforms: { bright: { value: 0 }, tall: { value: 1000 } },
      vertexShader: `attribute float size; uniform float tall, bright; varying float b; void main() { vec4 p = modelViewMatrix * vec4(position, 1.); float px = .0085 * size * tall * projectionMatrix[1][1] * .5 / max(.05, -p.z), big = clamp(px, 2.6, 40.); b = bright * min(1., px * px / (big * big)) * (.6 + .4 * size); gl_PointSize = big;
        // A star is drawn facing the eye, and the ceiling it sits on slants away behind it: lift it towards the eye by as much as the cloth would cut into it.
        float d = length(p.xyz), wide = big / (tall * projectionMatrix[1][1] * .5) * -p.z * .5, flat_ = abs(dot(normalize(p.xyz), normalMatrix * vec3(0., 1., 0.))); p.xyz *= 1. - min(.06, .003 + wide / max(flat_, .03)) / d; gl_Position = projectionMatrix * p; }`,
      fragmentShader: 'varying float b; void main() { float r = length(gl_PointCoord - .5) * 2.; gl_FragColor = vec4(vec3(.94, .97, 1.) * b * (exp(-r * r * 22.) * 1.6 + .16 * exp(-r * r * 4.) * smoothstep(1., .6, r)), 1.); }' }));
    this.stars = new T.Points(geo, this.sky); this.stars.renderOrder = 3; this.stars.onBeforeRender = r => { const t = r.getRenderTarget(); this.sky.uniforms.tall.value = t ? t.height : r.domElement.height; }; g.add(this.stars);
  }
  // `dim` is 1 by day and near 0 at night, when the eye opens up and the same light looks many times brighter.
  set(look, dim) {
    const eye = .22 + .78 * dim, c = this.uniforms.ledC.value.set(look.led), top = Math.max(c.r, c.g, c.b, .001), on = look.leds && look.ledBright > 0, k = on ? 2 * look.ledBright * eye / top ** .5 : 0;
    this.tube.color.copy(c).multiplyScalar(on ? (.16 + .5 * look.ledBright) * eye : 0); c.multiplyScalar(k * 1.2); this.strips.visible = on;
    this.stars.visible = look.stars && look.starBright > 0; this.sky.uniforms.bright.value = 5 * look.starBright ** 1.6 * eye;
  }
  dispose() { for (const o of this.owned) o.dispose(); }
}
