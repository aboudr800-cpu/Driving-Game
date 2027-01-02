// What lies in a folder, as short sums, for build.mjs: has it come out different? A file whose size and date are as they were is not read again.
import fs from 'node:fs';
import path from 'node:path';
import { createHash } from 'node:crypto';
export function prints(base) {
  const kept = path.join(base, 'Import/prints.json'), sha = t => createHash('sha256').update(t).digest('hex').slice(0, 20); let was = {}; try { was = JSON.parse(fs.readFileSync(kept, 'utf8')); } catch { /* the first time */ }
  const list = f => { const p = path.join(base, f); if (!fs.existsSync(p)) return []; return fs.statSync(p).isFile() ? [f] : fs.readdirSync(p, { recursive: true, withFileTypes: true }).filter(e => e.isFile()).map(e => path.relative(base, path.join(e.parentPath, e.name)).replaceAll('\\', '/')).filter(n => !/\/(__pycache__|node_modules)\//.test(n)).sort(); };
  const sum = f => { const s = fs.statSync(path.join(base, f)), w = was[f]; if (w && w[0] === s.size && w[1] === s.mtimeMs) return w[2]; const h = sha(fs.readFileSync(path.join(base, f))); was[f] = [s.size, s.mtimeMs, h]; return h; };
  return {
    of(places, each) { const o = {}; for (const p of each ? each.map(c => `${places[0]}/${c}`) : places) o[each ? p.slice(places[0].length + 1) : p] = sha(list(p).map(f => f + sum(f)).join('\n')); return o; },
    look: places => new Map(places.flatMap(list).map(f => [f, [sum(f), fs.statSync(path.join(base, f)).mtime]])),
    calm(before) { let same = 0, other = 0; for (const [f, [h, t]] of before) { const p = path.join(base, f); if (!fs.existsSync(p) || sum(f) !== h) { other++; continue; } same++; if (fs.statSync(p).mtimeMs !== t.getTime()) { fs.utimesSync(p, t, t); was[f] = [fs.statSync(p).size, fs.statSync(p).mtimeMs, h]; } } return { same, other }; },
    keep() { fs.mkdirSync(path.dirname(kept), { recursive: true }); fs.writeFileSync(kept + '.tmp', JSON.stringify(was)); fs.renameSync(kept + '.tmp', kept); } };
}
