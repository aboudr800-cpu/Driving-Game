// Changes to three.js's own shader pieces. They go by the words in them, so a new version of three.js could make one miss without a word. Here a miss stops the game at once, and
// test/chunks.test.js says so before anyone plays it.
import * as T from 'three';

export function edit(text, from, to, what) { const out = text.replace(from, to); if (out === text) throw new Error(`three.js has changed: ${what} finds nothing to change`); return out; }

// The lamps of the tunnels and the small light in the cabin are always there, for a change in the number of lights means other shaders for everything. Mostly they are out, or too far off to reach this
// spot. Then their share is nothing, and it is not worked out: once for the paint and once more for the clear coat, for each of the lamps.
export const reach = chunk => edit(chunk, /getPointLightInfo\( pointLight, geometryPosition, directLight \);([\s\S]*?)(RE_Direct\( directLight, geometryPosition, geometryNormal, geometryViewDir, geometryClearcoatNormal, material, reflectedLight \);)/,
  'if ( pointLight.color != vec3( 0.0 ) ) { getPointLightInfo( pointLight, geometryPosition, directLight );$1if ( directLight.visible ) { $2 } }', 'the reach of a lamp');

// Mountains keep the sun out of canyons long after it has risen. Every surface asks how high the shadow of the ridges reaches where it stands (gRidge, in gorge.js).
export const ridge = chunk => edit(chunk, /(sunLightShadow = sunLightShadows[\s\S]*?;[\s\S]*?: 1\.0;)/, '$1\n#ifdef RIDGE\n\t\tdirectLight.color *= gRidge( cameraPosition - vViewPosition * mat3( viewMatrix ) );\n#endif\n', 'the shadow of the ridges');

T.ShaderChunk.lights_fragment_begin = ridge(reach(T.ShaderChunk.lights_fragment_begin));
