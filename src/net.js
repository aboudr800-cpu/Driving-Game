// A private room: finds friends by its code, connects straight to their computers, and agrees who is the host.
// There is no game server. Public Nostr relays only help the computers find each other; everything after that goes direct and encrypted.
import { getRelaySockets, joinRoom } from '@trystero-p2p/nostr';
import { PING, PONG } from './wire.js';

const APP = 'for-a-ride-driving-game', RULES = 4; // raise RULES when games of different versions can no longer play together
export const MOST = 5; // players in a room

export class Room {
  // `me` is what friends should know about this player: name, car, paint and so on.
  constructor(code, me, on) {
    Object.assign(this, { code, on, me, born: Date.now(), began: performance.now(), friends: new Map(), host: true, closed: false, trouble: '' });
    const relays = globalThis.RIDE_RELAYS, room = this.room = joinRoom({ appId: APP, password: code, maxUsers: MOST, relayConfig: { ...(relays ? { urls: relays } : { redundancy: 8 }), warnOnRelayFailure: false } }, code);
    this.id = null; room.getSelf().then(s => { this.id = s.peerId; }).catch(() => {}); /* what the others call us */ this.hello = room.makeAction('hello'); this.news = room.makeAction('news'); this.slow = room.makeAction('slow'); // slow: used only while the quick line to someone is not open
    room.onPeerJoin(({ peerId }) => this.met(peerId)); room.onPeerLeave(({ peerId }) => this.lost(peerId));
    room.onError(e => { if (e.code === 'room-full') this.fail('That room is full.'); else if (e.code === 'peer-connect-failed') { this.trouble = 'A friend was found, but your two networks would not connect directly. A phone hotspot on one side usually gets around that.'; on.change(); } });
    this.hello.onMessage((m, { peerId }) => this.greeted(peerId, m)); this.news.onMessage((m, { peerId }) => { if (m && typeof m === 'object') this.friends.get(peerId)?.known && on.news(peerId, m); }); this.slow.onMessage((m, { peerId }) => { const b = m instanceof ArrayBuffer ? m : ArrayBuffer.isView(m) ? m.buffer.slice(m.byteOffset, m.byteOffset + m.byteLength) : null; if (b) this.heard(peerId, b); });
    room.onPeerStream((stream, { peerId, metadata }) => on.stream(peerId, stream, metadata?.kind)); this.beat = setInterval(() => this.ping(), 1000);
  }
  get age() { return performance.now() - this.began; }
  get list() { return [...this.friends.values()].filter(f => f.known); }
  // True while no relay can be reached: offline, or a page that is not allowed to go online.
  get stranded() { return Object.values(getRelaySockets()).every(s => s?.readyState !== 1); }
  fail(text) { if (this.closed) return; this.leave(); this.on.end(text); }

  met(id) { if (this.friends.has(id)) return; this.friends.set(id, { id, known: false, lag: .05, skew: null, best: 1e9, line: null }); this.greet(id); this.open(id); }
  greet(target) { this.hello.send({ ...this.me, rules: RULES, born: this.born, age: this.age }, target ? { target } : undefined).catch(() => {}); }
  // The quick line: late messages are useless in a race, so lost ones are never sent again.
  open(id) {
    const f = this.friends.get(id), pc = this.room.getPeers()[id]?.connection; if (!pc || f.pc === pc && f.line && f.line.readyState !== 'closed') return; try { const c = pc.createDataChannel('quick', { negotiated: true, id: 77, ordered: false, maxRetransmits: 0 }); c.binaryType = 'arraybuffer'; c.onmessage = e => { if (e.data instanceof ArrayBuffer) this.heard(id, e.data); }; f.line = c; f.pc = pc; } catch { f.line = null; }
  }
  greeted(id, m) {
    const f = this.friends.get(id); if (!f || !m || typeof m !== 'object' || !Number.isFinite(m.born) || !Number.isFinite(m.age)) return; if (m.rules !== RULES) { this.trouble = 'A friend has a different version of the game. Reload the page on both sides.'; this.on.change(); return; }
    const first = !f.known; Object.assign(f, { known: true, born: m.born }); this.trouble = '';
    // Whoever has been here longest comes first, even if somebody's clock is wrong.
    if (m.age > this.age && m.born >= this.born) { this.born = m.born + 1; this.greet(); } this.elect(); this.on.friend(id, m, first);
  }
  lost(id) { const f = this.friends.get(id); if (!f) return; this.friends.delete(id); try { f.line?.close(); } catch { /* already gone */ } this.elect(); if (f.known) this.on.gone(id); }
  elect() {
    let best = null; for (const f of this.friends.values()) if (f.known && !f.asleep && (!best || f.born < best.born || f.born === best.born && f.id < best.id)) best = f; const was = this.host, whom = this.hostId; this.host = !best || this.born < best.born; this.hostId = this.host ? null : best.id;
    if (was !== this.host || whom !== this.hostId) this.on.host(this.host);
  }
  tell(me) { Object.assign(this.me, me); this.greet(); }
  say(news, target) { this.news.send(news, target ? { target } : undefined).catch(() => {}); }

  quick(id, buf) { const f = this.friends.get(id); if (!f?.known) return; if (f.line?.readyState === 'open') { if (f.line.bufferedAmount < 60000) try { f.line.send(buf); } catch { /* closing */ } return; } const now = performance.now(); if (now - (f.at ?? 0) > 90) { f.at = now; this.slow.send(buf, { target: id }).catch(() => {}); } }
  each(buf) { for (const f of this.friends.values()) this.quick(f.id, buf); }

  // Clocks differ between computers. Bouncing a message shows by how much, and the quickest bounce of the last minute is the most exact.
  ping() {
    // Someone whose computer has gone silent cannot be the host; the next in line takes over until they are back.
    const t = performance.now(); let woke = false; for (const f of this.friends.values()) { const was = !!f.asleep; f.asleep = t - (f.seen ??= t) > 3500; woke ||= was !== f.asleep; } if (woke) this.elect();
    for (const f of this.friends.values()) { this.open(f.id); f.best *= 1.01; const v = new DataView(new ArrayBuffer(9)); v.setUint8(0, PING); v.setFloat64(1, performance.now()); this.quick(f.id, v.buffer); } }
  heard(id, buf) {
    const f = this.friends.get(id); if (!f || !buf.byteLength) return; const v = new DataView(buf), now = f.seen = performance.now(), kind = v.getUint8(0);
    if (kind === PING && buf.byteLength === 9) { const o = new DataView(new ArrayBuffer(17)); o.setUint8(0, PONG); o.setFloat64(1, v.getFloat64(1)); o.setFloat64(9, now); this.quick(id, o.buffer); }
    else if (kind === PONG && buf.byteLength === 17) { const trip = now - v.getFloat64(1); if (!(trip >= 0 && trip < 5000)) return; f.lag += (trip / 1000 - f.lag) * .3; if (trip <= f.best) { f.best = trip; f.skew = v.getFloat64(9) - (now - trip / 2); } }
    else if (f.known) this.on.quick(id, kind, buf);
  }
  // How many seconds ago a friend sent something, by their clock.
  since(id, t) { const f = this.friends.get(id); if (!f || f.skew === null) return .04; return Math.max(0, Math.min(1, (performance.now() + f.skew - t) / 1000)); }

  // A moment of a friend's clock, on ours; nothing while we do not know theirs.
  mine(id, t) { const f = this.friends.get(id); return !f || f.skew === null ? null : t - f.skew; }

  leave() { if (this.closed) return; this.closed = true; clearInterval(this.beat); this.room.leave().catch(() => {}); }
}
