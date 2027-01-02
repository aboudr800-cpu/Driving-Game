// What has to be prepared again for a new version? For release.mjs --quick. Preparing ("cooking") maps, cars and people takes most of the time of a build, and most updates change only code.
//   skip: the content as it was prepared last time still fits: only compile and pack.   some: content changed: Unreal prepares what is new and what hangs on it.   full: all of it, whenever there is doubt.
// Tested by quick_test.mjs with made-up projects; how Unreal takes it can only be seen at home.
import fs from 'node:fs';
import path from 'node:path';
import { createHash } from 'node:crypto';

const hash = t => createHash('sha256').update(t).digest('hex').slice(0, 24);
function files(dir, keep = () => true) { if (!fs.existsSync(dir)) return []; return fs.readdirSync(dir, { recursive: true, withFileTypes: true }).filter(e => e.isFile()).map(e => path.join(e.parentPath, e.name)).filter(keep).sort(); }

// What code says about things that are saved inside maps and models. A finished game stores them without names, so if a field comes or goes, everything prepared before is read wrongly: garbage or a crash.
export function saved(text) {
  const plain = text.replace(/\/\*[\s\S]*?\*\/|\/\/[^\n]*/g, ' '), out = [];
  for (const m of plain.matchAll(/\b(UPROPERTY|UCLASS|USTRUCT|UENUM|UINTERFACE)\s*\(/g)) {
    let i = m.index + m[0].length, deep = 1; while (i < plain.length && deep) { if (plain[i] === '(') deep++; if (plain[i] === ')') deep--; i++; }
    let j = i; const all = m[1] === 'UENUM'; while (j < plain.length && !(all ? plain[j] === '}' : plain[j] === ';' || (m[1] !== 'UPROPERTY' && plain[j] === '{'))) j++; out.push(plain.slice(m.index, j).replace(/\s+/g, ' '));
  }
  if (/\bSerialize\s*\(\s*FArchive/.test(plain)) out.push(plain.replace(/\s+/g, ' ')); // writes itself down in its own way: any change counts
  return out.join('\n');
}

export function look(root, engine) {
  const at = path.join(root, 'unreal'), rel = f => path.relative(at, f).replaceAll('\\', '/'), whole = l => hash(l.map(f => rel(f) + hash(fs.readFileSync(f))).join('\n')), built = path.join(engine ?? '', 'Engine/Build/Build.version');
  const source = [...files(path.join(at, 'Source'), f => /\.(h|cpp|inc|cs)$/.test(f)), ...files(path.join(at, 'Plugins'), f => /\.(h|cpp|inc|cs)$/.test(f))];
  return {
    settings: hash(files(path.join(at, 'Config'), f => f.endsWith('.ini')).map(f => rel(f) + fs.readFileSync(f, 'utf8').replace(/\r/g, '').replace(/^(SecurityToken|ProjectVersion)=.*$/gm, '')).join('\n') + fs.readFileSync(path.join(at, 'ForARide.uproject'))),
    engine: hash(String(engine) + (fs.existsSync(built) ? fs.readFileSync(built) : '')), shaders: whole([...files(path.join(at, 'Shaders')), ...files(path.join(at, 'Plugins'), f => /\.(usf|ush|uplugin)$/.test(f))]), modules: whole(source.filter(f => f.endsWith('.cs'))),
    saved: hash(source.map(f => [rel(f), saved(fs.readFileSync(f, 'utf8'))]).filter(p => p[1]).map(p => p.join(' ')).join('\n')),
    content: hash([...files(path.join(at, 'Content')), ...files(path.join(at, 'Plugins'), f => /\.(uasset|umap|uexp|ubulk)$/.test(f))].map(f => { const s = fs.statSync(f); return `${rel(f)} ${s.size} ${Math.round(s.mtimeMs)}`; }).join('\n')),
  };
}
const WHY = { settings: 'the settings (unreal/Config, ForARide.uproject) changed', engine: 'it is another Unreal', shaders: 'shaders changed', modules: 'the parts the game is linked from changed', saved: 'the code changed what is saved inside maps and models' };

// was: what look() said when everything was last prepared, or nothing; there: is that content still on the disk?
export function plan(was, now, there) {
  if (!was || !there) return { how: 'full', why: 'there is no earlier build to go on from' }; for (const k in WHY) if (was[k] !== now[k]) return { how: 'full', why: WHY[k] };
  return was.content === now.content ? { how: 'skip', why: 'only code or data changed' } : { how: 'some', why: 'maps, models or materials changed' };
}
export const FLAGS = { full: '-cook -CookAll', some: '-cook -CookAll -cookincremental', skip: '-skipcook -nocompileeditor' }; // a word Unreal does not know is passed over, and then it is a full one: slow, never wrong
export const cooked = root => { const d = path.join(root, 'unreal/Saved/Cooked/Windows'); return fs.existsSync(d) && fs.readdirSync(d).length > 0; };
