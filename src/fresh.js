// Tells the player when a newer version of the game is online. Every website build carries its own mark (vite.config.js), and leaves
// the same mark beside it in version.json: when the two differ, this page is an old one.
const FIRST = 45e3, EVERY = 120e3;
// Every change the player has not had yet: `changes` lists the updates, newest first, and `seen` is the newest one this page already has.
export const missed = (changes, seen) => { const all = Array.isArray(changes) ? changes : [], i = all.findIndex(u => u.id === seen); return all.slice(0, i < 0 ? 1 : i).flatMap(u => u.items ?? []); };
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
export function watch(own, seen) {
  const box = document.getElementById('fresh'), yes = document.getElementById('update'), no = document.getElementById('ignore'), list = document.getElementById('news');
  const f = new Fresh(own, seen, { ask: async () => (await fetch(`version.json?${Date.now()}`, { cache: 'no-store' })).json(), show: items => { list.replaceChildren(...items.map(([name, what]) => { const li = document.createElement('li'), b = document.createElement('b'); b.textContent = name; li.append(b, what); return li; })); list.hidden = !items.length; box.hidden = false; list.scrollTop = 0; }, hide: () => { box.hidden = true; no.blur(); }, again: () => location.reload() });
  yes.onclick = () => { yes.disabled = true; yes.textContent = 'Updating…'; f.update(); }; no.onclick = () => f.ignore();
  setTimeout(() => { f.look(); setInterval(() => f.look(), EVERY); }, FIRST); document.addEventListener('visibilitychange', () => { if (!document.hidden) f.look(); }); return f;
}
