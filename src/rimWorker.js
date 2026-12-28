// The last step to a real steering wheel, on a processor core of its own. The page is busy drawing for a good part of every picture, and a wheel feels every pause. Here the forces the car works out are
// played evenly, some 400 a second, and the rim is steadied by its own newest angle, which the wheel helper sends straight here.
import { Player, Track } from './rim.js';

let line, player = new Player(), track = new Track(), raw = 0, way = 1, most = 15, unit = 0, page = 0, local = 0, near = 0, odd = 0, sent = null, sentAt = 0, count = 0, told = 0, took = 0, last = performance.now(), playing = false;
const say = text => { if (line?.readyState === 1) line.send(text); };
onmessage = ({ data: d }) => { const now = performance.now();
  if (d.open) { line = new WebSocket(d.open); line.onopen = () => postMessage({ state: 1 }); line.onerror = () => postMessage({ error: 1 }); line.onclose = () => { line = null; postMessage({ close: 1 }); };
    line.onmessage = e => { const t = String(e.data), k = t[0]; if (t[1] === ' ' && k === 'a') { local = +t.slice(2); near = performance.now(); if (unit) track.see(local * unit, near); tick(); } else if (t[1] === ' ' && k === 't') took = +t.slice(2) / 1000; else postMessage({ text: t }); }; }
  if (d.send !== undefined) { playing = false; player.rim.calm(); if (d.send.startsWith('f ')) { sent = +d.send.slice(2); sentAt = now; } say(d.send); }
  if (d.play) { if (!playing) { player.fresh(); playing = true; } if (d.calm) player.rim.calm(); if (d.trust) player.rim.trust = Math.min(player.rim.trust, d.trust); most = d.most; way = d.way; page = d.angle; player.rim.lag = d.unit && near > now - 1000 ? .012 : d.o.late;
    // The helper's angle has to be the same wheel, counted the same way, as the one the page steers by.
    if (d.unit !== unit) { unit = d.unit; track = new Track(); if (unit) track.see(local * unit, now); } const off = Math.abs(local * unit - page); odd = off > 12 + Math.abs(d.speed) * .06 ? odd + 1 : 0; if (!unit || !near || odd > 40) { unit = odd > 40 ? 0 : unit; track.see(page, now); track.speed = d.speed; }
    player.hear(d.play, d.o, now); tick(); }
};
function tick() {
  const now = performance.now(), dt = (now - last) / 1000; if (dt < .0019) return; last = now; if (!playing) return; if (unit && near) track.rest(now, dt);
  const nm = player.update(Math.min(.02, dt), now, track.angle, track.speed), f = Math.round(Math.max(-1, Math.min(1, -way * nm / most)) * 10000); if (f !== sent || now - sentAt > 50) { sent = f; sentAt = now; count++; say('f ' + f); }
  if (now - told > 100) { postMessage({ nm, rate: count / (now - told) * 1000, clipped: player.rim.clipped, wait: player.wait, local: !!(unit && near), took }); told = now; count = 0; }
}
// A timer in a browser cannot be faster than every 4 ms. Waiting for a value nobody ever changes can, without keeping the processor busy. Some computers save power by waking up only every 15 ms, though.
// Where that shows, the wait is given up: then every word from the wheel and from the page is a moment to work, and a plain timer fills in between.
const plain = () => setInterval(tick, 2);
try { const still = new Int32Array(new WebAssembly.Memory({ initial: 1, maximum: 1, shared: true }).buffer), next = new MessageChannel(); let slept = 1;
  next.port1.onmessage = () => { const from = performance.now(); Atomics.wait(still, 0, 0, 1); slept += (performance.now() - from - slept) * .03; tick(); if (slept > 4) plain(); else next.port2.postMessage(0); }; next.port2.postMessage(0); } catch { plain(); }
