// Draws the canyon map: its land, roads, tunnels, bridges, walls, plants, sea and petrol stations. It takes the place of Highway (highway.js),
// from which it borrows the trees, the tunnel lining and the way things are put together. The land itself is shaped by digger.js.
import * as T from 'three';
import { bytes } from './bytes.js';
import { CANOPY, ISLANDS, PARAPET, SHOP, SHOULDER, STEEL, STONE, TOTEM, unpack, WALL, YARD } from './canyon.js';
import Digger from './digger.js?worker&inline';
import { BLOCKS, canvas, carShade, Highway, LAID, LAMPLIGHT, patch, random, ROAD_END, still, tex, UNDER } from './highway.js';
import { Grass, Litter, PLOT } from './grass.js';
import { G, lit, neon } from './lights.js';
import { read } from './realCar.js';
import LAND from './scenery/canyon.bin?inline';
import CRAGS from './scenery/canyon/crags.bin?inline';
import KIT from './scenery/canyon/kit.bin?inline';
import STATION from './scenery/canyon/station.bin?inline';
const PICS = import.meta.glob('./scenery/canyon/*.webp', { eager: true, import: 'default' });

const RUN = 64, SEEN = 2600, ROOT = 4096, SMALL = 32, BIT = 64, GROVE = 256, WOODS = 2200, FINE = 400, LAMPS = 12, SIZE = 12288; // road points in one piece; metres
const INDOORS = /^gas:(goods|in\w+|tiles|lit|print|pane|glow|letter|redletter)$/; // casts no shadow of its own
const v2 = n => n.toFixed(2);

// Everything the map needs from disk. `size` shrinks the pictures for slower graphics cards.
export async function loadCanyon(size = 4096) {
  const [land, kit, station, crags, ...pics] = await Promise.all([bytes(LAND).then(b => new Response(new Blob([b]).stream().pipeThrough(new DecompressionStream('gzip'))).arrayBuffer()).then(unpack), read(KIT), read(STATION), read(CRAGS), ...Object.entries(PICS).map(async ([k, file]) => {
    const name = k.match(/(\w+)\.webp/)[1], image = await createImageBitmap(new Blob([await bytes(file)], { type: 'image/webp' }), { premultiplyAlpha: 'none', colorSpaceConversion: 'none', ...(size < 4096 ? { resizeWidth: 1024, resizeHeight: 1024, resizeQuality: 'high' } : {}) }), t = new T.Texture(image); t.flipY = false; return [name, tex(t, !name.endsWith('_n'))]; })]);
  return { land, kit, station, crags, pics: Object.fromEntries(pics) };
}

// Mountains keep the sun out of canyons long after it has risen. Every surface asks how high the shadow of the ridges reaches where it stands.
T.ShaderChunk.lights_fragment_begin = T.ShaderChunk.lights_fragment_begin.replace(/(sunLightShadow = sunLightShadows[\s\S]*?;[\s\S]*?: 1\.0;)/, '$1\n#ifdef RIDGE\n\t\tdirectLight.color *= gRidge( cameraPosition - vViewPosition * mat3( viewMatrix ) );\n#endif\n');
const RIDGE = `
uniform sampler2D gRidgeT;
float gRidge(vec3 p) { vec2 at = p.xz / ${SIZE}. + .5; if (at.x < 0. || at.y < 0. || at.x > 1. || at.y > 1.) return 1.; return smoothstep(-6., 5., p.y - texture2D(gRidgeT, at).r); }`;

// Looks up a picture from three sides at once, so that it never stretches over a cliff. Upright pictures stay upright.
const TRI = `
vec3 triW, gx, gy;
vec3 tri(sampler2D t, float s, float o) { vec3 c = vec3(0.); vec3 p = vP / s + o, x = gx / s, y = gy / s;
  if (triW.x > .02) c += textureGrad(t, vec2(p.z, -p.y), vec2(x.z, -x.y), vec2(y.z, -y.y)).rgb * triW.x; if (triW.y > .02) c += textureGrad(t, p.xz, x.xz, y.xz).rgb * triW.y; if (triW.z > .02) c += textureGrad(t, vec2(p.x, -p.y), vec2(x.x, -x.y), vec2(y.x, -y.y)).rgb * triW.z; return c; }
vec4 triN(sampler2D t, float s, float o) { vec4 c = vec4(0.); vec3 p = vP / s + o, x = gx / s, y = gy / s; // which way the picture leans, as an offset in the world; and its height
  if (triW.x > .02) { vec3 n = textureGrad(t, vec2(p.z, -p.y), vec2(x.z, -x.y), vec2(y.z, -y.y)).rgb; n.xy = n.xy * 2. - 1.; c += vec4(0., n.y, n.x, n.z) * triW.x; } if (triW.y > .02) { vec3 n = textureGrad(t, p.xz, x.xz, y.xz).rgb; n.xy = n.xy * 2. - 1.; c += vec4(n.x, 0., -n.y, n.z) * triW.y; } if (triW.z > .02) { vec3 n = textureGrad(t, vec2(p.x, -p.y), vec2(x.x, -x.y), vec2(y.x, -y.y)).rgb; n.xy = n.xy * 2. - 1.; c += vec4(n.xy, 0., n.z) * triW.z; } return c; }`;

const CROWNS = `
vec3 ground_(sampler2D t, float s) { return textureGrad(t, vP.xz / s + s * .13, gx.xz / s, gy.xz / s).rgb; }
// Plants seen from afar: a dome for each. xy is which way it leans, z how high, w a number of its own.
vec4 crowns(vec2 p) { vec2 i = floor(p), f = fract(p), at = vec2(0.); float best = 9., id = 0.; for (int a = -1; a <= 1; a++) for (int b = -1; b <= 1; b++) { vec2 g = vec2(float(a), float(b)), c = i + g; float h = gHash(c), k = gHash(c + 71.3); vec2 o = f - g - .5 - (vec2(h, k) - .5) * .9; float r = .34 + .4 * fract(h * 7.3 + k), d = dot(o, o) / (r * r); if (d < best) { best = d; at = o / r; id = k; } } return vec4(at, max(0., 1. - best), id); }`;

const GROUND = far => `
  float seen = length(vViewPosition); vec3 N = normalize(vN); gx = dFdx(vP); gy = dFdy(vP);
  ${far ? 'vec4 grow = vec4(vMask, 0.); openK = 1.;' : `vec2 map_ = vP.xz / ${SIZE}. + .5; vec4 face = texture2D(faceT, map_), grow = texture2D(growT, map_); openK = face.z;
  { vec3 M = vec3(face.x * 2. - 1.004, 0., face.y * 2. - 1.004); M.y = sqrt(max(.02, 1. - dot(M.xz, M.xz))); N = normalize(mix(N, M, smoothstep(160., 520., seen) * .9)); }`} lookN = N;
  triW = pow(abs(N), vec3(5.)); triW /= triW.x + triW.y + triW.z; float broad = gNoise(vP.xz / 37.) * .6 + gNoise(vP.xz / 9.) * .4, broad2 = gNoise(vP.xz / 210. + 5.), far_ = smoothstep(60., 420., seen);
  // Rock: weathered tan and grey, or red and layered where the old sea bed shows.
  float zoom = max(0., log2(seen / 45.) / 2.), z0 = exp2(2. * floor(zoom)), z1 = z0 * 4., zf = smoothstep(.55, 1., fract(zoom)); // pictures grow with distance, so that they never repeat into a pattern
  float red = grow.z, steep = 1. - N.y; vec4 crag = mix(triN(cragN, 6.3 * z0, z0 * .37), triN(cragN, 6.3 * z1, z1 * .37), zf); vec3 rock = mix(mix(tri(cragT, 6.3 * z0, z0 * .37), tri(cragT, 6.3 * z1, z1 * .37), zf), tri(cragT, 47., .11), .25) * vec3(.93, 1.13, 1.42);
  if (red > .01) { vec4 layer = mix(triN(strataN, 11. * z0, z0 * .2), triN(strataN, 11. * z1, z1 * .2), zf); vec3 r = mix(tri(strataT, 11. * z0, z0 * .2), tri(strataT, 11. * z1, z1 * .2), zf) * vec3(.72, .92, 1.25); rock = mix(rock, r, red); crag = mix(crag, layer, red); }
  { float seam = vP.y + 7. * gNoise(vP.xz / 60.) + vP.x * .1; rock *= .84 + .3 * gNoise(vec2(seam / 3.1, broad2 * 3.)) * (1. - triW.y) + .1 * broad; float streak = gNoise(vec2(dot(vP.xz, vec2(.7, .7)) * .9, vP.y * .035)); rock *= 1. - .3 * smoothstep(.55, .9, streak) * smoothstep(.45, .8, steep); }
  // Soil: stony ground, dry earth and loose gravel under the cliffs.
  float where_ = smoothstep(.35, .65, gNoise(vP.xz * .13 + 20.) * .7 + gNoise(vP.xz * .9) * .3); vec3 sa = mix(ground_(scrubT, 3.1 * z0), ground_(scrubT, 3.1 * z1), zf), sb = mix(ground_(dirtT, 3.7 * z0), ground_(dirtT, 3.7 * z1), zf); vec4 na = vec4(texture2D(scrubN, vP.xz / 3.1).xyz, 1.), nb = vec4(texture2D(gravelN, vP.xz / 2.3).xyz, 1.);
  float talus = smoothstep(.1, .2, steep + (broad - .5) * .12) ; vec3 soil = mix(mix(sa, texture2D(scrubT, vP.zx / 29.).rgb, .25) * vec3(1., 1.04, 1.06), sb * vec3(.82, 1.02, 1.5), where_ * .7), stones = mix(ground_(gravelT, 2.3 * z0), ground_(gravelT, 2.3 * z1), zf) * vec3(.95, .93, .9); soil = mix(soil, stones, talus * .7);
  soil *= .8 + .35 * broad2 + .1 * broad; soil = mix(soil, soil * vec3(1.12, .88, .74), red * .8);
  float green = max(grow.x * .9, grow.y * .62), litter = smoothstep(.2, .75, green + (gNoise(vP.xz * .31) - .5) * .7); soil = mix(soil, soil * vec3(.66, .72, .48) + vec3(.012, .016, .004), litter * .62); { float fallen = smoothstep(.18, .5, grow.x * 1.2 + (gNoise(vP.xz * .8) - .5) * .5) * smoothstep(.3, .15, steep) * .75; soil = mix(soil, dot(soil, vec3(.4, .5, .1)) * vec3(1.25, .82, .5) * (.7 + .5 * gNoise(vP.xz * 3.1)), fallen); } // brown needles under the firs; dry grass and fallen leaves between the plants
  { // grass on all gentle ground, thickest where bushes and trees do well; it thins out on red earth
    float blades = gNoise(vP.xz * 2.3) * .5 + gNoise(vP.xz * 7.) * .5, lush = green * .75 + broad2 * .4 + (broad - .5) * .5 + (blades - .5) * .35 - red * .12, lawn = smoothstep(.2, .52, lush) * smoothstep(.2, .09, steep) * (1. - .55 * smoothstep(.25, .6, grow.x)); vec3 leaf = dot(soil, vec3(.35, .5, .15)) * mix(vec3(1.2, 1.25, .5), vec3(.74, 1.12, .4), smoothstep(.3, .85, lush)) * (.72 + .55 * blades); soil = mix(soil, leaf, lawn * .88); }
  float shore = smoothstep(4.6, 2.6, vP.y + (broad - .5) * 1.6); soil = mix(soil, sb * vec3(1.02, 1.12, 1.25), shore); { float wetSand = smoothstep(1., .2, vP.y); soil *= 1. - .5 * wetSand; }
  float ledge = steep + (crag.w - .5) * .16 + (broad - .5) * .16; rockK = smoothstep(.2, .32, ledge); rockK = mix(rockK, 1., smoothstep(.62, .5, N.y));
  vec3 c = mix(soil, rock, rockK); c *= mix(1., .55 + .75 * crag.w, rockK * (1. - far_ * .5));
  bump = crag.xyz * rockK * 1.15 + (vec3(na.x * 2. - 1., 0., 1. - na.y * 2.) * (1. - talus) + vec3(nb.x * 2. - 1., 0., 1. - nb.y * 2.) * talus) * (1. - rockK) * .85 * smoothstep(120., 30., seen);
  // Bushes and trees too far off to be drawn one by one.
  crown = vec3(0.); float veg = smoothstep(${far ? '0., 1.' : '260., 620.'}, seen); if (veg > .01) {
    vec2 q = vP.xz * mat2(.829, .559, -.559, .829) + 1.6 * vec2(gNoise(vP.xz / 7.), gNoise(vP.xz / 7. + 40.)); float slopeOk = smoothstep(.75, .5, steep);
    { float w = fwidth(q.x / 4.6) + fwidth(q.y / 4.6), fine = smoothstep(1., .3, w), dens = grow.y * .8 * slopeOk; vec4 t = crowns(q / 4.6); float is = step(t.w, dens) * smoothstep(.0, .22, t.z), k = mix(dens * .58, is, fine) * veg; vec3 leaf = mix(vec3(.052, .06, .026), vec3(.094, .09, .042), fract(t.w * 7.7) * fine + .5 * (1. - fine)) * mix(1., .55 + .7 * sqrt(t.z), fine); c = mix(c, leaf, k); crown += vec3(t.x, 0., t.y) * k * fine; rockK *= 1. - k; }
    { float w = fwidth(q.x / 8.) + fwidth(q.y / 8.), fine = smoothstep(1., .3, w), dens = smoothstep(.08, .85, grow.x) * slopeOk * smoothstep(${far ? '0., 1.' : '900., 1500.'}, seen); vec4 t = crowns(q / 8. + 31.); float is = step(t.w, dens * 1.1) * smoothstep(.0, .15, t.z), k = mix(dens * .8, is, fine); vec3 leaf = mix(vec3(.017, .03, .014), vec3(.034, .05, .02), fract(t.w * 5.3)) * mix(1., .45 + .9 * sqrt(t.z), fine); c = mix(c, leaf, k); crown += vec3(t.x, 0., t.y) * k * fine; rockK *= 1. - k; } }
  float snowy = smoothstep(1750., 2150., vP.y + (broad2 - .5) * 420.) * smoothstep(.45, .75, N.y); c = mix(c, vec3(.7, .74, .8), snowy);
  ${far ? '' : `float built = smoothstep(.35, .6, grow.w); if (built > .01) { vec3 wide = vec3(.3 + .2 * broad2), g = soil * vec3(.55, .72, .42); vec2 vMap = vP.xz; ${BLOCKS} c = mix(c, block, built); rockK *= 1. - built; bump *= 1. - built; crown *= 1. - built; }`}
  diffuseColor.rgb *= c;`;

