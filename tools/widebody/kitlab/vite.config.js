// A small server for the lab page only: it serves the repository as it is and never reloads the page while others edit files.
import { fileURLToPath } from 'node:url'; import { tmpdir } from 'node:os';
export default { root: fileURLToPath(new URL('../../../', import.meta.url)), cacheDir: (process.env.KITLAB_WORK ?? tmpdir() + '/kitlab') + '/vite', assetsInclude: ['**/*.bin'], optimizeDeps: { include: ['three'], entries: ['tools/widebody/kitlab/lab.html'] }, server: { hmr: false, watch: null, fs: { strict: false } } };
