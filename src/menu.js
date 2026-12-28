// The menu: tabs along the top, one page at a time, and a controller that can reach everything in it.
const TABS = ['home', 'maps', 'showroom', 'workshop', 'friends', 'sound', 'music', 'camera', 'world', 'options', 'controls'], $ = id => document.getElementById(id);
const WHEEL = ['#0c0d0f', '#4a4e52', '#9a9ea2', '#d8d9d6', '#ffffff', '#6d0f14', '#c4161c', '#f0441a', '#f59a0c', '#f2cf13', '#7fbf1f', '#0f7a3c', '#0b4a3a', '#13a5a5', '#2f9bff', '#1746a2', '#101c4a', '#4b1f8f', '#9b3fd0', '#e0409a', '#ffb3cf', '#6b4423', '#b08d57', '#9a7436'];
const BUTTONS = { up: 12, down: 13, left: 14, right: 15 }, FIRST = .38, NEXT = .11; // seconds before a held direction repeats, and between repeats
const tell = e => { for (const t of ['input', 'change']) e.dispatchEvent(new Event(t, { bubbles: true })); };

export class Menu {
  constructor(leave) {
    this.root = $('menu'); this.leave = leave; this.was = {}; this.tab = 'home'; this.sub = 'parts';
    this.root.addEventListener('click', e => { const b = e.target.closest('[data-to],[data-sub],[data-page]:is(button)'); if (!b) return; if (b.dataset.page) { this.page(b.dataset.page); return; } if (b.dataset.to) this.show(b.dataset.to, b.getAttribute('role') !== 'tab'); else this.part(b.dataset.sub); });
    $('tabs').addEventListener('keydown', e => { const d = { ArrowLeft: -1, ArrowRight: 1 }[e.key]; if (d) { e.preventDefault(); this.step(d); $('tab-' + this.tab).focus(); } });
    this.show('home', false); this.part('parts'); this.page('pads');
  }
  show(tab, focus = true) {
    this.tab = tab; this.root.dataset.tab = tab; for (const t of TABS) { $(t).hidden = t !== tab; const b = $('tab-' + t); b.setAttribute('aria-selected', t === tab); b.tabIndex = t === tab ? 0 : -1; } $('tab-' + tab).scrollIntoView({ block: 'nearest', inline: 'nearest' });
    this.onshow?.(tab); if (focus) ($(tab).querySelector('#bay [aria-pressed=true]') ?? this.reach()[0])?.focus({ focusVisible: true });
  }
  // Hides the pages, so only the car and its surroundings are left to look at.
  hide(on) { this.clear = on; this.root.classList.toggle('clear', on); }
  step(d) { this.show(TABS[(TABS.indexOf(this.tab) + d + TABS.length) % TABS.length]); }
  part(sub) { this.sub = sub; this.root.dataset.sub = sub; for (const b of this.root.querySelectorAll('[data-sub]:is(button)')) if (b.closest('.subs')) b.setAttribute('aria-pressed', b.dataset.sub === sub); this.onpart?.(sub); }
  // Controls has two pages: controller and keyboard, and the steering wheel.
  page(name) { this.paper = this.root.dataset.page = name; $('pads').hidden = name !== 'pads'; $('wheel').hidden = name !== 'wheel'; for (const b of $('controls').querySelectorAll('[data-page]')) b.setAttribute('aria-pressed', b.dataset.page === name); }
  // Everything on this page that can be chosen.
  reach() { return [...$(this.tab).querySelectorAll('button,input,select,summary,a[href]'), ...$('fresh').querySelectorAll('button')].filter(e => !e.disabled && e.type !== 'file' && e.offsetParent && e.getClientRects().length); }

