// People who run from the police, for the tests: each drives a Vehicle through the same inputs a player has.
import { Driver } from '../../src/police/driver.js';

const base = { think: .12, look: 3, gates: 5, margin: .5, push: 1, slip: .03, line: .8, grip: .85 };
export const KINDS = {
  calm: { ...base, grip: .6, line: .2, push: .6, margin: .8, top: [40, 28], turns: .1 }, // someone who does not really try
  quick: { ...base, turns: .25 },                                                        // drives fast and clean
  reckless: { ...base, think: .2, look: 1.9, gates: 3, margin: .1, slip: .14, grip: 1, line: 1, turns: .25 }, // faster than they can
  tricky: { ...base, grip: .82, turns: .6, tricks: true },                               // stops dead, turns round, drives against the traffic, turns off
};
export class Runaway {
  constructor(car, roads, kind, rnd, chase) { const k = KINDS[kind]; Object.assign(this, { car, roads, kind: k, rnd, chase, next: 14 + rnd() * 8, trick: null, left: 0 }); const d = this.driver = new Driver(car, roads, k, rnd); d.goal.cap = k.top?.[roads.highway ? 0 : 1] ?? 1e3; d.goal.choose = (m, e) => { if (rnd() > k.turns) return e === m.b && e.out ? rnd() < .5 ? 1 : -1 : 0; const o = e === m.a ? m.b : m.a; return o.out ?? (roads.highway ? -1 * Math.sign(d.route.way[Math.max(0, d.route.n - 1)] || 1) : rnd() < .5 ? 1 : -1); }; this.log = {}; }
  drive(dt, people) {
    const d = this.driver, g = d.goal; if (this.kind.tricks) { this.left -= dt; if (this.trick && this.left <= 0) { this.trick = null; g.cap = 1e3; g.way = undefined; this.next = 9 + this.rnd() * 12; } if (!this.trick && (this.next -= dt) <= 0 && this.chase.active) { this.trick = this.rnd() < .5 ? 'stop' : 'turn'; this.log[this.trick] = (this.log[this.trick] ?? 0) + 1; this.left = this.trick === 'stop' ? 2.2 : 6; if (this.trick === 'turn') g.way = -(d.route.way[Math.min(2, d.route.n - 1)] || 1); } if (this.trick === 'stop') g.cap = this.left > .8 ? 3 : 1e3; }
    return d.drive(dt, people);
  }
}