const ROAD = `
  float across = vRoad.x, along = vRoad.y, side = abs(across), half_ = vRoad.w, fx = fwidth(across) + .003, fz = fwidth(along) + .003, blur = smoothstep(30., 200., length(vViewPosition)), yard = step(2.9, vRoad.z), inside_ = step(.5, vBore.x);
  vec2 here = vec2(across, along) + vBore.y * step(vBore.x, .5) * .0; lay(here); vec3 sharp = laid(asphaltT, here / 4.), old = laid(wornT, here / 3.) * vec3(2.05, 2.02, 2.15), wide = texture2D(asphaltT, here.yx / 48.).rgb;
  float tired = smoothstep(.42, .68, gNoise(here * vec2(.09, .021) + 7.) + .22 * (gNoise(here * .8) - .5)); vec3 base = mix(mix(sharp, old, tired), wide, .22 + .35 * blur) * vec3(.4, .395, .38);
  surf = mix(laid(asphaltN, here / 4.), laid(wornN, here / 3.), tired); surf.xy = (surf.xy * 2. - 1.) * (1. - .85 * blur);
  { // cracks filled with tar wander over old asphalt; and here and there a patch of newer
    vec2 p = here * .55 + 1.7 * vec2(gNoise(here * .7), gNoise(here * .7 + 50.)); float a = abs(gNoise(p) - .5), w = fwidth(a) + .004; base *= 1. - .34 * smoothstep(.0045 + w, .001, a) * smoothstep(.66, .78, gNoise(here * .043 + 3.)) * min(1., .009 / w);
    float cell = floor(along / 48.); vec2 id = vec2(step(0., across), cell); float h = gHash(id + .7); vec2 q = vec2(side - half_ * .4, along - (cell + .5) * 48. + (gHash(id + 9.) - .5) * 22.), size = vec2(.8 + .8 * gHash(id + 4.), 1.5 + 11. * gHash(id + 2.)); vec2 e = size - abs(q); float in_ = min(e.x, e.y) + (gNoise(here * 5.) - .5) * .03, px = fwidth(in_) + .004, cut = smoothstep(-px, px, in_) * step(h, .16), seam = smoothstep(.035 + px, .02, abs(in_)) * step(h, .16); base = mix(base, sharp * vec3(.21, .21, .215), cut * .8); base *= 1. - .6 * seam; }
  float lane = abs(side - (half_ > 5.5 ? 2.15 : 1.85)), edge = half_ > 5.5 ? 4.2 : 3.65; if (yard < .5) base *= 1. - .13 * smoothstep(.45, .1, abs(lane - .8)) - .08 * smoothstep(.42, 0., lane) * gNoise(vec2(across * 3., along * .25));
  float worn = sharp.g * .7 + .3 * gNoise(here * 2.3), meet = vBore.x < .5 ? vBore.y : 99., white = 0., yellow = 0.;
  #define LINE(d, w) clamp((w * .5 - abs(d)) / fx + .5, 0., 1.) * min(1., w / fx)
  #define BAR(d, w) clamp((w * .5 - abs(d)) / fz + .5, 0., 1.) * min(1., w / fz)
  if (yard < .5) { // two yellow lines in the middle, a white one at each edge; broken where a road joins
    float gap = step(.5, fract(along / 2.)), near = step(meet, 9.) * step(0., meet), joinSide = step(.1, abs(vRoad.z - 2.)) * step(0., (vRoad.z - 2.) * across);
    float on = vRoad.z > 1.9 && vRoad.z < 2.1 ? smoothstep(8.6, 8.7, meet) : 1.; // a side road's lines stop short of the main road
    yellow = LINE(side - .13, .12) * on * (1. - near * (1. - step(1.9, vRoad.z) * step(vRoad.z, 2.1)) * gap); white = LINE(side - edge, .13) * on * (1. - near * joinSide * gap);
    if (vRoad.z > 1.9 && vRoad.z < 2.1) white = max(white, BAR(meet - 9.2, .5) * step(.3, -across * sign(vStop)) * step(side, edge) * step(.5, abs(vStop)));
  } else { // a station: bays along the shop, arrows and a line round the islands
    float u = along, v = across; float bay = LINE(0., 0.); vec2 q = vec2(abs(fract(u / 2.9) - .5) * 2.9, v - 12.6); white = max(white, clamp((.055 - abs(q.x - 1.45)) / fz + .5, 0., 1.) * step(abs(q.y), 2.5) * step(abs(u), 11.7));
    float oily = gNoise(here * .8) * gNoise(here * .21 + 4.); base *= 1. - .35 * smoothstep(.3, .6, oily); float slab = smoothstep(8.6, 8.4, abs(v + 11.)) * step(abs(u), 14.); vec3 con = vec3(.36, .355, .34) * (.75 + .5 * sharp.g) * (.85 + .25 * gNoise(here * .5)); vec2 j = abs(fract(vec2(u, v + 11.) / 4.5) - .5) * 4.5; con *= 1. - .5 * smoothstep(2.22, 2.24, max(j.x, j.y)); con *= 1. - .4 * smoothstep(.35, .6, oily); base = mix(base, con, slab);
    yellow = max(yellow, LINE(v - 14.6, .12) * 0.);
    // a line of pink neon let into the ground all round the pumps
    vec2 r = abs(vec2(u, v + 11.)) - vec2(15.6, 10.) + 2.6; float ring = abs(length(max(r, 0.)) + min(max(r.x, r.y), 0.) - 2.6), px = fwidth(ring), lit_ = mix(.14, 1., gAir.w); totalEmissiveRadiance += vec3(1., .05, .46) * lit_ * (2.6 * clamp((.045 - ring) / px + .5, 0., 1.) * min(1., .09 / px) + (.16 * exp(-ring * 2.2) + .05 * exp(-ring * .7)) * (.4 + base * 3.)); }
  white *= smoothstep(.12, .42, worn + .12); yellow *= smoothstep(.1, .4, worn + .14);
  base = mix(base, vec3(.72, .72, .69), white * .9); base = mix(base, vec3(.72, .42, .035), yellow * .92); white = max(white, yellow);
  // Beside the asphalt, whose edge has crumbled, lies gravel and dirt. In a tunnel there is a kerb instead.
  float ragged = side - half_ + (gNoise(here * vec2(1., .9)) - .5) * .5 + (gNoise(here * 4.3) - .5) * .22, dirt = yard > .5 || inside_ > .5 ? 0. : smoothstep(-.03, .05, ragged), sandy = yard > .5 ? 0. : smoothstep(-1.3, .1, ragged + (gNoise(here * .35 + 9.) - .5) * 1.4) * (1. - dirt) * (1. - inside_);
  vec3 grit = mix(texture2D(gravelT, vWorldAt.xz / 2.3).rgb * vec3(.95, .93, .9), texture2D(dirtT, vWorldAt.zx / 3.7).rgb * vec3(.98, 1.04, 1.12), smoothstep(.35, .7, gNoise(vWorldAt.xz * .4))) * (.85 + .3 * gNoise(vWorldAt.xz * .11)); { float strewn = clamp(vWood * 1.9, 0., 1.) * smoothstep(.3, .62, gNoise(here * vec2(.9, .55)) * .6 + gNoise(here * 3.3) * .4 + .16); grit = mix(grit, vec3(.115, .066, .034) * (.6 + .9 * gNoise(here * 9.)), strewn * .8); } base = mix(base, grit, dirt); base = mix(base, grit * .8, sandy * .55 * smoothstep(.3, .65, texture2D(gravelN, here / 1.7).b + .2 * sandy));
  if (dirt > .01) { vec3 n = texture2D(gravelN, vWorldAt.xz / 2.3).rgb; surf = mix(surf, vec3(n.xy * 2. - 1., 1.), dirt); }
  if (inside_ > .5) { float kerb = smoothstep(-.02, .02, side - half_); base = mix(base, vec3(.3, .3, .29) * (.7 + .5 * sharp.g), kerb); base = mix(base, vec3(.02), smoothstep(.05, .0, abs(side - half_) - .03) * .8); white *= 1. - kerb; }
  float open = inside_ > .5 ? smoothstep(.03, .4, vBore.y) : 1., damp = gAir.y * open, track = smoothstep(.42, .1, abs(lane - .8)) * step(side, half_), hollow = gNoise(vec2(across * .5, along * .11)) * .65 + gNoise(vec2(across, along) * .9) * .35;
  float pool = damp * smoothstep(.44, .84, hollow + track * .12); base *= 1. - .5 * damp; pool *= 1. - dirt * .7;
  float drift = gNoise(vec2(across * 1.3, along * .35)), lies = gAir.z * open * clamp(1.04 - track * (.75 + .3 * drift) - .3 * smoothstep(12., 3., side) * drift, 0., 1.); base = mix(base, vec3(.6, .64, .7), lies * .95); pool *= 1. - lies;
  diffuseColor.rgb *= base;`;

// The concrete bars at the head of the parking spaces stood on the painted lines. They move half a space along, into the middle, and an eighth fills the row.
function bars(g) {
  const p = g.attributes.position, ix = [...g.index.array], on = k => p.getX(k) < -7.39 && p.getX(k) > -7.61 && p.getY(k) < .16 && Math.abs(p.getZ(k)) < 9.6, first = new Map(), more = []; let n = p.count; const own = []; for (let k = 0; k < p.count; k++) if (on(k)) own.push(k);
  for (const k of own) if (p.getZ(k) < -7.7) first.set(k, n++); for (let i = 0; i < ix.length; i += 3) if (first.has(ix[i])) for (let e = 0; e < 3; e++) more.push(first.get(ix[i + e]));
  for (const [name, a] of Object.entries(g.attributes)) { const to = new a.array.constructor(n * a.itemSize); to.set(a.array.subarray(0, p.count * a.itemSize)); for (const [k, q] of first) for (let e = 0; e < a.itemSize; e++) to[q * a.itemSize + e] = a.array[k * a.itemSize + e]; g.setAttribute(name, new T.BufferAttribute(to, a.itemSize, a.normalized)); }
  const q = g.attributes.position; for (const k of own) q.setZ(k, q.getZ(k) + 1.45); for (const k of first.values()) q.setZ(k, q.getZ(k) - 1.45); g.setIndex([...ix, ...more]); g.computeBoundingBox(); g.computeBoundingSphere();
}

