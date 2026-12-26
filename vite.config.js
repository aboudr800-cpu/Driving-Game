import { defineConfig } from 'vite';
import { viteSingleFile } from 'vite-plugin-singlefile';

// `npm run build:one`: one self-contained HTML file in dist, so it can be opened or hosted anywhere.
// `npm run build` (or build:web): a website in dist-web, with the big model files on their own so that browsers can keep them.
const apart = { name: 'big-files-apart', enforce: 'pre', transform: (code, id) => /\/src\/\w+\.js$/.test(id) && code.includes('.bin') ? code.replace(/\.bin\?inline/g, '.bin?url').replace(/(\*\.bin', \{ query: )'\?inline'/g, "$1'?url'") : null };
// The sounds too, a file for each car: Cloudflare takes none over 25 MiB.
const sounds = id => { const m = id.match(/\/src\/(engines|pops|ambience)\/(?:(\w+)\/)?[^/]+\.(wav|mp3)/); return m ? 'sound-' + (m[2] ?? m[1]) : undefined; };
export default defineConfig(({ mode }) => {
  const web = mode === 'web';
  return { base: './', plugins: [web ? apart : viteSingleFile()], assetsInclude: ['**/*.bin'], build: { target: 'es2022', outDir: web ? 'dist-web' : 'dist', ...(web ? { assetsInlineLimit: 0, chunkSizeWarningLimit: 6000, rollupOptions: { output: { manualChunks: sounds } } } : {}) } };
});
