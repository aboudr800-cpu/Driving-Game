// Keeps the game at a steady rate by drawing fewer points when the graphics card cannot keep up, for those who ask for it. Otherwise every point of the screen is drawn.
export const STEPS = [1, .92, .85, .77, .7, .63, .56], WINDOW = 1000; // share of the screen's width and height; milliseconds between decisions

export class Pace {
  at = 0; sum = 0; card = 0; n = 0; known = 0; hold = 0; stuck = 0; before = 0; patience = 6000;
  constructor(goal = 0) { this.goal = goal; } // pictures a second to aim for; 0 is always full size
  get scale() { return this.goal ? STEPS[this.at] : 1; }
  aim(goal) { if (goal === this.goal) return; this.goal = goal; this.at = this.before = this.hold = this.stuck = 0; this.patience = 6000; this.clear(); }
  clear() { this.sum = this.card = this.n = this.known = 0; }

  // `ms` since the last picture, `card` how long the graphics card worked on one (null when the browser does not say). Returns whether the size changed.
  tick(ms, card = null) {
    if (!this.goal || !(ms > 0) || ms > 250) return false; this.sum += ms; this.n++; if (card !== null) { this.card += card; this.known++; } this.hold -= ms; this.stuck -= ms; if (this.sum < WINDOW || this.n < 12) return false;
    const every = this.sum / this.n, busy = this.known ? this.card / this.known : null, room = 1000 / this.goal, was = this.at; this.clear();
    if (busy !== null) { // the card's own clock: only its work gets less with fewer points
      const up = this.at && busy * (STEPS[this.at - 1] / STEPS[this.at]) ** 2; if (busy > room * .95 && this.at < STEPS.length - 1) { this.at++; this.hold = 3000; } else if (this.at && up < room * .82 && this.hold <= 0) this.at--;
    } else if (this.before) { // did the last step down help at all? If not, something else is slow, and the picture may as well be whole
      if (every > this.before * .96) { this.at--; this.stuck = 30000; } else this.hold = this.patience; this.before = 0;
    } else if (every > room * 1.12) { if (this.at < STEPS.length - 1 && this.stuck <= 0) { if (this.rose) this.patience = Math.min(120000, this.patience * 2); this.at++; this.before = every; } this.rose = false; }
    else if (this.at && this.hold <= 0) { this.at--; this.hold = this.patience; this.rose = true; }
    return this.at !== was;
  }
}

// How long the graphics card works on each picture, a few pictures later. Not every browser tells.
export class CardClock {
  constructor(gl) { this.gl = gl; this.ext = gl.getExtension('EXT_disjoint_timer_query_webgl2'); this.asked = []; this.free = []; this.open = null; }
  start() { if (!this.ext || this.open || this.asked.length > 8) return; const q = this.free.pop() ?? this.gl.createQuery(); this.gl.beginQuery(this.ext.TIME_ELAPSED_EXT, q); this.open = q; }
  stop() { if (!this.open) return; this.gl.endQuery(this.ext.TIME_ELAPSED_EXT); this.asked.push(this.open); this.open = null; }
  // Milliseconds of the newest picture that is done, or null.
  read() { let ms = null; const { gl, ext } = this; while (this.asked.length && gl.getQueryParameter(this.asked[0], gl.QUERY_RESULT_AVAILABLE)) { const q = this.asked.shift(); if (!gl.getParameter(ext.GPU_DISJOINT_EXT)) { const t = gl.getQueryParameter(q, gl.QUERY_RESULT) / 1e6; if (t > 0) ms = t; } this.free.push(q); } return ms; }
}
