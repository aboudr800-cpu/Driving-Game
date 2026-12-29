// Talking to friends: out loud to cars close by, or over the headset radio to everyone on the same channel.
// Also what is heard of the music in their cars.
import { ID, RADIO, Tube } from './music.js';
import { CarStereo, place } from './stereo.js';

const clamp = (x, a = 0, b = 1) => Math.max(a, Math.min(b, x));
export const REACH = 50; // metres a voice carries
// How loud and how dull a voice in a car `d` metres away is.
// `open` is how far the two cars' windows are down, 0 to 1: shut glass dulls and quietens, open windows let it through.
export const carry = (d, open = 0) => { const k = clamp(1 - d / REACH); return { loud: k * k * (3 - 2 * k) / (1 + d / 14) * (.7 + 1.1 * open), top: (750 + 3100 * k * k) * (.8 + 1.7 * open) }; };
// The same for music coming out of a closed car: mostly bass.
export const MUSIC = 90; // metres
export const spill = (d, open = 0) => { const k = clamp(1 - d / MUSIC); return { loud: k * k / (1 + d / 12) * (.8 + 1.4 * open), top: (280 + 1500 * k * k) * (.85 + 3 * open) }; };

// The same for a video, whose player only has a volume, 0 to 1: halved by every few metres, and gone at the end of its reach.
export const beside = (d, open = 0) => { const k = Math.max(0, d - 3); return clamp(1 - k / (MUSIC - 3)) / (1 + k / 8) ** 1.35 * (.8 + .2 * open); };
// Its player has no left and right to set either, so where it comes from is heard as a head would hear it: full in front, less to the sides, least behind. Close up it is all around you.
export const facing = (x, z, right) => { const d = Math.hypot(x, z); return d < .1 ? 1 : 1 - .3 * clamp((d - 2) / 8) * (1 - (x * right.z - z * right.x) / d); };

export class Voice {
  constructor(sound) { Object.assign(this, { sound, mic: null, state: 'off', near: 'open', radio: 'hold', channel: 1, volume: 1, music: 1, level: 0, talking: { near: false, radio: false }, lines: new Map(), early: new Map(), room: null, duck: 1 }); }

  // Asks for the microphone. Friends are still heard if the answer is no.
  async listen() {
    if (this.mic || this.state === 'asking') return; if (!navigator.mediaDevices?.getUserMedia) { this.state = 'none'; return; } this.state = 'asking';
    try { const mic = await navigator.mediaDevices.getUserMedia({ audio: { echoCancellation: true, noiseSuppression: true, autoGainControl: true } }); if (!this.room) { mic.getTracks().forEach(t => t.stop()); this.state = 'off'; return; } this.mic = mic; this.state = 'on'; mic.getAudioTracks()[0].onended = () => { this.drop(); this.state = 'lost'; }; for (const l of this.lines.values()) this.send(l); }
    catch (e) { this.state = e.name === 'NotFoundError' ? 'none' : 'denied'; }
  }
  drop() { for (const l of this.lines.values()) this.unsend(l); this.mic?.getTracks().forEach(t => t.stop()); this.mic = null; this.meter?.src.disconnect(); this.meter = null; }

  // Each friend gets a copy of the microphone of their own, switched off whenever they should not hear it.
  send(l) { if (!this.mic || l.track) return; l.track = this.mic.getAudioTracks()[0].clone(); l.track.enabled = false; l.out = new MediaStream([l.track]); this.room.room.addStream(l.out, { target: l.id, metadata: { kind: 'voice' } }).catch(() => {}); }
  unsend(l) { if (!l.track) return; try { this.room?.room.removeStream(l.out, { target: l.id }); } catch { /* gone already */ } l.track.stop(); l.track = l.out = null; }