// The stone front was made with an opening exactly as wide as the tunnel's lining, all the way through, so stones poked through the lining wherever the
// road leans, climbs or bends. Behind the line where the lining starts, the stone now keeps well clear of it.
function flare(g) {
  const p = g.attributes.position; for (let k = 0; k < p.count; k++) { const x = p.getX(k), y = p.getY(k), z = p.getZ(k); if (z >= 0 || y > 9.8 || Math.abs(x) > 10.4) continue;
    if (z > -1) { p.setZ(k, 0); continue; } const up = Math.max(0, y - 3.2), l = Math.hypot(x / 7.77, up / 4.62) || 1; if (l > 1.05) continue; const grow = 1.09 / l; p.setX(k, x * grow); if (up) p.setY(k, 3.2 + up * grow); }
  p.needsUpdate = true;
}

export class Gorge extends Highway {
  constructor(scene, world, kit, env, extra) {
    G.gRidgeT = { value: new T.DataTexture(new Float32Array([-1e4]), 1, 1, T.RedFormat, T.FloatType) }; G.gRidgeT.value.needsUpdate = true; T.ShaderChunk.common = T.ShaderChunk.common.includes('RIDGE') ? T.ShaderChunk.common : T.ShaderChunk.common + '\n#define RIDGE\n'; T.ShaderChunk.lights_pars_begin = RIDGE + T.ShaderChunk.lights_pars_begin;
    Gorge.extra = extra; super(scene, world, kit, env); this.fall ??= { value: 0 };
  }

  materials(env) {
    super.materials(env); this.env = env; const { kit, pics, station, crags } = Gorge.extra, u = v => ({ value: v }), std = o => new T.MeshStandardMaterial({ envMap: env, envMapIntensity: 1, ...o }), blank = (n, v) => { const t = new T.DataTexture(new Uint8Array(v), 1, 1); t.needsUpdate = true; return t; };
    this.faceT = u(blank(1, [128, 128, 255, 255])); this.growT = u(blank(1, [0, 0, 0, 0])); this.prop = kit;
    const land = { cragT: u(pics.crag), cragN: u(pics.crag_n), strataT: u(pics.strata), strataN: u(pics.strata_n), scrubT: u(pics.scrub), scrubN: u(pics.scrub_n), dirtT: u(pics.dirt), gravelT: u(pics.gravel), gravelN: u(pics.gravel_n) };
    const ground = far => patch(std({ roughness: 1, side: T.DoubleSide }), 'gorge' + far, [
      ['v', 'common', `@\nvarying vec3 vP, vN;${far ? 'attribute vec3 mask; varying vec3 vMask;' : ''}`], ['v', 'begin_vertex', `@\nvP = (modelMatrix * vec4(position, 1.)).xyz; vN = normal;${far ? 'vMask = mask;' : ''}`],
      ['f', 'common', `@\nvarying vec3 vP, vN; uniform sampler2D cragT, cragN, strataT, strataN, scrubT, scrubN, dirtT, gravelT, gravelN${far ? '' : ', faceT, growT, street'}; ${far ? 'varying vec3 vMask;' : ''} vec3 bump, crown, lookN; float rockK, openK;${TRI}${CROWNS}`],
      ['f', 'map_fragment', GROUND(far)],
      ['f', 'normal_fragment_begin', 'vec3 normal = normalize((viewMatrix * vec4(normalize(lookN + crown * .8 + bump * smoothstep(900., 200., seen)), 0.)).xyz); vec3 nonPerturbedNormal = normal;'], ['f', 'normal_fragment_maps', ''],
      ['f', 'aomap_fragment', '@\nreflectedLight.indirectDiffuse *= openK * mix(1., .62 + .5 * crag.w, rockK); reflectedLight.directSpecular *= .25; reflectedLight.indirectSpecular *= .15 + .85 * gAir.y * .5;'],
    ], { ...land, faceT: this.faceT, growT: this.growT, street: u(this.pic('asphalt')) }, 'out');
    this.grass = new Grass(SIZE, this.eye, this.growT, land.scrubT, env); this.grass.thick = Gorge.thick ?? 1; this.scene.add(this.grass.group); (this.fine ??= []).push(this.grass.group);
    this.litter = new Litter(SIZE, this.eye, this.growT, land.scrubT, env); this.litter.thick = this.grass.thick; this.scene.add(this.litter.group); this.fine.push(this.litter.group);
    this.ground_ = ground(false); this.farLand = ground(true);
    this.road = patch(std({ roughness: .88, side: T.DoubleSide }), 'gorgeroad', [
      ['v', 'common', '@\nattribute vec4 road; attribute vec2 bore; attribute float stop; varying vec4 vRoad; varying vec3 vWorldAt; varying vec2 vBore; varying float vStop, vWood; uniform sampler2D growT;'], ['v', 'begin_vertex', '@\nvRoad = road; vBore = bore; vStop = stop; vWorldAt = (modelMatrix * vec4(position, 1.)).xyz; vWood = textureLod(growT, vWorldAt.xz / ' + SIZE + '. + .5, 0.).x;'],
      ['f', 'common', `@\nvarying vec4 vRoad; varying vec2 vBore; varying float vStop, vWood;\n#define UNDER_LATER\n#define BEAMED 1.\n uniform sampler2D asphaltT, asphaltN, wornT, wornN, gravelT, gravelN, dirtT; uniform float gFall; vec3 surf;${LAID}${LAMPLIGHT}${UNDER}`], ['f', 'map_fragment', ROAD],
      ...ROAD_END('across'), ['f', 'roughnessmap_fragment', ''],
    ].map(e => e[1] === 'roughnessmap_fragment' && e[2] ? [e[0], e[1], e[2] + ' roughnessFactor = mix(roughnessFactor, mix(.97, .6, damp), dirt);'] : e).filter(e => e[2]), { asphaltT: u(this.pic('asphalt')), asphaltN: u(this.pic('asphalt_n', false)), wornT: u(this.pic('worn')), wornN: u(this.pic('worn_n', false)), gravelT: land.gravelT, gravelN: land.gravelN, dirtT: land.dirtT, carPlace: carShade.place, carSize: carShade.size, gFall: this.fall, growT: this.growT });

    // The canyon's own pieces.
    const SHADE = [['v', 'common', '@\nattribute float shade; varying float vShade;'], ['v', 'begin_vertex', '@\nvShade = shade;'], ['f', 'common', '@\nvarying float vShade;'], ['f', 'aomap_fragment', '@\nreflectedLight.indirectDiffuse *= mix(.35, 1., vShade); reflectedLight.indirectSpecular *= mix(.35, 1., vShade);']], leaves = new Set(['shrub_02', 'shrub_03', 'wild_rooibos_bush', 'searsia_lucida', 'grass_medium_01']);
    this.near = u(new T.Vector3()); this.mats = Object.fromEntries(Object.entries(kit.mats).map(([k, d]) => {
      const m = std({ color: new T.Color(...d.color), metalness: d.metal, roughness: d.rough, side: T.DoubleSide }), t = kit.textures; if (d.map !== undefined) m.map = tex(t[d.map]); if (d.bump !== undefined) m.normalMap = tex(t[d.bump], false); if (d.glow) m.emissive = new T.Color(...d.glow);
      if (k === 'masonry') { m.map = pics.masonry; m.normalMap = pics.masonry_n; m.color.setRGB(.7, .63, .53); return [k, patch(m, 'masonry', [...SHADE, ['f', 'normal_fragment_maps', T.ShaderChunk.normal_fragment_maps.replace('texture2D( normalMap, vNormalMapUv ).xyz * 2.0 - 1.0;', 'texture2D( normalMap, vNormalMapUv ).xyz * 2.0 - 1.0; float tall = mapN.z * .5 + .5; mapN.z = sqrt(max(.05, 1. - dot(mapN.xy, mapN.xy))); diffuseColor.rgb *= .5 + .7 * tall;')]], {}, 'out')]; }
      if (leaves.has(k)) { m.alphaTest = .4; m.alphaToCoverage = true; m.color.setRGB(...(k === 'grass_medium_01' ? [1.02, 1.16, .5] : k === 'shrub_03' ? [.9, 1.02, .62] : [.8, .98, .6])); return [k, patch(m, 'brush', [SHADE[0], SHADE[2], ['v', 'begin_vertex', '@\nvShade = shade; { vec3 c = (modelMatrix * instanceMatrix * vec4(0., 0., 0., 1.)).xyz; transformed *= smoothstep(' + (k === 'grass_medium_01' ? '60., 46.' : '310., 270.') + ', distance(c.xz, eye.xz)); transformed.xz += vec2(sin(gTime * 1.6 + c.x + position.y * 2.), cos(gTime * 1.3 + c.z)) * .02 * position.y; }'], ['v', 'common', '@\nuniform vec3 eye; uniform float gTime; attribute float shade; varying float vShade;'],
        ['f', 'normal_fragment_begin', 'vec3 normal = normalize(vNormal); vec3 nonPerturbedNormal = normal;'], ['f', 'aomap_fragment', '@\nreflectedLight.directSpecular *= 0.; reflectedLight.indirectSpecular *= 0.; { vec3 L = directLight.direction; reflectedLight.directDiffuse += directLight.color * BRDF_Lambert(material.diffuseContribution) * vec3(1.2, 1.15, .7) * (.4 * max(0., -dot(L, normal)) + 1.4 * pow(max(0., -dot(L, geometryViewDir)), 5.)) * vShade; reflectedLight.directDiffuse *= mix(.45, 1., vShade); reflectedLight.indirectDiffuse *= mix(.35, 1.2, vShade); }']].filter((e, i) => i), { eye: this.near, gTime: G.gTime }, 'tree')]; }
      return [k, patch(m, 'prop', SHADE, {}, 'out')];
    }));
    for (const [k, d] of Object.entries(crags.mats)) this.mats[k] = patch(std({ map: tex(crags.textures[d.map]), normalMap: tex(crags.textures[d.bump], false), roughness: d.rough, side: T.DoubleSide }), 'prop', SHADE, {}, 'out');
    this.propParts = {}; for (const p of crags.parts) this.propParts[p.group] = [[p.geo, p.mat]]; for (const p of kit.parts) (this.propParts[p.group] ??= []).push([p.geo, p.mat]); for (const [g] of this.propParts.mouth ?? []) flare(g);
    // The petrol stations have their own materials. What stands behind the shop's glass is lit by its lamps, and glass keeps its shine however clear it is.
    for (const [k, d] of Object.entries(station.mats)) {
      const t = station.textures, m = std({ color: new T.Color(...d.color), metalness: d.metal, roughness: d.rough, side: T.DoubleSide }); if (d.map !== undefined) m.map = tex(t[d.map]); if (d.bump !== undefined) m.normalMap = tex(t[d.bump], false); if (d.glow) { m.emissive = new T.Color(...d.glow); if (m.map) m.emissiveMap = m.map; }
      const more = d.clear ? [['f', 'opaque_fragment', 'diffuseColor.a = clamp(diffuseColor.a + dot(reflectedLight.directSpecular + reflectedLight.indirectSpecular, vec3(.33)) * .8, 0., .9); outgoingLight /= mix(1., diffuseColor.a, .75);\n@']] : []; if (d.clear) { m.transparent = true; m.opacity = d.clear; m.depthWrite = false; }
      this.mats['gas:' + k] = patch(m, d.clear ? 'pane' : 'prop', [...SHADE, ...more], {}, 'out');
    }
    for (const p of station.parts) (this.propParts[p.group] ??= []).push([p.geo, 'gas:' + p.mat]); for (const [g, mat] of this.propParts.shop ?? []) if (mat === 'gas:slab') bars(g);
    for (const t of this.trees) if (t.name === 'bush0') for (const m of [t.matNear, t.matFar, t.full.material]) m.color.multiply(new T.Color(1.02, 1.12, .72)); // drier than in Japan
  }

