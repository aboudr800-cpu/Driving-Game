import { defineConfig } from 'vite';
import { changes } from './src/changes.js';
import { viteSingleFile } from 'vite-plugin-singlefile';

// `npm run build:one`: one self-contained HTML file in dist, so it can be opened or hosted anywhere. It comes without the rims, tires and body kits (__PARTS__), which would make it a sixth bigger: src/outfit.js then offers none.
// `npm run build` (or build:web): a website in dist-web, with the big model files on their own so that browsers can keep them. The sounds too, a file for each: Cloudflare takes none over 25 MiB, and only the car being driven needs its own.
const apart = { name: 'big-files-apart', enforce: 'pre', transform: (code, id) => /\/src\/\w+\.js$/.test(id) && /\.(bin|wav|mp3)\b/.test(code) ? code.replace(/\.(bin|wav|mp3)\?inline/g, '.$1?url').replace(/(import\.meta\.glob\([^()]*\.(?:bin|wav)[^()]*)'\?inline'/g, "$1'?url'") : null };
// The scenery every game needs starts to load together with the page, not only once the program runs. It gives way to the program itself.
const NEEDED = /^src\/scenery\/(?:(?:kit|traffic)\.bin|(?:road|trees|trees\/close)\/[^/]+\.(?:webp|bin))$/, early = { name: 'early-scenery', transformIndexHtml: { order: 'post', handler: (html, { bundle }) => Object.values(bundle ?? {}).filter(f => f.type === 'asset' && f.originalFileNames?.some(n => NEEDED.test(n))).map(f => ({ tag: 'link', attrs: { rel: 'preload', as: 'fetch', crossorigin: true, fetchpriority: 'low', href: './' + f.fileName }, injectTo: 'head' })) } };
// Each website build gets a mark of its own, in the game and in version.json beside it, so an open page can tell that a newer one is online.
const mark = Date.now().toString(36), version = { name: 'version-mark', generateBundle() { this.emitFile({ type: 'asset', fileName: 'version.json', source: JSON.stringify({ version: mark, changes }) }); } };
// The one-file game goes without rims, tires and body kits: whatever brings their files along is left empty there. Nothing asks for them, as src/outfit.js (PARTS_HERE) lets no car wear any.
const without = { name: 'without-parts', enforce: 'pre', load: id => /\/src\/(?:rimKit|tireKit|kits|shelf)\.js$/.test(id) ? 'export {};' : null };
export default defineConfig(({ mode, command }) => {
  const web = mode === 'web';
  return { base: './', define: { __VERSION__: JSON.stringify(web ? mark : ''), __PARTS__: JSON.stringify(web || command === 'serve') }, plugins: web ? [apart, early, version] : command === 'build' ? [without, viteSingleFile()] : [viteSingleFile()], assetsInclude: ['**/*.bin'], build: { target: 'es2022', outDir: web ? 'dist-web' : 'dist', ...(web ? { assetsInlineLimit: 0, chunkSizeWarningLimit: 6000 } : {}) } };
});
