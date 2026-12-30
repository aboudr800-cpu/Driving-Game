// The police in the game: the choice in the menu, and the way in for main.js. Everything heavy (the police cars, their brains, the siren) is in patrol.js, which is only fetched
// once a level is chosen. With the police off, all of this is one question per step.
import './police.css';

const NAMES = [['off', 'Off'], ['easy', 'Easy'], ['medium', 'Medium'], ['hard', 'Hard']], NOTES = {
  off: 'No police on the road.', easy: 'Up to three cars, a little faster than yours, that get in front of you and slow you down. A good driver can lose them.', medium: 'Up to four good drivers. They box you in, nudge you and are hard to lose.',
  hard: 'Up to five cars that drive as well as they can, clearly faster than yours. They box you in, turn you round and search every road.' };
export const KEY = 'Digit0'; // starts and ends a chase while driving

export class Police {
  // `game` is what it needs from main.js: car, world, traffic, scene, stage, sound, set, save, tip, home(), rig, party, warm, playing().
  constructor(game) {
    this.game = game; this.game.set.police ??= 'off'; if (!NAMES.some(n => n[0] === game.set.police)) game.set.police = 'off'; this.live = null; this.draw();
    addEventListener('keydown', e => { if (e.code === KEY && !e.repeat && game.playing() && this.level !== 'off' && !e.target.matches?.('input,select')) this.toggle(); }); this.fetch();
  }
  get level() { return this.game.set.police; }
  get on() { return this.live && this.level !== 'off' && !this.game.party().active; } // in a room with friends there are none for now: every computer would have police of its own
  async fetch() { if (this.level === 'off' || this.live || this.coming) return; this.coming = true; try { const { Patrol } = await import('./patrol.js'); this.live = new Patrol(this.game); this.live.level(this.level); } catch (e) { console.error('The police could not be fetched', e); } this.coming = false; this.redraw(); }
  choose(level) { this.game.set.police = level; this.game.save(); if (this.live) this.live.level(level); this.fetch(); this.redraw(); }
  toggle() { if (!this.on) { this.game.tip(this.game.party().active ? 'No police in a room with friends yet' : 'The police are on their way'); return; } if (this.live.arrest) return; if (this.live.chase.active) this.live.stop(); else this.live.start(); this.redraw(); }

  draw() {
    const el = this.el = document.createElement('fieldset'); el.id = 'police'; el.innerHTML = `<legend>Police</legend><div role="group" aria-label="Police level">${NAMES.map(([k, n]) => `<button data-level="${k}">${n}</button>`).join('')}</div><p></p><button data-go></button>`;
    el.onclick = e => { const b = e.target.closest('button'); if (!b) return; if (b.dataset.level) this.choose(b.dataset.level); else if (this.live?.chase.active) { this.live.stop(); this.redraw(); } else { this.game.play(); this.live?.start(); } };
    document.querySelector('#home .tiles').append(el); this.redraw();
  }
  redraw() {
    const { el, level } = this; for (const b of el.querySelectorAll('[data-level]')) b.setAttribute('aria-pressed', b.dataset.level === level); const room = this.game.party()?.active, chased = this.live?.chase.active, go = el.querySelector('[data-go]');
    el.querySelector('p').textContent = room && level !== 'off' ? 'There are no police in a room with friends yet.' : NOTES[level]; go.hidden = level === 'off' || !!room; go.disabled = !this.live; go.textContent = chased ? 'End the chase' : 'Start a chase (key 0)';
  }

  // What main.js asks, each time through.
  cars(others) { return this.on ? this.live.cars(others) : others; } // who else is on the road, for the traffic to see
  step(dt) { if (this.on) this.live.step(dt); }
  hands(state) { return this.on ? this.live.hands(state) : state; } // under arrest the car is held still, whatever the player does
  film(dt, camera) { if (this.on) this.live.film(dt, camera); } // the camera during an arrest
  shine(camera) { if (this.on) this.live.shine(camera); }
  get filming() { return !!this.on && !!this.live.arrest; }
  place(k, dt, camera, friends) { if (!this.live) return friends; if (!this.on) { this.live.hide(); return friends; } return this.live.place(k, dt, camera, friends); }
  marks(list) { return this.on ? list.concat(this.live.marks()) : list; }
}