  urban(x, z) { return this.world.urban(x, z); }

  // A place beside the road. Points count on past the end of a closed road; `r` is the road.
  pt(i, r = this.r) { return r.loop ? r.from + ((i - r.from) % r.n + r.n) % r.n : Math.max(r.from, Math.min(r.from + r.n - 1, i)); }
  spot(i, lat, up, o = this.origin, out = new T.Vector3()) {
    const w = this.world, f = Math.floor(i), t = i - f, r = this.r ?? w.roads[w.of[w.at(f)]], j = this.pt(f, r), p = w.pts[j], d = w.dir[j], b = w.bank[j], side = lat - up * b; out.x = p.x - d.z * side - o.x; out.y = p.y + lat * b + up - o.y; out.z = p.z + d.x * side - o.z;
    if (t) { const k = this.pt(f + 1, r), q = w.pts[k], e = w.dir[k]; out.x += t * (q.x - p.x - (e.z - d.z) * side); out.y += t * (q.y - p.y + lat * (w.bank[k] - b)); out.z += t * (q.z - p.z + (e.x - d.x) * side); } return out;
  }
  stand(i, lat, up, { turn = 0, scale = 1, lean = true, sy = scale, sx = scale } = {}) {
    const j = this.pt(Math.floor(i)), k = this.pt(Math.floor(i) + 1), t = i % 1, w = this.world, dx = w.dir[j].x * (1 - t) + w.dir[k].x * t, dz = w.dir[j].z * (1 - t) + w.dir[k].z * t, b = lean ? w.bank[j] : 0, g = lean ? (w.pts[k].y - w.pts[j].y) / w.roads[w.of[j]].gap : 0, m = new T.Matrix4();
    const X = new T.Vector3(-dz, b, dx).normalize(), Z = new T.Vector3(-dx, -g, -dz).normalize(), Y = new T.Vector3().crossVectors(Z, X); if (turn) { X.negate(); Z.negate(); } return m.makeBasis(X.multiplyScalar(sx), Y.multiplyScalar(sy), Z.multiplyScalar(scale)).setPosition(this.spot(i, lat, up));
  }
  prop_(group, name, list, { shadow = true } = {}) { if (!list.length) return; let first; for (const [geo, mat] of this.propParts[name]) { const m = new T.InstancedMesh(geo, this.mats[mat], list.length); if (first) m.instanceMatrix = first; else { list.forEach((x, k) => m.setMatrixAt(k, x)); first = m.instanceMatrix; } m.castShadow = shadow && !INDOORS.test(mat); m.receiveShadow = true; if (mat === 'gas:pane') m.renderOrder = 2; m.computeBoundingSphere(); group.add(m); } }

  tunnelAt(i) { const w = this.world, k = w.tunnels.findIndex(t => i >= t.from && i <= t.to); if (k < 0) return null; const t = w.tunnels[k]; return { k, t, near: Math.min(i - t.from, t.to - i) * 3, color: k % 3 === 1 ? 2 : 1 }; }
  boreLamp(q, k, out) { const r = this.world.roads[this.world.of[q.i]], m = (q.i - r.from + q.t) * 3, f = (m - 6) / LAMPS, base = Math.round(f) + (k >> 1) - (f > Math.round(f) ? 0 : 1); this.r = r; return this.spot(r.from + (base * LAMPS + 6) / 3, k & 1 ? 6.2 : -6.2, 5.3, ORIGIN, out); }

  // One stretch of road: 64 points, about 192 m. Written in steps, so building it never holds up a frame.
  *build({ r, a, b, key }) {
    const w = this.world, mid = w.pts[this.pt((a + b) >> 1, r)], origin = new T.Vector3(Math.round(mid.x), 0, Math.round(mid.z)), group = new T.Group(); group.position.copy(origin); group.userData = { own: [], lods: [], c: key };
    const use = () => { this.origin = origin; this.r = r; }, kindAt = i => { const k = w.kind[this.pt(i, r)]; return k === 1 && w.kind[this.pt(i + 1, r)] !== 1 ? 0 : k; /* a tunnel ends at its last point, where its stone front stands */ }, runs = []; use(); for (let i = a; i < b;) { let e = i; while (e < b && kindAt(e) === kindAt(i)) e++; runs.push([i, e, kindAt(i)]); i = e; }
    const joins = w.joins.filter(j => w.of[j.point] === r.k), ends = w.joins.filter(j => j.road === r.k), padOf = i => w.pads.find(p => r.k === 0 && Math.abs(w.apart(this.pt(i), p.at)) * 3 < YARD.along);
    { const P = [], N = [], R = [], B = [], S = [], I = [], v = new T.Vector3(), h = r.half; let rows = 0;
      for (const [f, e, kind] of runs) for (let i = f; i <= e; i++) {
        const j = this.pt(i), t = kind === 1 ? this.tunnelAt(Math.min(j, r.from + r.n - 1)) ?? this.tunnelAt(this.pt(i - 1)) : null, join = joins.find(q => Math.abs(q.point - j) < 12), end = ends.find(q => (j - q.tip) * q.way < 200 && (j - q.tip) * q.way >= 0), d = end ? (j - end.tip) * end.way * 3 : join ? Math.abs(j - join.point) * 3 : 99, main = end ? w.roads[end.on].half : 0;
        const flare = end && d < main + 9 ? 2.6 * Math.max(0, 1 - Math.max(0, d - main) / 9) ** 2 : 0, H = h + flare, pad = padOf(i), lats = kind === 1 ? [-WALL, -h, 0, h, WALL] : kind === 2 ? [-h - .56, -h, 0, h, h + .56] : [-H - SHOULDER - 1.3, -H - SHOULDER * .9, 0, H + SHOULDER * .9, H + SHOULDER + 1.3];
        lats.forEach((l, k) => { let up = kind || k % 4 ? 0 : -.75; if (!kind && k !== 2) { if (end && d < main + 1.5 && Math.abs(l) > H) { l = Math.sign(l) * H; up = -.05; } if (join && Math.sign(l) === join.side && d < w.roads[join.road].half + 2 || pad && Math.sign(l) === pad.side) { l = Math.sign(l) * (h + (k % 4 ? 0 : .3)); up = k % 4 ? 0 : -.3; } } if (end && d < main + 1) up -= .025; this.spot(i, l, up, origin, v); P.push(v.x, v.y, v.z); N.push(0, 1, 0); R.push(l, (i - r.from) % 4096 * 3, join ? 2 + .25 * join.side : 2, H); B.push(t ? t.color : 0, t ? .55 * Math.exp(-t.near / 11) : d); S.push(end ? end.way : 0); });
        if (i > f) for (let k = 0; k < 4; k++) { const o = rows * 5 + k; I.push(o, o - 5, o + 1, o + 1, o - 5, o - 4); } rows++;
      }
      this.mesh(group, this.geometry({ position: [P, 3], normal: [N, 3], road: [R, 4], bore: [B, 2], stop: [S, 1] }, I), this.road); }
    yield; use();

    const conc = [], steel = [], posts = [], stones = [], columns = [], lights = [], fans = [], phones = [], exits = [], mouths = [], lamps = [], markers = [], beam = [[0, .42], [.075, .5], [0, .58], [.075, .68], [0, .76]];
    for (const [k, s] of [[0, -1], [1, 1]]) {
      const at = i => w.guard[k][this.pt(i)]; let from = -1; for (let i = a; i <= b; i++) { const on = i < b && at(i) === STEEL; if (on && from < 0) from = i; if (!on && from >= 0) { const e = Math.min(b, i); if (e > from) steel.push(this.sweep(from, e, beam.map(([o, h]) => [s * (r.half + .95 + .05 - o), h]), 1)); from = -1; } if (on) posts.push(this.stand(i, s * (r.half + 1.12), -.05, { turn: s < 0, lean: false })); if (i < b && at(i) === STONE) stones.push(this.stand(i + .5, s * (r.half + 1.04), -.04, { turn: s < 0, scale: 1.01, sy: 1, sx: 1 })); if (i < b && !w.guard[k][this.pt(i)] && i % 14 === 5 && !kindAt(i) && !(r.k === 0 && padOf(i)) && this.beside(w.pts[this.pt(i)].x - w.dir[this.pt(i)].z * s * (r.half + SHOULDER + .3), w.pts[this.pt(i)].z + w.dir[this.pt(i)].x * s * (r.half + SHOULDER + .3), 1)) markers.push(this.stand(i, s * (r.half + SHOULDER + .3), -.05, { lean: false })); }
    }
    for (const [f, e, kind] of runs) {
      if (kind === 2) { const h = r.half; for (const s of [-1, 1]) conc.push(this.sweep(f, e, [[s * (h + .55), 0], [s * (h + .57), .95], [s * (h + .87), .95], [s * (h + .87), -.5], [s * (h - .4), -.9], [s * (h - 1.4), -2.1], [0, -2.1]], 1)); for (let i = f + 5; i < e; i += 11) { const p = w.pts[this.pt(i)], low = w.terrain(p.x, p.z), high = p.y - 2.1 - low; if (high > 2) columns.push(this.stand(i, 0, -2, { lean: false, sy: -(high + 3), sx: .62 })); } }
      if (kind === 1) { this.tube(group, f, e, r); for (let i = f; i < e; i++) { const n = i - r.from; if (n % 4 === 2) for (const u of [-1, 1]) lights.push(this.stand(i, u * 6.45, 5.5, { lean: false }).multiply(new T.Matrix4().makeRotationZ(-u * .75))); const near = this.tunnelAt(this.pt(i))?.near ?? 0; if (n % 40 === 12 && near > 60) for (const u of [-1.7, 1.7]) fans.push(this.stand(i, u, 6.35, { lean: false })); if (n % 48 === 20 && near > 40) phones.push(this.stand(i, 7.66, 0, { lean: false })); if (n % 48 === 36 && near > 40) exits.push(this.stand(i, -7.68, 0, { turn: 1, lean: false })); } }
      yield; use();
    }
    for (const t of w.tunnels) { if (t.from >= a && t.from < b) mouths.push(this.stand(t.from, 0, 0, { lean: false })); if (t.to >= a && t.to < b) mouths.push(this.stand(t.to, 0, 0, { turn: 1, lean: false })); }
    for (const i of this.lampPoints(r)) if (i >= a && i < b) { const f = this.lampFoot(i); if (f) { lamps.push(this.lampStand(i)); columns.push(this.stand(f.i, f.l, f.up + .13, { sx: .075, scale: .26, sy: -3, lean: false })); } }
    this.sweeps(group, conc, this.concrete, { cast: true }); this.sweeps(group, steel, this.steel, { cast: true }); this.prop_(group, 'railpost', posts, { shadow: false }); this.prop_(group, 'parapet', stones); this.prop_(group, 'mouth', mouths); this.prop_(group, 'marker', markers); this.instanced(group, 'column', columns); this.instanced(group, 'lamp', lamps);
    const T_ = { shadow: false, mats: this.tunnelMats }; this.instanced(group, 'fan', fans, T_); this.instanced(group, 'light', lights, T_); this.instanced(group, 'phone', phones, T_); this.instanced(group, 'exit', exits, T_); yield; use();
    this.boards(group, r, a, b); return group;
  }