  add(id) { if (this.lines.has(id)) return; const l = { id, hush: false, on: false }; this.lines.set(id, l); for (const f of this.early.get(id) ?? []) f(); this.early.delete(id); this.send(l); if (this.songs) this.room.room.addStream(this.songs, { target: id, metadata: { kind: 'music' } }).catch(() => {}); }
  // Things can arrive a moment before we know who they are from: keep them until we do.
  later(id, f) { const l = this.early.get(id) ?? []; if (l.length < 8 && this.early.size < 40) { l.push(f); this.early.set(id, l); } }
  remove(id) { this.early.delete(id); const l = this.lines.get(id); if (!l) return; this.unsend(l); this.unplug(l.voice); this.unplug(l.live); this.quiet(l); this.lines.delete(id); if (this.guestOf === id) this.hushTube(); }
  leave() { this.early.clear(); for (const id of [...this.lines.keys()]) this.remove(id); this.drop(); this.songs = null; this.room = null; this.state = 'off'; this.talking = { near: false, radio: false }; }

  // Someone's voice or music arriving.
  stream(id, stream, kind) { const l = this.lines.get(id); if (!l) { this.later(id, () => this.stream(id, stream, kind)); return; } const key = kind === 'music' ? 'live' : 'voice'; this.unplug(l[key]); const el = new Audio(); el.muted = true; el.srcObject = stream; el.play().catch(() => {}); l[key] = { stream, el }; } // Chrome only decodes a friend's sound when it is also attached to an element, even a silent one
  unplug(p) { if (!p) return; p.src?.disconnect(); p.nodes?.forEach(n => n.disconnect()); if (p.el) { p.el.pause(); p.el.srcObject = null; } }

  // Sound that comes from a place: dulled, quieter and to one side.
  spot(to) { const c = this.sound.ctx, f = c.createBiquadFilter(), g = c.createGain(), pan = c.createStereoPanner(); f.type = 'lowpass'; g.gain.value = 0; f.connect(g).connect(pan).connect(to); if (this.sound.echo) pan.connect(this.sound.echo); return { f, g, pan }; }
  wire(l) {
    const c = this.sound.ctx, v = l.voice; v.src = c.createMediaStreamSource(v.stream); v.near = this.spot(this.bus()); v.src.connect(v.near.f);
    // The headset: thin, a little crackly, right in your ears.
    const hi = c.createBiquadFilter(), lo = c.createBiquadFilter(), hard = c.createWaveShaper(), g = c.createGain(); hi.type = 'highpass'; hi.frequency.value = 380; hi.Q.value = .9; lo.type = 'lowpass'; lo.frequency.value = 2900; hard.curve = Float32Array.from({ length: 257 }, (_, i) => Math.tanh((i / 128 - 1) * 3.2) / 1.35); g.gain.value = 0; v.src.connect(hi).connect(hard).connect(lo).connect(g).connect(this.bus()); v.radio = g; v.nodes = [v.near.pan, hi, hard, lo, g];
  }
  bus() { if (!this.out) { const c = this.sound.ctx; this.out = c.createGain(); const comp = c.createDynamicsCompressor(); comp.threshold.value = -20; comp.ratio.value = 6; this.out.connect(comp).connect(c.destination); } return this.out; }
  // The click and hiss as a radio opens and closes.
  click(open) { const c = this.sound.ctx, t = c.currentTime, s = c.createBufferSource(), f = c.createBiquadFilter(), g = c.createGain(), long = open ? .05 : .11; s.buffer = this.sound.noise; f.type = 'bandpass'; f.frequency.value = open ? 1900 : 1300; f.Q.value = .8; g.gain.setValueAtTime(.11, t); g.gain.exponentialRampToValueAtTime(.002, t + long); s.connect(f).connect(g).connect(this.bus()); s.start(t, Math.random() * 2, long); }

  // My own voice: is the button held, or am I speaking loudly enough in open mic?
  mine(held, dt) {
    const was = this.talking.radio; if (!this.mic || !this.sound.ctx) { this.talking = { near: false, radio: false }; return this.talking; }
    if (!this.meter) { const c = this.sound.ctx, src = c.createMediaStreamSource(this.mic), an = c.createAnalyser(); an.fftSize = 512; src.connect(an); this.meter = { src, an, buf: new Float32Array(512) }; }
    this.meter.an.getFloatTimeDomainData(this.meter.buf); let sum = 0; for (const x of this.meter.buf) sum += x * x; this.level = Math.sqrt(sum / 512); this.speaking = this.level > .012 ? .5 : Math.max(0, (this.speaking ?? 0) - dt);
    const say = (mode, down) => mode === 'open' ? this.speaking > 0 : mode === 'hold' && down; this.talking = { radio: say(this.radio, held.radio), near: say(this.near, held.near) }; if (this.radio === 'hold' && was !== this.talking.radio) this.click(this.talking.radio); return this.talking;
  }

