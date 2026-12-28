// What a car needs (its model, its sounds) is fetched when that car is first wanted, instead of all cars being fetched before the game starts.
// Nothing here may assume that a download works: it can fail, and a newer version of the game can have taken an old file away.
const sleep = ms => new Promise(r => setTimeout(r, ms));
export const trouble = { tell: null }; // called whenever something could not be fetched

// Does `work` once for each name. Everyone who asks for the same name shares one answer: true, or false if it went wrong. That is forgotten again, so the next one to ask tries anew.
export function once(what, work) {
  const asked = new Map(); return id => {
    if (!asked.has(id)) asked.set(id, (async () => { try { await work(id); return true; } catch (e) { asked.delete(id); console.error(`Could not load the ${what} of ${id}`, e); trouble.tell?.(); return false; } })()); return asked.get(id);
  };
}
// Keeps asking, less and less often, until it works (true) or nobody wants it any more (false).
export async function until(ask, wanted = () => true, wait = 5e3) { for (; wanted(); wait = Math.min(60e3, wait * 2)) { if (await ask()) return true; await sleep(wait); } return false; }

// Fetches files the player may want later, one at a time and behind everything else, so that they come out of the browser's own store when the time comes.
// They are not opened here: that would take memory, and time from the picture. `spare` waits for a quiet moment.
const spare = () => new Promise(r => globalThis.requestIdleCallback ? requestIdleCallback(() => r(), { timeout: 400 }) : setTimeout(r, 200));
export async function ahead(files, { get = fetch, pause = spare, wait } = {}) {
  let n = 0; for (const from of files) { if (from.startsWith('data:')) continue; await pause(); if (await until(async () => { try { const r = await get(from, { priority: 'low' }); if (!r.ok) throw new Error(r.status); await r.arrayBuffer(); return true; } catch { trouble.tell?.(); return false; } }, () => true, wait)) n++; } return n;
}
