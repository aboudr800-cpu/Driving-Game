// The workshop as a page of its own: `npx vite build --config tools/workshop/vite.config.js` makes a folder of plain files (WORKSHOP_OUT says where), `npx vite --config tools/workshop/vite.config.js` serves it while working on it.
// Models, rims and pictures stay files of their own next to the page, and are fetched when they are first wanted.
import { defineConfig } from 'vite';
import { existsSync, renameSync } from 'node:fs';
import { fileURLToPath } from 'node:url';

const out = process.env.WORKSHOP_OUT ?? '/tmp/claude-0/s/958587818758/scratchpad/w/site';
const root = fileURLToPath(new URL('../../', import.meta.url)), apart = { name: 'big-files-apart', enforce: 'pre', transform: (code, id) => /\/src\/\w+\.js$/.test(id.split('?')[0]) && /\.bin\b/.test(code) ? code.replace(/(import\.meta\.glob\([^()]*\.bin[^()]*)'\?inline'/g, "$1'?url'") : null };
const front = { name: 'front-page', closeBundle() { if (existsSync(out + '/workshop.html')) renameSync(out + '/workshop.html', out + '/index.html'); } }; // a folder opens at its index
export default defineConfig({ root, base: './', publicDir: false, assetsInclude: ['**/*.bin'], define: { __VERSION__: '""' }, plugins: [apart, front], build: { target: 'es2022', outDir: out, emptyOutDir: true, assetsInlineLimit: 0, chunkSizeWarningLimit: 3000, rollupOptions: { input: root + 'workshop.html' } } });