  // Every frame. `friends`: id to { x, z, d, near, radio, channel, name } as seen from the listener; `right` is the way his right ear points.
  update(friends, right, inside, mine = 0) {
    const c = this.sound.ctx; if (!c) return; const t = c.currentTime, set = (p, v, k = .05) => p.setTargetAtTime(v, t, k); let busy = 0; set(this.bus().gain, this.volume * 1.5);
    for (const l of this.lines.values()) {
      const o = friends.get(l.id); if (!o) continue; const pan = clamp((o.x * right.x + o.z * right.z) / (o.d + 1.5), -.9, .9);
      if (l.track) l.track.enabled = this.talking.radio && this.channel === o.channel || this.talking.near && o.d < REACH + 10;
      if (l.voice) {
        if (!l.voice.src) this.wire(l); const far = carry(o.d, (mine + o.window) / 2), over = o.radio && o.channel === this.channel && !l.hush; if (over !== !!l.on) this.click(over); l.on = over; const loud = o.near && !over && !l.hush ? far.loud : 0;
        set(l.voice.radio.gain, over ? .55 : 0, .015); set(l.voice.near.g.gain, loud * 1.5); set(l.voice.near.f.frequency, far.top); set(l.voice.near.pan.pan, pan); busy = Math.max(busy, over ? 1 : loud);
      }
      this.tune(l, o, pan, inside, set, mine);
    }
    this.watch(friends, right, inside, mine);
    this.duck += ((busy > .1 ? .45 : 1) - this.duck) * .08; // our own music makes way for whoever is speaking
  }

