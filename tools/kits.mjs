// Puts the finished body kits into the game: `npm run kits`. For every kit in src/kits/list.js it copies what tools/widebody/<id> has built (kit/<id>.bin, kit/<id>-far.bin and kit.js with its materials, or the one all kits from tools/widebody/kitlab share) to src/kits.
// The game goes by nothing but the format of the files, so newer ones with other shapes need no other change. test/outfit.test.js fails when the two have drifted apart.
import { copyFileSync, existsSync, readFileSync } from 'node:fs'; import { gunzipSync } from 'node:zlib'; import { fileURLToPath } from 'node:url'; import { KITS } from '../src/kits/list.js';
const root = fileURLToPath(new URL('..', import.meta.url));
export const files = id => [[`tools/widebody/${id}/kit/${id}.bin`, `src/kits/${id}.bin`], [`tools/widebody/${id}/kit/${id}-far.bin`, `src/kits/${id}-far.bin`], [existsSync(root + `tools/widebody/${id}/kit.js`) ? `tools/widebody/${id}/kit.js` : 'tools/widebody/kitlab/kit.js', `src/kits/${id}.js`]].map(l => l.map(f => root + f));
export function head(file) { const b = gunzipSync(readFileSync(file)); return JSON.parse(b.subarray(4, 4 + b.readUInt32LE(0)).toString()); }
if (process.argv[1] === fileURLToPath(import.meta.url)) for (const k of KITS) {
  for (const [from, to] of files(k.id)) { if (from.endsWith('.bin')) { const h = head(from); if (h.v !== 1 || h.id !== k.id || h.car !== k.car) throw new Error(`${from} is not the kit ${k.id} for the ${k.car}`); } copyFileSync(from, to); }
  const low = Math.min(...head(files(k.id)[0][0]).parts.map(p => p.lo[1])); console.log(`${k.name}: copied. Its lowest edge is ${(low * 1000).toFixed(0)} mm up; src/kits/list.js says ${k.nose * 1000}.`);
}