  // A tunnel with one bore for both directions.
  tube(group, a, b, r) {
    const prof = [[-WALL, 0], [-WALL, 1.6], [-WALL, 3.2]]; for (let k = 1; k <= 18; k++) { const t = Math.PI * k / 18; prof.push([-Math.cos(t) * WALL, 3.2 + Math.sin(t) * 4.6]); } prof.push([WALL, 1.6], [WALL, 0]);
    const nor = prof.map(([x, y]) => { if (y <= 3.2) return [-Math.sign(x), 0]; const u = x / WALL ** 2, v = (y - 3.2) / 4.6 ** 2, l = Math.hypot(u, v); return [-u / l, -v / l]; }), girth = [0]; for (let k = 1; k < prof.length; k++) girth.push(girth[k - 1] + Math.hypot(prof[k][0] - prof[k - 1][0], prof[k][1] - prof[k - 1][1]));
    const P = [], N = [], A = [], F = [], I = [], n = prof.length, v = new T.Vector3(), w = this.world;
    for (let i = a; i <= b; i++) { const base = P.length / 3, j = this.pt(i), t = this.tunnelAt(j) ?? this.tunnelAt(this.pt(i - 1)), d = w.dir[j]; prof.forEach(([x, y], k) => { this.spot(i, x, y, this.origin, v); P.push(v.x, v.y, v.z); N.push(-d.z * nor[k][0], nor[k][1], d.x * nor[k][0]); A.push(x, y, (i - r.from) * 3, girth[k]); F.push(nor[k][0], nor[k][1], t.color, .5 * Math.exp(-t.near / 9)); }); if (i > a) for (let k = 0; k < n - 1; k++) { const q = base + k; I.push(q, q + 1, q - n, q + 1, q + 1 - n, q - n); } }
    // At each end a collar reaches out behind the stone front, so nothing shows between the two where the road leans or climbs.
    for (const [i, s] of [[a, 1], [b, -1]]) { const j = this.pt(i), m = w.mouths.find(m => m.i === j && m.s === s); if (!m) continue; const base = P.length / 3, d = w.dir[j], t = this.tunnelAt(j) ?? this.tunnelAt(this.pt(i - 1)); prof.forEach(([x, y], k) => { for (const out of [0, .9]) { this.spot(i, x - nor[k][0] * out, y - nor[k][1] * out, this.origin, v); P.push(v.x, v.y, v.z); N.push(-d.x * s, 0, -d.z * s); A.push(x, Math.max(y, 3.6), (i - r.from) * 3, girth[k]); F.push(nor[k][0], nor[k][1], t.color, .5); } if (k) { const q = base + k * 2; I.push(q - 2, q - 1, q, q, q - 1, q + 1); } }); }
    this.mesh(group, this.geometry({ position: [P, 3], normal: [N, 3], at: [A, 4], face: [F, 4] }, I), this.lining, { cast: true });
  }

  // Street lamps: through the edge of town, at the stations, where roads meet and before tunnels.
  lampPoints(r) {
    return (this.lit_ ??= new Map()).get(r.k) ?? (() => { const w = this.world, l = []; for (let i = r.from + 6; i < r.from + r.n; i += 12) { if (w.kind[i]) continue; const p = w.pts[i], town = r.k === 0 && w.urban(p.x + w.dir[i].z * 80, p.z - w.dir[i].x * 80) + w.urban(p.x - w.dir[i].z * 80, p.z + w.dir[i].x * 80) > .3, near = r.k === 0 && w.pads.some(q => Math.abs(w.apart(i, q.at)) < 40) || w.joins.some(j => Math.hypot(j.x - p.x, j.z - p.z) < 50) || w.mouths.some(m => Math.hypot(m.x - p.x, m.z - p.z) < 60); if (town || near) l.push(i); } this.lit_.set(r.k, l); return l; })();
  }
  // Whether a spot is at least `gap` metres clear of the asphalt of every road and station.
  beside(x, z, gap) { const w = this.world, q = w.road(x, z, this.q_ ??= {}); return !(Math.abs(q.lat) - (w.half[q.i] ?? 0) < gap) && w.pads.every(p => w.yard(p, x, z) > gap) && !(w.urban(x, z) > .3 && Math.abs(((x + 17.5) % 230 + 345) % 230 - 115) < 9 + gap); }
  // Where a lamp stands: beside the road, clear of every other one, where the ground is closest to level with it, and how far that ground lies above or below the road. Null if there is no good place.
  lampFoot(i) {
    return (this.feet ??= new Map()).get(i) ?? (() => {
      const w = this.world, at = (i, s) => { const p = w.pts[i], d = w.dir[i], l = s * (w.half[i] + 2.6); if ([-3, -1, 0, 1, 3].some(o => w.kind[w.step(i, o)] === 1) || w.kind[i] || !this.beside(p.x - d.z * l, p.z + d.x * l, 1.7)) return null; let y = 1e9; for (const [a, b] of [[0, 0], [.3, 0], [-.3, 0], [0, .3], [0, -.3]]) y = Math.min(y, w.terrain(p.x - d.z * l + a, p.z + d.x * l + b)); return { i, l, up: y - p.y - l * w.bank[i] }; };
      const s = this.lampSide(i); let best = null, least = 3; for (const move of [0, 3, -3, 5, -5]) for (const e of [s, -s]) { const f = at(w.step(i, move), e); if (!f) continue; const v = Math.abs(f.up) + Math.abs(move) * .1 + (e === s ? 0 : .3); if (v < least) { least = v; best = f; } } this.feet.set(i, best); return best;
    })();
  }
  lampSide(i) { const w = this.world; for (const p of w.pads) if (w.of[i] === 0 && Math.abs(w.apart(i, p.at)) < 20) return -p.side; for (const j of w.joins) if (Math.abs(j.point - i) < 5) return -j.side; return Math.floor(i / 12) % 2 ? 1 : -1; }
  lampStand(i) { const f = this.lampFoot(i); return this.stand(f.i, f.l, f.up - .78, { lean: false }); } // the model's foot is .92 m up, made for standing on a barrier
  lampsNear(here) {
    const w = this.world, i = Math.round(here), r = w.roads[w.of[w.at(i)]]; if (this.lampMid === i >> 2) return this.lampList; this.lampMid = i >> 2; this.r = r; const zero = ORIGIN, p = w.pts[w.at(i)], list = [];
    for (const q of w.roads) for (const k of this.lampPoints(q)) { const o = w.pts[k], d = Math.hypot(o.x - p.x, o.z - p.z); if (d > 900) continue; this.r = q; const f = this.lampFoot(k); if (!f) continue; const { l, up } = f, y = up + 10.2; list.push({ d, mid: this.spot(f.i, l * .6, y - .15, zero), heads: [this.spot(f.i, l - 3.7, y, zero), this.spot(f.i, l + 3.7, y, zero)] }); }
    for (const a of w.pads) { const d = Math.hypot(a.x - p.x, a.z - p.z); if (d < 1500) for (const [u, v] of [[-7, CANOPY.v], [7, CANOPY.v], [0, SHOP.v - 8]]) { const at = this.onPad(a, u, v, 6.6); list.push({ d: d * .5, mid: at, power: v < 0 ? .16 : .3, heads: [] }); } }
    return this.lampList = list.sort((a, b) => a.d - b.d);
  }

  // A point on a station's ground: metres along the road and away from it.
  onPad(p, u, v, up = 0, out = new T.Vector3()) { return out.set(p.x + p.dx * u - p.dz * p.side * v, p.y + up, p.z + p.dz * u + p.dx * p.side * v); }
  // Where pieces of the kit stand there: their left side faces the road.
  padStand(p, u, v, turn = 0, up = 0) { const X = new T.Vector3(-p.dz * p.side, 0, p.dx * p.side).applyAxisAngle(UP, turn), Y = UP.clone(), Z = new T.Vector3().crossVectors(X, Y); return new T.Matrix4().makeBasis(X, Y, Z).setPosition(this.onPad(p, u, v, up)); }

  // The neon of the station near `pos`, as lines of light for the surfaces around it (see lights.js).
  shine(pos, night) {
    const p = this.world.pads.find(p => Math.hypot(p.x - pos.x, p.z - pos.z) < 260); if (!p) return neon(null); const c = CANOPY.v, PINK = [1, .05, .46], CYAN = [.02, .62, 1], BLUE = [.05, .2, 1], e = 12.85, d = 7.85, line = (u0, v0, h0, u1, v1, h1, ...how) => [this.onPad(p, u0, v0, h0), this.onPad(p, u1, v1, h1), ...how], round = (h, ...how) => [[-e, -d, e, -d], [-e, d, e, d], [-e, -d, -e, d], [e, -d, e, d]].map(([a, b, f, g]) => line(a, c + b, h, f, c + g, h, ...how));
    p.tubes ??= [...round(5.2, PINK, 1.5, 2.6), ...round(6.42, CYAN, .9, 2.4), line(-11.5, c - 4, 5.1, 11.5, c - 4, 5.1, BLUE, 5, 1.6), line(-11.5, c + 4, 5.1, 11.5, c + 4, 5.1, BLUE, 5, 1.6), line(-11.3, SHOP.v - 5.98, 3.5, 11.3, SHOP.v - 5.98, 3.5, PINK, 1.6, 2.4), line(-11.3, SHOP.v - 5.98, 4.1, 11.3, SHOP.v - 5.98, 4.1, CYAN, .8, 2.2), line(TOTEM.u, TOTEM.v, 1.6, TOTEM.u, TOTEM.v, 9.5, PINK, 1.6, 2)];
    neon(this.onPad(p, 0, 0, 0, this.mid_ ??= new T.Vector3()), p.tubes, .12 + .88 * night);
  }

  // The two petrol stations.
  rest() {
    for (const p of this.world.pads) {
      const group = new T.Group(), P = [], N = [], R = [], B = [], S = [], I = [], nu = 20, nv = 12, V = new T.Vector3(); group.userData = { own: [], lods: [] };
      for (let j = 0; j <= nv; j++) for (let i = 0; i <= nu; i++) { const u = (i / nu * 2 - 1) * YARD.along, v = (j / nv - .5) * YARD.deep - (j ? 0 : .3); this.onPad(p, u, v, i === 0 || i === nu || j === nv ? -.3 : -.012, V); P.push(V.x, V.y, V.z); N.push(0, 1, 0); R.push(v, u, 3, 99); B.push(0, 99); S.push(0); if (i && j) { const k = j * (nu + 1) + i, a = [k, k - 1, k - nu - 1, k - 1, k - nu - 2, k - nu - 1]; I.push(...(p.side > 0 ? a.reverse() : a)); } }
      this.mesh(group, this.geometry({ position: [P, 3], normal: [N, 3], road: [R, 4], bore: [B, 2], stop: [S, 1] }, I), this.road);
      this.prop_(group, 'canopy', [this.padStand(p, 0, CANOPY.v)]); this.prop_(group, 'pumps', ISLANDS.map(([v, u]) => this.padStand(p, u, CANOPY.v + v))); this.prop_(group, 'shop', [this.padStand(p, 0, SHOP.v)]); this.prop_(group, 'totem', [this.padStand(p, TOTEM.u, TOTEM.v)]);
      const name = p.name === 'top' ? 'SUMMIT GAS' : 'COASTLINE GAS', put = (draw, W, H, u, v, up, turn, px = 1024) => { const t = tex(canvas(px, Math.round(px * H / W), draw)), m = new T.Mesh(new T.PlaneGeometry(W, H), new T.MeshStandardMaterial({ map: t, emissiveMap: t, emissive: 0xffffff, emissiveIntensity: .5, roughness: .4, envMap: this.env })); m.applyMatrix4(this.padStand(p, u, v, turn, up)); group.add(m); (this.signsLit ??= []).push(m.material); };
      const sign = 'name' + (p.name === 'top' ? 0 : 1); this.prop_(group, sign, [this.padStand(p, 0, CANOPY.v - 7.87, 0, 5.8), ...[-1, 1].map(e => this.padStand(p, 12.92 * e, CANOPY.v, 0, 5.8).multiply(new T.Matrix4().makeRotationY(-e * p.side * Math.PI / 2)))]); this.prop_(group, 'mart', [this.padStand(p, 0, SHOP.v - 6.14, 0, 4.55)]);
      const prices = (x, W, H) => { x.fillStyle = '#12100f'; x.fillRect(0, 0, W, H); x.fillStyle = '#0d1018'; x.fillRect(0, 0, W, H * .27); x.fillStyle = '#ff4fc0'; x.fillRect(0, H * .265, W, H * .006); x.textAlign = 'center'; x.textBaseline = 'middle'; x.font = `italic 800 ${H * .13}px Arial,sans-serif`; x.fillText(name.split(' ')[0], W / 2, H * .1, W * .9); x.fillText('GAS', W / 2, H * .205); [['Regular', '4.59'], ['Plus', '4.79'], ['Premium', '4.99']].forEach(([a, b], k) => { const y = H * (.38 + k * .22); x.textAlign = 'left'; x.fillStyle = '#d9d5cb'; x.font = `600 ${H * .05}px Arial,sans-serif`; x.fillText(a, W * .07, y - H * .015); x.textAlign = 'right'; x.fillStyle = '#4fe3ff'; x.font = `700 ${H * .125}px "Courier New",monospace`; x.fillText(b, W * .94, y + H * .03); }); };
      for (const e of [0, Math.PI]) put(prices, 3.1, 4.8, TOTEM.u + (e ? .23 : -.23) * p.side, TOTEM.v, 7, e, 768); // one face for each direction of traffic
      this.root.add(group);
    }
  }