  // The nearest thing in that direction, leaning towards what lies straight ahead. Up and down stay within the same part of the page (`data-zone`) for as long as there is something there.
  go(dir) {
    const all = this.reach(), now = document.activeElement; if (!all.includes(now)) { all[0]?.focus({ focusVisible: true }); return; }
    const side = dir === 'left' || dir === 'right', part = e => e.closest('.scroll, .subs, .chips'), way = dir === 'left' || dir === 'up' ? -1 : 1;
    if (side && now.matches('input[type=range],select,input[type=color]')) { this.turn(now, way); return; }
    const a = now.getBoundingClientRect(), zone = !side && now.closest('[data-zone]'); let best = null, least = 1e9;
    const near = zone ? all.filter(e => zone.contains(e)) : [];
    for (const list of [near, all]) { // up and down stay in the same list as long as it goes on
      if (best) break; for (const e of list) { if (e === now) continue; const b = e.getBoundingClientRect(), on = side ? (b.left + b.right - a.left - a.right) / 2 * way : (b.top + b.bottom - a.top - a.bottom) / 2 * way; if (on < 4) continue;
      const off = side ? Math.max(0, b.top - a.bottom, a.top - b.bottom) : Math.max(0, b.left - a.right, a.left - b.right), v = on + off * 3 + Math.abs(side ? b.top - a.top : b.left - a.left) * .05 + (side || part(e) === part(now) ? 0 : 900); if (v < least) { least = v; best = e; } }
      if (list === near) best ??= near[near.indexOf(now) + way]; } // the foot of one column goes on at the top of the next
    if (best) { best.focus({ focusVisible: true }); best.scrollIntoView({ block: 'nearest', inline: 'nearest' }); }
  }
  // Left and right on a slider, a list or a colour change it.
  turn(e, way) {
    const id = e.id; if (e.type === 'range') { if (way > 0) e.stepUp(); else e.stepDown(); } else if (e.type === 'color') { const i = WHEEL.indexOf(e.value); e.value = WHEEL[i < 0 ? way > 0 ? 0 : WHEEL.length - 1 : (i + way + WHEEL.length) % WHEEL.length]; } else { const n = Math.max(0, Math.min(e.options.length - 1, e.selectedIndex + way)); if (n === e.selectedIndex) return; e.selectedIndex = n; }
    tell(e); $(id)?.focus({ focusVisible: true });
  }

  // Call every frame while the menu is open. `fresh`: it has only just opened, so whatever is held down does not count.
  pad(p, dt, fresh) {
    if (!p) return; const down = i => p.buttons[i]?.value > .5, x = p.axes[0] ?? 0, y = p.axes[1] ?? 0, now = { up: down(12) || y < -.6, down: down(13) || y > .6, left: down(14) || x < -.6, right: down(15) || x > .6, ok: down(0), back: down(1), prev: down(4), next: down(5), bare: down(3), middle: down(11) };
    for (const [k, on] of Object.entries(now)) { const held = this.was[k] ?? 0; if (!on) { this.was[k] = 0; continue; } if (fresh) { this.was[k] = -1; continue; } if (held < 0) continue; this.was[k] = held + dt; const again = k in BUTTONS && held > FIRST; if (held && !again) continue; if (again) this.was[k] = FIRST - NEXT + 1e-3; this.press(k); }
  }
  press(k) {
    if (this.busy?.(k)) return; if (k === 'bare') this.hide(!this.clear); else if (k === 'middle') this.centre?.(); else if (this.clear) { if (k === 'back') this.hide(false); } else if (k in BUTTONS) this.go(k); else if (k === 'prev') this.step(-1); else if (k === 'next') this.step(1);
    else if (k === 'back') { if (this.tab === 'workshop' && this.up?.()) return; if (this.tab === 'home') this.leave(); else this.show('home'); }
    else { const e = document.activeElement; if (e && this.reach().includes(e)) { if (e.matches('select')) this.turn(e, e.selectedIndex === e.options.length - 1 ? -e.options.length : 1); else if (e.type !== 'range') e.click(); } else this.reach()[0]?.focus({ focusVisible: true }); }
  }
}