  // Their music. Songs that come with the car are played here from the same file, in step; their own files come over the line.
  told(id, m) { const l = this.lines.get(id); if (!l) { this.later(id, () => this.told(id, m)); return; } l.song = m && typeof m === 'object' ? { source: String(m.source), index: m.index | 0, at: Number(m.at) || 0, on: !!m.on, volume: clamp(Number(m.volume) || 0, 0, 1.5), video: ID.test(m.video) ? m.video : null, when: performance.now() } : null; }
  tune(l, o, pan, inside, set, mine) {
    const heard = spill(o.d, o.window);
    const s = l.song, near = o.d < MUSIC && s?.on && !l.hush, amount = near ? heard.loud * s.volume ** 1.4 * 8.5 * this.music : 0, there = place(o.x, o.z, right), side = o.fwd ? Math.sqrt(Math.max(0, 1 - ((o.x * o.fwd.x + o.z * o.fwd.z) / Math.max(1, o.d)) ** 2)) : .7, put = p => p.set(there, o.d, o.window ?? 0, side, amount);
    if (l.live) { if (!l.live.src) { l.live.src = this.sound.ctx.createMediaStreamSource(l.live.stream); l.live.at = new CarStereo(this.sound.ctx, this.sound.outer, this.sound.echo); l.live.src.connect(l.live.at.in); l.live.nodes = [l.live.at]; } if (s?.source === 'mine') put(l.live.at); else set(l.live.at.g.gain, 0); }
    const want = s?.on && s.source === 'radio' && o.d < 170 ? RADIO[s.index]?.file : null; if (l.play && l.play.file !== want) this.quiet(l); if (!want) return;
    if (!l.play) {
      const p = l.play = { file: want, el: new Audio(), at: new CarStereo(this.sound.ctx, this.sound.outer, this.sound.echo) }; p.src = this.sound.ctx.createMediaElementSource(p.el); p.src.connect(p.at.in);
      fetch(`music/${want}.mp3`).then(r => r.ok ? r.blob() : Promise.reject()).then(b => { if (l.play !== p) return; p.url = URL.createObjectURL(new Blob([b], { type: 'audio/mpeg' })); p.el.src = p.url; p.ready = true; }).catch(() => {});
    }
    const p = l.play; if (!p.ready) return; const at = s.at + (performance.now() - s.when) / 1000; if (p.el.paused) { if (!(at > (p.el.duration || 1e9))) { p.el.currentTime = at; p.el.play().catch(() => {}); } } else if (Math.abs(p.el.currentTime - at) > .35 && at < (p.el.duration || 1e9)) p.el.currentTime = at; put(p.at);
  }
  // A friend's YouTube video cannot be sent along, so the same video plays here in step, out of sight, as loud as it would
  // sound from their car. It is loaded, silent, well before it can be heard, so it fades in rather than starting up close. Only the closest one: two videos at once would be a lot to load.
  leave(on) { this.gone = on; if (!on) return; this.tube?.volume(0); setTimeout(() => { if (this.gone) this.tube?.volume(0); }, 120); }
  watch(friends, right, inside, mine) {
    let best = null, d = 170; for (const l of this.lines.values()) { const o = friends.get(l.id), s = l.song; if (o && s?.on && s.source === 'youtube' && s.video && !l.hush && !l.bad?.has(s.video) && o.d < d - (this.guestOf === l.id ? 0 : 4)) { best = l; d = o.d; } }
    if (!best || this.music <= 0) { this.hushTube(); return; } const s = best.song, o = friends.get(best.id), now = performance.now(), at = s.at + (now - s.when) / 1000, t = this.tube ??= new Tube('friend'); if (t.blocked || now < (this.again ?? 0)) return;
    if (this.guestOf !== best.id || t.item?.id !== s.video) { this.guestOf = best.id; this.synced = now; t.v = this.tubeAt = 0; // Only a video YouTube refuses for good is given up on. Anything else, like a slow connection, is tried again.
      t.onInfo = i => { if (i.error) { if ([2, 100, 101, 150, 153].includes(i.error)) (best.bad ??= new Set()).add(s.video); else this.again = performance.now() + 4000; this.hushTube(); } }; t.onBlocked = () => { this.again = performance.now() + 5000; this.guestOf = null; }; t.play({ id: s.video, from: at }); }
    else if (t.live && t.state !== 1 && t.state !== 3 && now - this.synced > 2500) { this.synced = now; if (!(t.length > 0 && at > t.length - 1)) { t.seek(at + .3); t.resume(); } } // stuck: started up paused, or the browser held it back
    else if (t.live && t.state === 1 && now - this.synced > 4000 && Math.abs(t.time - at) > 1.2) { this.synced = now; t.seek(at + .3); }
    const want = beside(o.d, inside ? (mine + o.window) / 2 : o.window) * facing(o.x, o.z, right) * clamp(.35 + s.volume, 0, 1.25) * clamp(this.music, 0, 1.5), dt = Math.min(.1, (now - (this.tubeWas ?? now)) / 1000); this.tubeWas = now; this.tubeAt += (want - this.tubeAt) * (1 - Math.exp(-dt * 5)); t.volume(this.gone ? 0 : clamp(this.tubeAt));
  }
  hushTube() { if (!this.guestOf && !this.tube?.frame) return; this.guestOf = null; this.tube?.stop(); }
  quiet(l) { const p = l.play; if (!p) return; p.el.pause(); p.src.disconnect(); p.at.disconnect(); if (p.url) URL.revokeObjectURL(p.url); l.play = null; }
  // Sends my own files along while they play.
  share(music) {
    const on = !!this.room && music.playing && music.source === 'mine' && !!music.out; if (on === !!this.songs) return; const room = this.room?.room;
    if (on) { this.tap ??= this.sound.ctx.createMediaStreamDestination(); music.raw.connect(this.tap); this.songs = this.tap.stream; for (const id of this.lines.keys()) room.addStream(this.songs, { target: id, metadata: { kind: 'music' } }).catch(() => {}); }
    else { for (const id of this.lines.keys()) try { room?.removeStream(this.songs, { target: id }); } catch { /* gone */ } if (this.tap) music.raw?.disconnect(this.tap); this.songs = null; }
  }
}
