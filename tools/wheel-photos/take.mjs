// Takes a picture of every car's steering wheel for the wheel setup page: node tools/wheel-photos/take.mjs [car …]. Needs playwright; the pictures go to src/steering.
import { spawn } from 'node:child_process'; import { mkdirSync, writeFileSync } from 'node:fs'; import { createRequire } from 'node:module'; const { chromium } = createRequire(import.meta.url)('playwright');
const root = new URL('../..', import.meta.url).pathname, port = process.env.PORT ?? 5197, vite = spawn('npx', ['vite', '--port', port, '--strictPort'], { cwd: root, detached: true, stdio: 'ignore' }), BRIGHT = { nascar: 1.7, mclaren: 1.25 }; // two are plain black all over and need more light
await new Promise(r => setTimeout(r, 2500)); const b = await chromium.launch({ args: ['--use-angle=swiftshader', '--enable-unsafe-swiftshader', '--ignore-gpu-blocklist'] });
try {
  const p = await b.newPage({ viewport: { width: 800, height: 600 } }); p.on('pageerror', e => console.log(e.message)); await p.goto(`http://localhost:${port}/tools/wheel-photos/index.html`); await p.waitForFunction('window.ready', null, { timeout: 60000 }); mkdirSync(root + 'src/steering', { recursive: true });
  for (const id of process.argv.length > 2 ? process.argv.slice(2) : await p.evaluate('cars')) { const url = await p.evaluate(([id, bright]) => snap(id, 1000, bright), [id, BRIGHT[id] ?? 1]), data = Buffer.from(url.split(',')[1], 'base64'); writeFileSync(`${root}src/steering/${id}.webp`, data); console.log(id, Math.round(data.length / 1024) + ' KB'); }
} finally { await b.close(); process.kill(-vite.pid); }