  // Road signs: bends ahead, tunnels by name, and which way the roads go.
  boards(group, r, a, b) {
    const w = this.world, F = (x, px, bold = 700) => { x.font = `${bold} ${Math.round(px)}px "Arial Narrow","Helvetica Neue",Arial,sans-serif`; }, post = (i, lat, high, wide = 0) => this.instanced(group, 'column', (wide ? [-wide, wide] : [0]).map(o => { const j = this.pt(i), p = w.pts[j], d = w.dir[j], l = lat + o, down = Math.min(0, w.terrain(p.x - d.z * l, p.z + d.x * l) - p.y); return this.stand(i, l, high, { sx: .012, sy: down - high - 1.2, scale: .035, lean: false }); }));
    // A place near point i where a board W wide stands clear of the rock: nearer the road or a little further along if need be.
    const place = (i, s, lat, up, W, H, on = 1) => { let best = [i, lat], least = 1e9; for (const move of [0, 3, 6, 9, 12, -4, 16, -8, 20, 26, 32]) for (const l of [lat, lat - .6, lat - 1.2, lat - 1.6]) { const at = i - on * move, j = this.pt(at), p = w.pts[j], d = w.dir[j]; if (w.kind[j] || l - W / 2 < r.half + .3 || [-W / 2, W / 2].some(o => !this.beside(p.x - d.z * (l + o) * s, p.z + d.x * (l + o) * s, .25))) continue; let high = 0; for (const o of [-W / 2 - .1, 0, W / 2 + .1]) for (const f of [-.5, .5]) { const q = (l + o) * s; high = Math.max(high, w.terrain(p.x - d.z * q + d.x * f, p.z + d.x * q + d.z * f) - p.y - (up - H / 2 - .5)); } const v = high + (high > 0 ? 100 : 0) + Math.abs(move) * .1 + (lat - l) * .4; if (v < least) { least = v; best = [at, l]; } } return [best[0], best[1] * s]; };
    const show = (draw, W, H, i, lat, up, back, px = 512) => { const key = draw.key + W, m = (this.faces ??= new Map()).get(key) ?? (() => { const t = tex(canvas(px, Math.round(px * H / W), draw)); const m = new T.MeshStandardMaterial({ map: t, emissiveMap: t, emissive: 0xffffff, emissiveIntensity: .05, roughness: .5, envMap: this.env, alphaTest: .5 }); this.faces.set(key, m); return m; })(), q = new T.Mesh(new T.PlaneGeometry(W, H), m); q.applyMatrix4(this.stand(i, lat, up, { turn: back, lean: false })); q.castShadow = true; group.add(q); const z = q.clone(); z.material = this.steel; z.applyMatrix4(new T.Matrix4()); z.translateZ(-.02); z.castShadow = false; if (W > 1.5) group.add(z); };
    const key = (k, f) => { f.key = k; return f; };
    const bend = (s, tight) => key('bend' + s + tight, (x, W) => { x.translate(W / 2, W / 2); x.rotate(Math.PI / 4); const e = W * .345; x.fillStyle = '#f4b712'; x.beginPath(); x.roundRect(-e, -e, 2 * e, 2 * e, W * .04); x.fill(); x.strokeStyle = '#111'; x.lineWidth = W * .012; x.beginPath(); x.roundRect(-e + W * .02, -e + W * .02, 2 * e - W * .04, 2 * e - W * .04, W * .03); x.stroke(); x.rotate(-Math.PI / 4); x.scale(s, 1); x.lineWidth = W * .075; x.beginPath(); x.moveTo(-W * .1, W * .27); if (tight) { x.lineTo(-W * .1, -W * .05); x.lineTo(W * .1, -W * .05); } else { x.lineTo(-W * .1, W * .08); x.quadraticCurveTo(-W * .1, -W * .08, W * .06, -W * .17); } x.stroke(); x.fillStyle = '#111'; x.beginPath(); if (tight) { x.moveTo(W * .09, -W * .15); x.lineTo(W * .24, -W * .05); x.lineTo(W * .09, W * .05); } else { x.moveTo(W * .0, -W * .26); x.lineTo(W * .19, -W * .24); x.lineTo(W * .08, -W * .08); } x.fill(); });
    const plate = (lines, k, bg = '#0b5c3b') => key(k, (x, W, H) => { x.fillStyle = bg; x.beginPath(); x.roundRect(0, 0, W, H, H * .06); x.fill(); x.strokeStyle = '#fff'; x.lineWidth = H * .02; x.beginPath(); x.roundRect(H * .03, H * .03, W - H * .06, H - H * .06, H * .05); x.stroke(); x.fillStyle = '#fff'; x.textBaseline = 'middle'; lines.forEach(([t, d], q) => { const y = H * ((q + .5) / lines.length * .84 + .08), s = Math.min(H * .62 / lines.length, H * .34); F(x, s, 600); x.textAlign = d ? 'left' : 'center'; x.fillText(t, d ? W * .06 : W / 2, y, W * (d ? .68 : .9)); if (d) { x.textAlign = 'right'; x.fillText(d, W * .94, y); } }); });
    const heading = i => Math.atan2(w.dir[this.pt(i)].x, w.dir[this.pt(i)].z), swing = (i, s, n) => { const d = heading(i + s * n) - heading(i); return Math.atan2(Math.sin(d), Math.cos(d)) * 1; };
    for (const s of [1, -1]) for (let i = Math.ceil(a / 8) * 8; i < b; i += 8) { if (w.kind[this.pt(i)]) continue; const lat = s * (r.half + 2.5), clear = !(r.k === 0 && w.pads.some(p => Math.abs(w.apart(this.pt(i), p.at)) < 26 && p.side === s)) && !w.joins.some(j => Math.hypot(j.x - w.pts[this.pt(i)].x, j.z - w.pts[this.pt(i)].z) < 22); if (!clear) continue;
      const n = r.loop ? 26 : 14, on = swing(i + s * 14, s, n), was = swing(i + s * 6, s, n), need = r.loop ? .8 : .75; if (Math.abs(on) > need && Math.abs(was) <= need && i % 16 === 0) { show(bend(on < 0 ? 1 : -1, Math.abs(on) > 1.5), 1.25, 1.25, ...place(i, s, Math.abs(lat), 2.35, 1.25, 1.25, s), 2.35, s < 0); post(...place(i, s, Math.abs(lat), 2.35, 1.25, 1.25, s), 1.8); }
      if (!r.loop) { const t = swing(i - s * 3, s, 8); if (Math.abs(t) > 1.05 && i % 8 === 0) { const o = -Math.sign(-t) * (r.half + 1.7); show(key('chev' + Math.sign(t) + 1, (x, W, H) => { x.fillStyle = '#f4b712'; x.fillRect(0, 0, W, H); x.fillStyle = '#111'; const f = t < 0 ? v => v : v => W - v; x.beginPath(); x.moveTo(f(W * .15), 0); x.lineTo(f(W * .5), 0); x.lineTo(f(W * .92), H / 2); x.lineTo(f(W * .5), H); x.lineTo(f(W * .15), H); x.lineTo(f(W * .55), H / 2); x.fill(); }), .7, .9, i, t < 0 ? -Math.abs(o) * s : Math.abs(o) * s, 1.45, s < 0, 256); } } }
    w.tunnels.forEach((t, k) => { if (w.of[t.from] !== r.k) return; for (const s of [1, -1]) { const i = s > 0 ? t.from - 26 : t.to + 26; if (i < a || i >= b || w.kind[this.pt(i)]) continue; show(plate([[NAMES[k % NAMES.length] + ' Tunnel'], [`${Math.round((t.to - t.from) * 3 / 1609 * 5280 / 10) * 10} ft`]], 'tun' + k), 2.9, 1.3, ...place(i, s, r.half + 3.3, 2.6, 2.9, 1.3, s), 2.6, s < 0); post(...place(i, s, r.half + 3.3, 2.6, 2.9, 1.3, s), 2, 1.1); } });
    for (const j of w.joins) if (j.on === r.k) for (const s of [1, -1]) { const i = j.point - s * 34; if (i < a || i >= b || w.kind[this.pt(i)]) continue; const turn = j.side * s > 0 ? '→' : '←', to = j.road === 1 ? 'Eagle Pass Rd' : j.road === 2 ? 'Switchback Rd' : 'Ridge Connector'; show(plate([[`${turn} ${to}`], [j.on ? '↑ Summit' : s > 0 ? '↑ Canyon Loop W' : '↑ Canyon Loop E']], 'to' + j.road + j.end + s), 4.2, 1.7, ...place(i, s, r.half + 4.1, 3, 4.2, 1.7, s), 3, s < 0, 1024); post(...place(i, s, r.half + 4.1, 3, 4.2, 1.7, s), 2.2, 1.5); }
    for (const j of w.joins) if (j.road === r.k) { const i = j.tip + j.way * 5; if (i >= a && i < b) { const s = -j.way; show(key('stop', (x, W) => { const e = W / 2; x.beginPath(); for (let k = 0; k < 8; k++) x.lineTo(e + Math.cos((k + .5) * Math.PI / 4) * e, e + Math.sin((k + .5) * Math.PI / 4) * e); x.fillStyle = '#fff'; x.fill(); x.beginPath(); for (let k = 0; k < 8; k++) x.lineTo(e + Math.cos((k + .5) * Math.PI / 4) * e * .94, e + Math.sin((k + .5) * Math.PI / 4) * e * .94); x.fillStyle = '#b3121a'; x.fill(); x.fillStyle = '#fff'; x.textAlign = 'center'; x.textBaseline = 'middle'; F(x, W * .34); x.fillText('STOP', e, e * 1.04); }), .95, .95, i, s * (r.half + 2.9), 2.4, s < 0); post(i, s * (r.half + 2.9), 2); } }
  }

