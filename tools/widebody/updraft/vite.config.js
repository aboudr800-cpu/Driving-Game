// A small server for the lab page only: it serves the repository as it is and never reloads the page while others edit files. /rims/ are the rim lab's own files.
import { fileURLToPath } from 'node:url';
const RIMS = process.env.LAB_RIMS ?? '/tmp/claude-0/s/958587818758/scratchpad/old/public/rims/';
const rims = { name: 'lab-rims', configureServer(s) { s.middlewares.use((q, _, next) => { if (q.url.startsWith('/rims/')) q.url = '/@fs' + RIMS + q.url.slice(6); next(); }); } };
export default { root: fileURLToPath(new URL('../../../', import.meta.url)), cacheDir: process.env.LAB_CACHE ?? '/tmp/claude-0/s/958587818758/scratchpad/w/updraft/build/vite', assetsInclude: ['**/*.bin'], plugins: [rims], optimizeDeps: { include: ['three'], entries: ['tools/widebody/updraft/lab.html'] }, server: { hmr: false, watch: null, fs: { strict: false } } };
