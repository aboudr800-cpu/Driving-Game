// The changes to three.js's own shader pieces must find what they change, or they do nothing without a word.
import test from 'node:test';
import assert from 'node:assert/strict';
import * as T from 'three';
const was = T.ShaderChunk.lights_fragment_begin, { edit, reach, ridge } = await import('../src/chunks.js');

test('lamps that are out, or out of reach, are not worked out', () => {
  const now = reach(was), loop = now.slice(now.indexOf('PointLight pointLight;'), now.indexOf('SpotLight spotLight;')); assert.notEqual(now, was);
  assert.match(loop, /if \( pointLight\.color != vec3\( 0\.0 \) \) \{ getPointLightInfo\([^;]*\);[\s\S]*#endif[\s\S]*if \( directLight\.visible \) \{ RE_Direct\([^;]*\); \} \}\s*\}\s*#pragma unroll_loop_end/);
  assert.equal(now.split('RE_Direct( ').length, was.split('RE_Direct( ').length); assert.equal(now.slice(now.indexOf('SpotLight spotLight;')), was.slice(was.indexOf('SpotLight spotLight;'))); // the sun and all the rest are as they were
  const each = /#pragma unroll_loop_start\s+for\s*\(\s*int\s+i\s*=\s*(\d+)\s*;\s*i\s*<\s*(\d+)\s*;\s*i\s*\+\+\s*\)\s*{([\s\S]+?)}\s+#pragma unroll_loop_end/g, body = [...loop.replace('NUM_POINT_LIGHTS; i', '4; i').matchAll(each)][0][3]; // as three.js takes the loop apart
  assert.equal(body.split('{').length, body.split('}').length);
});

test('the shadow of the ridges still finds the sun, before and after the other change', () => {
  for (const chunk of [was, reach(was)]) { const now = ridge(chunk), at = now.indexOf('#ifdef RIDGE'); assert.ok(at > now.indexOf('getSunShadow(') && at < now.indexOf('RE_Direct(', now.indexOf('getSunShadow('))); assert.equal(now.split('gRidge(').length, 2); }
  assert.equal(T.ShaderChunk.lights_fragment_begin, ridge(reach(was)));
});

test('a change that finds nothing says so', () => { assert.throws(() => edit('abc', 'x', 'y', 'this'), /this finds nothing/); assert.throws(() => reach(was.replaceAll('pointLight', 'lamp'))); assert.throws(() => ridge(was.replaceAll('sunLightShadow', 'sunShade'))); });
