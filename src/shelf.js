// What the Garage has on the shelf: every rim, finish and tire with its picture. It is fetched the first time a page of the Garage needs it (garagePage.js), and the game in one single file goes without (vite.config.js).
export { FINISHES, STYLES, finish } from './rimKit.js';
export { KINDS, LETTERS } from './tireKit.js';
const named = files => Object.fromEntries(Object.entries(files).map(([k, v]) => [k.split('/').pop().replace('.webp', ''), v]));
export const PICS = named(import.meta.glob(['./rims/thumbs/*.webp', './kits/*.webp', './interiors/sets/*.webp'], { query: '?url', import: 'default', eager: true }));