  // Sets the land builder to work, and lays the sea.
  far() {
    this.asked = new Map(); this.tiles = new Map(); this.id = 0; this.busy = 0; const w = this.world, dig = this.dig = new Digger(), { land } = Gorge.extra;
    dig.onmessage = ({ data }) => { const f = this.asked.get(data.id); this.asked.delete(data.id); f?.(data); }; dig.postMessage({ land });
    const g = this.net = (() => { const n = 65, I = [], V = n * n, q = (a, b, c, d) => I.push(a, c, b, b, c, d); for (let j = 0; j < 64; j++) for (let i = 0; i < 64; i++) q(j * n + i, j * n + i + 1, (j + 1) * n + i, (j + 1) * n + i + 1); for (let i = 0; i < 64; i++) { q(V + i, V + i + 1, i, i + 1); q(64 * n + i, 64 * n + i + 1, V + n + i, V + n + i + 1); q(V + 2 * n + i, i * n, V + 2 * n + i + 1, (i + 1) * n); q(i * n + 64, V + 3 * n + i, (i + 1) * n + 64, V + 3 * n + i + 1); } return new T.BufferAttribute(new Uint16Array(I), 1); })();
    this.ask({ do: 'maps' }, d => { const t = (a, n, near) => { const x = new T.DataTexture(a, n, n); x.magFilter = T.LinearFilter; x.minFilter = T.LinearMipmapLinearFilter; x.generateMipmaps = true; x.anisotropy = 8; x.needsUpdate = true; return x; }; this.faceT.value = t(d.face, d.n); this.growT.value = t(d.grow, d.m); this.mapped = true; });
    this.ask({ do: 'rim' }, d => { const g = new T.BufferGeometry(); g.setAttribute('position', new T.BufferAttribute(d.P, 3)); g.setAttribute('mask', new T.BufferAttribute(d.M, 3)); g.setIndex(new T.BufferAttribute(d.I, 1)); g.computeVertexNormals(); this.scene.add(new T.Mesh(g, this.farLand)); });
    this.roots = []; for (let j = 0; j < 3; j++) for (let i = 0; i < 3; i++) this.roots.push(this.node(i * ROOT - SIZE / 2, j * ROOT - SIZE / 2, ROOT)); this.onRoad = new Set(); for (const p of w.pts) for (let s = SMALL; s <= ROOT; s *= 2) for (const [a, b] of [[-1, -1], [1, -1], [-1, 1], [1, 1]]) this.onRoad.add(s + ':' + Math.floor((p.x + a * 14 + SIZE / 2) / s) + ',' + Math.floor((p.z + b * 14 + SIZE / 2) / s));
    const low = new Uint8Array(512 * 512); for (let j = 0; j < 512; j++) for (let i = 0; i < 512; i++) low[j * 512 + i] = Math.max(0, Math.min(255, (w.raw((i + .5) * 24 - SIZE / 2, (j + .5) * 24 - SIZE / 2) + 40) * 5)); const deep = new T.DataTexture(low, 512, 512, T.RedFormat); deep.magFilter = deep.minFilter = T.LinearFilter; deep.needsUpdate = true;
    const sea = this.sea = new T.Mesh(new T.PlaneGeometry(90000, 90000, 1, 1).rotateX(-Math.PI / 2), patch(new T.MeshStandardMaterial({ color: 0xffffff, roughness: .12, envMap: this.env, envMapIntensity: 1 }), 'sea', [
      ['v', 'common', '@\nvarying vec3 vP;'], ['v', 'begin_vertex', '@\nvP = (modelMatrix * vec4(position, 1.)).xyz;'], ['f', 'common', '@\nvarying vec3 vP; uniform sampler2D deepT; vec3 swell(vec2 p, float t) { vec2 s = vec2(0.); float a = 1., f = .055; vec2 d = vec2(.8, .6); for (int i = 0; i < 9; i++) { float w = dot(p, d) * f + t * sqrt(9.8 * f) * .9 + 2.3 * gNoise(p * f * .21 + float(i) * 7.); float e = exp(sin(w) - 1.); s += d * e * cos(w) * a * f; f *= 1.63; a *= .66; d = mat2(-.61, .79, -.79, -.61) * d; } return vec3(s, 0.); }'],
      ['f', 'map_fragment', `float seen = length(vViewPosition); vec2 at = vP.xz / ${SIZE}. + .5; float inMap = step(max(abs(at.x - .5), abs(at.y - .5)), .5), depth = mix(40., 40. - texture2D(deepT, at).r * 51., inMap); vec3 water = mix(vec3(.02, .16, .17), vec3(.006, .034, .055), smoothstep(.5, 13., depth)); float line = depth + (gNoise(vP.xz * .06 + gTime * .05) - .5) * 1.2, wash = fract(line * .42 + gTime * .09), lace = gNoise(vP.xz * .9 + gTime * .1) * .6 + gNoise(vP.xz * 3.1) * .4;
        float foam = smoothstep(3.6, .2, depth) * smoothstep(.5, .95, wash) * smoothstep(.3, .62, lace) + smoothstep(.7, .0, line) * smoothstep(.25, .5, lace); vec3 wave = swell(vP.xz, gTime); foam += smoothstep(.62, .8, gNoise(vP.xz * vec2(.03, .05) + gTime * .04)) * smoothstep(.78, .86, lace) * .35 * smoothstep(700., 80., seen); foam = clamp(foam, 0., 1.) * smoothstep(1800., 300., seen); diffuseColor.rgb *= mix(water, vec3(.72, .76, .78), foam);`],
      ['f', 'roughnessmap_fragment', 'float roughnessFactor = mix(mix(.07, .24, smoothstep(100., 3000., seen)), .8, foam);'], ['f', 'normal_fragment_begin', 'vec3 normal = normalize((viewMatrix * vec4(normalize(vec3(-wave.x, 1.4 + .004 * seen, -wave.y)), 0.)).xyz); vec3 nonPerturbedNormal = normal;'], ['f', 'normal_fragment_maps', '']], { deepT: { value: deep } })); sea.frustumCulled = false; this.scene.add(sea);
    this.stretches = w.roads.flatMap(r => Array.from({ length: Math.ceil((r.loop ? r.n : r.n - 1) / RUN) }, (_, k) => { const a = r.from + k * RUN, b = Math.min(a + RUN, r.from + (r.loop ? r.n : r.n - 1)), p = w.pts[(a + b) >> 1 < r.from + r.n ? (a + b) >> 1 : r.from]; return { r, a, b, key: 'r' + a, x: p.x, z: p.z }; }));
    this.woods = new Map(); this.brush = new Map(); this.sunAt = new T.Vector3(9, 9, 9);
  }
  ask(what, then) { const id = ++this.id; this.asked.set(id, then); this.dig.postMessage({ id, ...what }); }

  node(x0, z0, size) { return { x0, z0, size, key: size + ':' + (x0 + SIZE / 2) / size + ',' + (z0 + SIZE / 2) / size, mesh: null, asked: false, kids: null, used: 0 }; }
  // Which pieces of land to show: fine ones near the eye and along the road, coarse ones far off. A piece is only swapped once all four finer ones are there.
  survey(eye) {
    this.want = []; const time = this.time_ = (this.time_ ?? 0) + 1, show = new Set();
    const visit = n => {
      n.used = time; if (!n.mesh) { this.want.push([n.size > 1000 ? 0 : 1, n]); return; } const dx = Math.max(0, Math.abs(eye.x - n.x0 - n.size / 2) - n.size / 2), dz = Math.max(0, Math.abs(eye.z - n.z0 - n.size / 2) - n.size / 2), dy = Math.max(0, n.lo - eye.y, eye.y - n.hi) * .7, d = Math.hypot(dx, dy, dz);
      if (n.size > (this.onRoad.has(n.key) ? SMALL : BIT) && d < n.size * (this.onRoad.has(n.key) ? n.size > 256 ? 2.4 : 1.8 : 1.35)) { const h = n.size / 2; n.kids ??= [[0, 0], [h, 0], [0, h], [h, h]].map(([a, b]) => this.node(n.x0 + a, n.z0 + b, h)); let all = true; for (const k of n.kids) { k.used = time; if (!k.mesh) { all = false; this.want.push([1 + d / n.size, k]); } } if (all) { n.kids.forEach(visit); return; } } show.add(n);
    };
    this.roots.forEach(visit); for (const n of this.tiles.values()) n.mesh.visible = show.has(n); this.want.sort((a, b) => a[0] - b[0]);
    if (this.tiles.size > 700) for (const n of [...this.tiles.values()].sort((a, b) => a.used - b.used).slice(0, this.tiles.size - 600)) if (n.used < time - 40 && n.size < ROOT) { this.root.remove(n.mesh); n.mesh.geometry.dispose(); n.mesh = null; this.tiles.delete(n.key); }
    return !this.want.length;
  }
  dug(n, d) {
    n.asked = false; const g = new T.BufferGeometry(); g.setAttribute('position', new T.BufferAttribute(d.pos, 3)); g.setAttribute('normal', new T.BufferAttribute(d.nor, 4, true)); if (d.holes.length) { const net = this.net.array, a = new net.constructor(net.length + d.more.length); a.set(net); a.set(d.more, net.length); for (const h of d.holes) a.fill(0, h * 6, h * 6 + 6); g.setIndex(new T.BufferAttribute(a, 1)); } else g.setIndex(this.net);
    n.lo = d.lo; n.hi = d.hi; g.boundingSphere = new T.Sphere(new T.Vector3(0, (d.lo + d.hi) / 2, 0), Math.hypot(n.size * .708, (d.hi - d.lo) / 2 + n.size / 32)); const m = n.mesh = new T.Mesh(g, this.ground_); m.position.set(n.x0 + n.size / 2, 0, n.z0 + n.size / 2); m.castShadow = m.receiveShadow = true; m.visible = false; m.matrixAutoUpdate = false; m.updateMatrix(); this.root.add(still(m)); this.tiles.set(n.key, n); this.stale = true;
  }

  // Trees and bushes of one square, 256 m a side.
  grow(cell, list) {
    const group = new T.Group(), o = new T.Vector3(cell.x0 + GROVE / 2, 0, cell.z0 + GROVE / 2), by = this.trees.map(() => []), names = ['fir0', 'fir1', 'young0', 'small0', 'bush0'].map(n => this.trees.findIndex(t => t.name === n)), q = new T.Quaternion(); group.position.copy(o); group.userData = { own: [], lods: [], cell };
    for (let i = 0; i < list.length; i += 6) { const s = list[i + 5], k = list[i]; by[names[k]].push(new T.Matrix4().compose(new T.Vector3(list[i + 1] - o.x, list[i + 2], list[i + 3] - o.z), q.setFromAxisAngle(UP, list[i + 4]), new T.Vector3(s, k === 4 ? s * .8 : s, s))); }
    this.trees.forEach((t, k) => { if (!by[k].length) return; const near = new T.InstancedMesh(t.near, t.matNear, by[k].length), far = new T.InstancedMesh(t.far, t.matFar, by[k].length); by[k].forEach((m, i) => near.setMatrixAt(i, m)); far.instanceMatrix = near.instanceMatrix; near.computeBoundingSphere(); far.boundingSphere = near.boundingSphere; near.castShadow = this.shadows; near.userData.tree = near.receiveShadow = true; group.add(near, far); group.userData.lods.push([near, far, k]); }); return group;
  }

  // How a square's small things split up: those big enough to notice from far off, and the rest.
  sorted(list) { const large = [], small = []; for (let i = 0; i < list.length; i += 6) (reach(list[i], list[i + 5]) > 130 ? large : small).push(...list.subarray(i, i + 6)); return { list: true, large: Float32Array.from(large), small: Float32Array.from(small) }; }

  // Small plants and stones around the car, gathered anew every few metres.
  scatter(pos) {
    const names = ['shrub0', 'shrub1', 'shrub2', 'shrub3', 'shrub4', 'shrub5', 'tuft0', 'tuft1', 'tuft2', 'stone0', 'stone1', 'stone2', 'snag', 'stone0~far', 'stone1~far', 'stone2~far', ...[1200, 420].flatMap(n => [0, 1, 2, 3, 4, 5].map(k => `shrub${k}~${n}`)), 'crag0', 'crag1', 'crag0~far', 'crag1~far'], max = [90, 90, 120, 120, 160, 120, 2600, 2600, 2600, 200, 200, 200, 80, 1400, 1400, 1400, 400, 400, 500, 500, 700, 500, 700, 700, 900, 900, 1300, 900, 90, 90, 700, 700];
    for (const n of names.slice(16, 28)) this.propParts[n] ??= this.propParts[n.split('~')[0]].map(([g, mat]) => [thin(g, +n.split('~')[1]), mat]);
    // Only what is close enough for its shadow to show casts one, and only what is far off counts for the reflections in a car.
    this.bits ??= names.map((n, k) => { let first; return this.propParts[n].map(([geo, mat]) => { const m = new T.InstancedMesh(geo, this.mats[mat], max[k]); if (first) m.instanceMatrix = first; else first = m.instanceMatrix; m.frustumCulled = false; m.castShadow = k < 6 || k > 8 && k < 13 || k > 15 && k < 22 || k > 27; m.receiveShadow = true; m.count = 0; this.scene.add(m); if (k < 13) this.fine.push(m); return m; }); });
    const o = [Math.round(pos.x), 0, Math.round(pos.z)], count = names.map(() => 0), M = new T.Matrix4(), q = new T.Quaternion(), p = new T.Vector3(), s = new T.Vector3(), e = new T.Euler(), tilt = new T.Euler(0, 0, 0, 'YXZ'), tint = new T.Color();
    const cells = [...this.brush.values()].filter(c => c.list).map(c => [Math.hypot(c.x0 + BIT / 2 - pos.x, c.z0 + BIT / 2 - pos.z), c]).sort((a, b) => a[0] - b[0]);
    for (const [off, c] of cells) for (const list of off < 180 ? [c.large, c.small] : [c.large]) for (let i = 0; i < list.length; i += 6) { let k = list[i]; const x = list[i + 1], z = list[i + 3], d = Math.hypot(x - pos.x, z - pos.z), r = reach(k, list[i + 5]); if (d > r) continue;
      if (k > 27) { // a rock face: see grove() in digger.js for how its lean and colour are packed
        if (d > 62 || count[k] >= max[k]) k += 2; if (count[k] >= max[k]) continue; const back = Math.floor(list[i + 4] / 7), red = Math.floor(list[i + 5] / 8) / 15, b = list[i + 5] % 8 * Math.min(1, (r - d) / (r * .12)), own = list[i + 4] * 13.7 % 1; tilt.set(.45 - back / 40, list[i + 4] % 7, 0); M.compose(p.set(x - o[0], list[i + 2], z - o[2]), q.setFromEuler(tilt), s.set(b, b, b)); const m = this.bits[k][0]; M.toArray(m.instanceMatrix.array, count[k] * 16); m.setColorAt(count[k]++, tint.setRGB(1.12 + .16 * own + .12 * red, 1.03 + .15 * own - .22 * red, .94 + .15 * own - .34 * red)); m.instanceColor.needsUpdate = true; continue; }
      if (k > 8 && k < 12 && d > 60) k += 4; else if (k < 6 && (d > 26 || count[k] >= max[k])) k += d < 85 && count[k + 16] < max[k + 16] ? 16 : 22; if (count[k] >= max[k]) continue; const a = list[i + 4], b = list[i + 5] * Math.min(1, (r - d) / (r * .18)); if (k === 12) e.set(0, a, 1.45 + Math.sin(a * 9) * .12); else if (k > 8 && k < 16) e.set(Math.sin(a * 7) * .25, a, Math.cos(a * 5) * .25); else e.set(0, a, 0); M.compose(p.set(x - o[0], list[i + 2], z - o[2]), q.setFromEuler(e), s.set(b, b * (k > 8 && k < 16 && k !== 12 ? .8 + .3 * Math.sin(a * 3) : 1), b)); M.toArray(this.bits[k][0].instanceMatrix.array, count[k]++ * 16); }
    this.bits.forEach((l, k) => { for (const m of l) { m.position.set(...o); m.count = count[k]; m.visible = count[k] > 0; } l[0].instanceMatrix.needsUpdate = true; }); return count;
  }

