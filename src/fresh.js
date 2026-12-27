// Tells the player when a newer version of the game is online. Every website build carries its own mark (vite.config.js), and leaves
// the same mark beside it in version.json: when the two differ, this page is an old one.
const FIRST = 8e3, EVERY = 60e3, READ = 'for-a-ride-read';
let read = null, played = false; try { read = localStorage.getItem(READ); played = !!localStorage.getItem('for-a-ride-settings'); } catch { /* storage may be blocked */ } // looked at before the game saves anything
// Every change the player has not had yet: `changes` lists the updates, newest first, and `seen` is the newest one this page already has.
export const missed = (changes, seen) => { const all = Array.isArray(changes) ? changes : [], i = all.findIndex(u => u.id === seen); return all.slice(0, i < 0 ? 1 : i).flatMap(u => u.items ?? []); };
// What to tell someone whose page has just loaded: everything since the update they last read about. Someone who played before this was kept gets the last few; someone new to the game, nothing.
export const brought = (changes, read, played) => read ? changes.some(u => u.id === read) ? missed(changes, read) : missed(changes, null) : played ? changes.slice(0, 3).flatMap(u => u.items) : [];
export class Fresh {
  constructor(own, seen, { ask, show, hide, again }) { Object.assign(this, { own, seen, ask, show, hide, again }); this.ignored = null; this.found = null; }
  async look() {
    let news; try { news = await this.ask(); } catch { return; } // no connection: try again later
    const now = news?.version;
    if (typeof now !== 'string' || !now || now === this.own || now === this.ignored || now === this.found) return;
    this.found = now; this.show(missed(news.changes, this.seen));
  }
  ignore() { this.ignored = this.found; this.found = null; this.hide(); } // quiet until there is one newer still
  update() { this.again(); }
}
export function watch(own, changes) {
  const $ = id => document.getElementById(id), box = $('fresh'), yes = $('update'), no = $('ignore'), list = $('news'), head = $('fresh-head'), note = $('fresh-note'); let newest = changes[0].id, last = -1e9;
  const done = id => { try { localStorage.setItem(READ, id); } catch { /* same */ } };
  const open = (title, text, items, reload) => { head.textContent = title; note.textContent = text; yes.hidden = !reload; no.textContent = reload ? 'Ignore' : 'Got it'; box.classList.toggle('news', !reload); list.replaceChildren(...items.map(([name, what]) => { const li = document.createElement('li'), b = document.createElement('b'); b.textContent = name; li.append(b, what); return li; })); list.hidden = !items.length; box.hidden = false; list.scrollTop = 0; };
  const f = new Fresh(own, changes[0].id, {
    ask: async () => { const v = await (await fetch(`version.json?${Date.now()}`, { cache: 'no-store' })).json(); newest = v.changes?.[0]?.id ?? newest; return v; },
    show: items => open('A new update is ready', 'Updating reloads the game. Your cars and settings are kept.', items, true), hide: () => { box.hidden = true; no.blur(); }, again: () => { done(newest); location.reload(); } }); // the list has just been read, so it does not come up again after loading
  yes.onclick = () => { yes.disabled = true; yes.textContent = 'Updating…'; f.update(); }; no.onclick = () => { if (f.found) f.ignore(); else { done(changes[0].id); f.hide(); } };
  const news = brought(changes, read, played); if (news.length) open('What’s new', 'You have the latest version.', news, false); else done(changes[0].id);
  setTimeout(() => { f.look(); setInterval(() => f.look(), EVERY); }, FIRST); document.addEventListener('visibilitychange', () => { if (!document.hidden) f.look(); });
  f.hint = () => { const now = performance.now(); if (now - last > 1e4) { last = now; f.look(); } }; return f; // a friend is playing another version: perhaps a newer one
}
