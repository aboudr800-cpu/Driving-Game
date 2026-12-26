// The switch for the driver's window. A tap runs it all the way, holding it stops the glass where you let go.
export class Pane {
  constructor() { this.at = 0; this.way = -1; this.moving = false; this.held = 0; } // at: 0 shut, 1 open
  press() { this.held = 0; if (this.moving) { this.moving = false; return; } this.way = this.at < .02 ? 1 : this.at > .98 ? -1 : -this.way; this.moving = true; }
  set(at) { this.goal = at; this.way = at > this.at ? 1 : -1; this.moving = Math.abs(at - this.at) > .01; }
  update(dt, down) {
    if (down) this.held += dt; else { if (this.held > .35 && this.moving) this.moving = false; this.held = 0; }
    if (!this.moving) { this.goal = undefined; return; } const end = this.goal ?? (this.way > 0 ? 1 : 0); this.at += Math.sign(end - this.at) * Math.min(Math.abs(end - this.at), dt / 2.6); if (this.at === end) this.moving = false;
  }
}
