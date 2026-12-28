// Listens to the bass of what the car is playing, for the cabin lights that move with it. The level meter of the player is too coarse and too slow for that, so this has an ear of its own on the same wire.
import { calm, follow } from './cabinMotion.js';

export class Beat {
  constructor(music) { this.music = music; this.state = {}; this.time = 0; }
  // 0 to 1, now. Nobody may listen to a YouTube video, so there it is a calm pulse of its own; with nothing playing it stays down.
  read(dt) {
    const { music: m } = this; this.time += dt; if (!m.playing || m.held) return this.rest(dt); if (m.source === 'youtube') return calm(this.time); if (!m.out) return this.rest(dt);
    if (!this.ear) { this.ear = m.out.context.createAnalyser(); this.ear.fftSize = 1024; this.ear.smoothingTimeConstant = .3; this.ear.minDecibels = -80; this.ear.maxDecibels = -14; this.bins = new Uint8Array(this.ear.frequencyBinCount); m.out.connect(this.ear); }
    this.ear.getByteFrequencyData(this.bins); return follow(this.state, (this.bins[1] + this.bins[2] + this.bins[3]) / 765, dt); // some 47 to 190 Hz
  }
  rest(dt) { this.state.beat = (this.state.beat ?? 0) * Math.exp(-dt / .2); return this.state.beat; }
}