  update(pos, budget = 2) {
    const w = this.world; this.eye.value.copy(pos); this.near.value.copy(pos); const moved = Math.hypot(pos.x - (this.sx ?? 1e9), pos.z - (this.sz ?? 1e9)), night = G.gAir.value.w; this.shine(pos, night); for (const [k, v] of [['glow', .3 + .9 * night], ['letter', .25 + .75 * night], ['redletter', .25 + .75 * night], ['lit', .3 + .4 * night], ...['pink', 'cyan', 'blue', 'cool'].map(k => [k, .3 + .7 * night]), ...['goods', 'tiles', 'inwall', 'inwhite', 'indark'].map(k => [k, .55 + .3 * night])]) this.mats['gas:' + k].emissiveIntensity = v; for (const m of this.signsLit ?? []) m.emissiveIntensity = .06 + .6 * night;
    const sun = G.gSun.value; if (this.mapped && !this.shading && Math.hypot(sun.x - this.sunAt.x, sun.y - this.sunAt.y, sun.z - this.sunAt.z) > .004) { this.shading = true; this.sunAt.set(sun.x, sun.y, sun.z); this.ask({ do: 'shade', sun: [sun.x, sun.y, sun.z] }, d => { const t = new T.DataTexture(d.ridge, d.n, d.n, T.RedFormat, T.FloatType); t.magFilter = t.minFilter = T.LinearFilter; t.needsUpdate = true; G.gRidgeT.value.dispose(); G.gRidgeT.value = t; this.shading = false; }); }
    if (moved > 5 || this.stale || !this.want) {
      const quick = moved < 60 && moved > .1 ? 260 / moved : 0, ax = pos.x + (pos.x - this.sx || 0) * quick, az = pos.z + (pos.z - this.sz || 0) * quick; if (moved > 5) { this.ax = ax; this.az = az; } // what lies ahead of the car comes first
      this.stale = false; this.sx = pos.x; this.sz = pos.z; this.still = this.survey(pos);
      for (const [cells, size, reach, fine] of [[this.woods, GROVE, WOODS, false], [this.brush, BIT, FINE, true]]) { const a = Math.floor(pos.x / size), b = Math.floor(pos.z / size), n = Math.ceil(reach / size), list = cells.want = []; for (let j = -n; j <= n; j++) for (let i = -n; i <= n; i++) { const key = (fine ? 'f' : 'g') + (a + i) + ',' + (b + j), x0 = (a + i) * size, z0 = (b + j) * size, d = Math.hypot(x0 + size / 2 - pos.x, z0 + size / 2 - pos.z); if (d < reach + size * .5 && !cells.has(key) && Math.abs(x0 + size / 2) < SIZE / 2 - 60 && Math.abs(z0 + size / 2) < SIZE / 2 - 60) list.push({ d: fine && d < 100 ? d : 100 + Math.min(d, Math.hypot(x0 + size / 2 - this.ax, z0 + size / 2 - this.az)), key, x0, z0, size, fine }); } list.sort((p, q) => p.d - q.d);
        for (const [k, c] of cells) if (Math.hypot(c.x0 + size / 2 - pos.x, c.z0 + size / 2 - pos.z) > reach + size * 1.6) { cells.delete(k); const g = this.chunks.get(k); if (g) { this.root.remove(g); g.traverse(o => { if (o.isInstancedMesh) o.dispose(); }); this.chunks.delete(k); } } }
      for (const [k, g] of this.chunks) { if (g.userData.cell) { const c = g.userData.cell, d = Math.hypot(c.x0 + GROVE / 2 - pos.x, c.z0 + GROVE / 2 - pos.z) < 420; for (const [near, far] of g.userData.lods) { near.visible = d; far.visible = !d; } } else { const s = g.userData.s; if (Math.hypot(s.x - pos.x, s.z - pos.z) > SEEN + 300) { this.root.remove(g); g.traverse(o => { if (o.isInstancedMesh) o.dispose(); }); g.userData.own.forEach(x => x.dispose()); this.chunks.delete(k); } } }
      this.missing = this.stretches.filter(s => !this.chunks.has(s.key) && Math.hypot(s.x - pos.x, s.z - pos.z) < SEEN).sort((a, b) => Math.hypot(a.x - pos.x, a.z - pos.z) - Math.hypot(b.x - pos.x, b.z - pos.z));
    }
    if (this.grass && (moved > 5 || this.lawnOf !== this.grass.thick)) { this.lawnOf = this.grass.thick; this.lawn = this.grass.want(pos); this.litter.thick = this.grass.thick; this.fallen = this.litter.want(pos); } this.grass?.update(pos); this.litter?.update(pos);
    // Four orders at a time, so the nearest always comes next.
    while (this.busy < 4) {
      const fallen = this.fallen?.[0]; if (fallen && (fallen.d < 30 || !this.lawn?.length)) { this.fallen.shift(); this.litter.plots.set(fallen.key, fallen); this.busy++; this.ask({ do: 'litter', x0: fallen.x0, z0: fallen.z0, size: PLOT, count: 1900 }, d => { this.busy--; this.litter.lay(fallen, d); }); continue; }
      const lawn = this.lawn?.[0]; if (lawn && (lawn.d < 40 || !this.want.length || this.id % 2)) { this.lawn.shift(); this.grass.plots.set(lawn.key, lawn); this.busy++; this.ask({ do: 'grass', x0: lawn.x0, z0: lawn.z0, size: PLOT, count: 2000 }, d => { this.busy--; this.grass.lay(lawn, d); }); continue; }
      const brush = this.brush.want, woods = this.woods.want, t = this.want.find(a => !a[1].asked); let job = null;
      if (t && (t[0] < 1.6 || !brush.length && !woods.length || this.id % 3)) { const n = t[1]; n.asked = true; job = [{ do: 'piece', x0: n.x0, z0: n.z0, size: n.size }, d => this.dug(n, d)]; }
      else if (brush.length || woods.length) { const fine = brush.length > 0 && (brush[0].d < 100 || !woods.length || this.id % 2 === 0), c = (fine ? brush : woods).shift(); (fine ? this.brush : this.woods).set(c.key, c); job = [{ do: 'grove', x0: c.x0, z0: c.z0, size: c.size, fine }, d => { if (fine) { Object.assign(c, this.sorted(d.list)); if (Math.hypot(c.x0 + BIT / 2 - this.sx, c.z0 + BIT / 2 - this.sz) < 130) this.strewn = null; } else if (this.woods.has(c.key)) { const g = this.grow(c, d.list); this.chunks.set(c.key, g); this.root.add(still(g)); this.stale = true; } }]; }
      if (!job) break; this.busy++; this.ask(job[0], d => { this.busy--; job[1](d); });
    }
    if (!this.strewn || Math.hypot(this.strewn.x - pos.x, this.strewn.z - pos.z) > 7) { this.strewn = pos.clone(); this.scatter(pos); }
    this.plant(pos); const until = performance.now() + budget;
    do { if (!this.job) { const s = this.missing.shift(); if (!s) break; if (this.chunks.has(s.key)) continue; this.job = { s, steps: this.build(s) }; } const r = this.job.steps.next(); if (r.done) { r.value.userData.s = this.job.s; this.chunks.set(this.job.s.key, r.value); this.root.add(still(r.value)); this.job = null; } } while (performance.now() < until);
    return !this.job && !this.missing.length && !this.busy && this.still && !this.woods.want.length && !this.brush.want.length;
  }
}
// From how far off a small thing is worth drawing: grass close by, big bushes and boulders long before you reach them. It grows in over the last stretch, so nothing pops up.
const reach = (k, size) => k > 27 ? 400 : k < 6 ? Math.min(300, 70 + size * 60) : k < 9 ? 60 : k < 12 ? Math.min(400, 60 + size * 190) : 300;
// A lighter version of a bush: some of its twigs, each a little bigger, so that the whole keeps its shape and fullness.
function thin(g, want) {
  const ix = g.index.array, n = g.attributes.position.count, up = Int32Array.from({ length: n }, (_, i) => i), top = i => { while (up[i] !== i) i = up[i] = up[up[i]]; return i; }; for (let i = 0; i < ix.length; i += 3) { up[top(ix[i])] = top(ix[i + 1]); up[top(ix[i + 1])] = top(ix[i + 2]); }
  const parts = new Map(); for (let i = 0; i < ix.length; i += 3) { const k = top(ix[i]); parts.get(k)?.push(i) ?? parts.set(k, [i]); } const rnd = random(5), list = [...parts.values()].map(p => [rnd(), p]).sort((a, b) => a[0] - b[0]), keep = []; let sum = 0; for (const [, p] of list) { if (sum + p.length > want * 1.15 && sum) continue; keep.push(p); sum += p.length; if (sum >= want) break; }
  const grow = Math.min(2, Math.sqrt(ix.length / 3 / sum)), pos = g.attributes.position.clone(), out = []; for (const p of keep) { const own = new Set(), c = [0, 0, 0]; for (const i of p) for (let a = 0; a < 3; a++) { own.add(ix[i + a]); out.push(ix[i + a]); } for (const v of own) { c[0] += pos.getX(v); c[1] += pos.getY(v); c[2] += pos.getZ(v); } c.forEach((_, a) => { c[a] /= own.size; }); for (const v of own) pos.setXYZ(v, c[0] + (pos.getX(v) - c[0]) * grow, Math.max(0, c[1] + (pos.getY(v) - c[1]) * grow), c[2] + (pos.getZ(v) - c[2]) * grow); }
  const t = new T.BufferGeometry(); for (const k in g.attributes) t.setAttribute(k, k === 'position' ? pos : g.attributes[k]); t.setIndex(out); return t;
}
const UP = new T.Vector3(0, 1, 0), ORIGIN = { x: 0, y: 0, z: 0 };
const NAMES = ['Coyote', 'Red Rock', 'Lookout', 'Bridgewater', 'Eagle', 'Miners', 'Stonegate', 'Thunder', 'Juniper', 'Copper', 'Mission', 'Saddleback', 'Condor', 'Granite', 'Whitewater', 'Serpent', 'Sunset', 'Pioneer'];
