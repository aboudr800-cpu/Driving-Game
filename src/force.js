// Sending forces to a real steering wheel. The browser hands over the USB device once the player picks it (WebHID); each make speaks its own language.
// The message formats follow the open Linux drivers for these wheels: hid-lg4ff and hid-logitech-hidpp (Logitech), hid-pidff (the USB standard, spoken by
// Moza, Simucube and most others), hid-fanatecff (Fanatec) and hid-tmff2 (Thrustmaster).
const clamp = (x, a = -1, b = 1) => Math.min(b, Math.max(a, x)), hex = n => n.toString(16).padStart(4, '0');
const all = (list, out = []) => { for (const c of list ?? []) { out.push(c); all(c.children, out); } return out; };
const bits = r => r.items.reduce((n, i) => n + i.reportSize * i.reportCount, 0);
// The fullest description of a report anywhere in the device.
const fullest = (dev, kind, id) => all(dev.collections).flatMap(c => c[kind] ?? []).filter(r => r.reportId === id).sort((a, b) => bits(b) - bits(a))[0];
const outputs = dev => [...new Set(all(dev.collections).flatMap(c => (c.outputReports ?? []).map(r => r.reportId)))].map(id => fullest(dev, 'outputReports', id));

// Every driver: open(), push(force from -1 left to 1 right), range(degrees) if it can, lights(0 to 1), stop().
class Seven { // Logitech's older language, seven bytes a message; Fanatec's is a cousin
  constructor(dev, report, fanatec) { this.dev = dev; this.id = report.reportId; this.size = Math.max(7, Math.ceil(bits(report) / 8)); this.fanatec = fanatec; this.fine = fanatec && [1, 4, 5, 6, 7, 0x20, 0xe03].includes(dev.productId); }
  send(...b) { const d = new Uint8Array(this.size); d.set(b); return this.dev.sendReport(this.id, d); }
  async open() { await this.send(0xf5); if (!this.fanatec) await this.send(0x13); }
  push(f) { if (this.fanatec) { if (this.fine) { const n = Math.round(clamp(-f) * 32767) + 0x8000; return this.send(0x01, 0x08, n & 255, n >> 8, 0, 0, 0x01); } return this.send(0x01, 0x08, Math.round(clamp(-f) * 127) + 0x80); } return this.send(0x11, 0x08, Math.round(clamp(-f) * 127) + 0x80, 0x80); }
  async range(deg) { deg = Math.round(clamp(deg, this.fanatec ? 90 : 40, this.fanatec ? 1080 : 900)); if (!this.fanatec && this.dev.productId === 0xc298) { return null; } if (this.fanatec) { await this.send(0xf5); await this.send(0xf8, 0x09, 0x01, 0x06, 0x01); } await this.send(0xf8, 0x81, deg & 255, deg >> 8); return deg; }
  lights(x) { if (this.fanatec) return; const n = Math.round(x * 5), m = (1 << n) - 1; if (m === this.lit) return; this.lit = m; return this.send(0xf8, 0x12, m); }
  async stop() { await this.push(0); await this.send(this.fanatec ? 0x03 : 0x13, 0x08); await this.lights(0); }
}
class Plus { // Logitech G920 and the Xbox G923: every message is answered, and the next one waits for that
  constructor(dev) { this.dev = dev; this.slot = 0; }
  call(feature, fn, ...params) {
    const d = new Uint8Array(19); d.set([0xff, feature, fn, ...params]);
    return new Promise((ok, no) => { const end = r => { clearTimeout(late); this.dev.removeEventListener('inputreport', hear); r ? ok(r) : no(new Error('no answer')); }, late = setTimeout(end, 400), hear = e => { const b = new Uint8Array(e.data.buffer, e.data.byteOffset, e.data.byteLength); if ((e.reportId === 0x11 || e.reportId === 0x12) && b[1] === feature && b[2] === fn) end(b.slice(3)); else if (b[1] === 0xff && b[2] === feature && b[3] === fn) end(null); }; this.dev.addEventListener('inputreport', hear); this.dev.sendReport(0x11, d).catch(() => end(null)); });
  }
  async open() { this.f = (await this.call(0, 0x01, 0x81, 0x23))[0]; if (!this.f) throw new Error('no force feedback'); await this.call(this.f, 0x11); await this.call(this.f, 0x21, 0, 0x86); await this.call(this.f, 0x81, 0xff, 0xff, 0, 0); }
  async push(f) { const n = Math.round(clamp(-f) * 32767) & 0xffff, r = await this.call(this.f, 0x21, this.slot, 0x80, 0, 0, 0, 0, n >> 8, n & 255); this.slot ||= r[0]; }
  async range(deg) { deg = Math.round(clamp(deg, 180, 900)); await this.call(this.f, 0x61, deg >> 8, deg & 255); return deg; }
  lights() {}
  async stop() { await this.push(0); }
}
class Thrust { // Thrustmaster T300 and its family, where the wheel shows this channel to the browser
  constructor(dev, report) { this.dev = dev; this.size = Math.ceil(bits(report) / 8); }
  send(...b) { const d = new Uint8Array(this.size); d.set(b); return this.dev.sendReport(0x60, d); }
  async open() { await this.send(0x01, 0x05); await this.send(0x02, 0xff); await this.send(0, 1, 0x6a, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x4f, 0xff, 0xff, 0, 0, 0, 0, 0, 0xff, 0xff); await this.send(0, 1, 0x89, 0x41); }
  push(f) { const n = Math.round(clamp(-f) * 16381) & 0xffff; return this.send(0, 1, 0x6a, n & 255, n >> 8, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x45, 0xff, 0xff); }
  async range(deg) { deg = Math.round(clamp(deg, 40, 1080)); const n = deg * 0x3c; await this.send(0x08, 0x11, n & 255, n >> 8); return deg; }
  lights() {}
  async stop() { await this.push(0); await this.send(0, 1, 0x89, 0); }
}
// Where every value of a report sits, by what it means.
export function fields(report) {
  const out = []; let at = 0; for (const i of report.items) { const uses = i.isRange ? Array.from({ length: Math.min(256, i.usageMaximum - i.usageMinimum + 1) }, (_, k) => i.usageMinimum + k) : i.usages ?? [];
    for (let k = 0; k < i.reportCount; k++, at += i.reportSize) if (!i.isConstant) out.push({ at, size: i.reportSize, lo: i.logicalMinimum, hi: i.logicalMaximum, use: i.isArray ? null : uses[Math.min(k, uses.length - 1)], list: i.isArray ? uses : null }); } return { list: out, bytes: Math.ceil(at / 8), id: report.reportId };
}
const FOREVER = Symbol('without end'); // written as all ones, whatever the wheel says its longest time is; the longest time itself would end after half a minute
export function pack({ list, bytes }, values) {
  const d = new Uint8Array(bytes); for (const f of list) { let v = f.list ? f.list.findIndex(u => values[u] !== undefined) : values[f.use]; if (f.list) { if (v < 0) continue; v += f.lo; } if (v === undefined) continue; if (v === FOREVER) v = 2 ** f.size - 1; else v = Math.round(clamp(typeof v === 'function' ? v(f) : v, Math.min(f.lo, f.hi), Math.max(f.lo, f.hi)));
    for (let b = 0; b < f.size; b++) if (Math.floor(v / 2 ** b) & 1) d[f.at + b >> 3] |= 1 << (f.at + b & 7); } return d;
}
const P = n => 0x000f0000 | n;
class Standard { // the USB standard for force feedback
  constructor(dev) {
    this.dev = dev; const find = (use, kind) => { for (const c of all(dev.collections)) if (c.usagePage === 0x0f && c.usage === use) for (const x of all([c])) if (x[kind]?.length) return fields(fullest(dev, kind, x[kind][0].reportId)); return null; };
    // Some systems list a wheel's messages without saying which part of the standard each belongs to. Then what a message contains tells them apart.
    const ids = kind => [...new Set(all(dev.collections).flatMap(c => (c[kind] ?? []).map(r => r.reportId)))].map(id => fields(fullest(dev, kind, id))), has = (f, ...n) => n.some(k => f.list.some(q => q.use === P(k) || q.list?.includes(P(k)))), like = (kind, test) => ids(kind).find(test) ?? null;
    const O = 'outputReports', F = 'featureReports'; this.effect = find(0x21, O) ?? like(O, f => has(f, 0x50) && has(f, 0x22, 0x52)); this.constant = find(0x73, O) ?? like(O, f => has(f, 0x70) && !has(f, 0x6f, 0x71, 0x72, 0x50)); this.run = find(0x77, O) ?? like(O, f => has(f, 0x79, 0x7a) && !has(f, 0x50)); this.gain = find(0x7d, O) ?? like(O, f => has(f, 0x7e) && !has(f, 0x50)); this.control = find(0x95, O) ?? find(0x96, O) ?? like(O, f => has(f, 0x97, 0x99, 0x9a)); this.make = find(0xab, F) ?? like(F, f => has(f, 0x26) && !has(f, 0x8c)); this.loaded = find(0x89, F) ?? like(F, f => has(f, 0x22) && has(f, 0x8c, 0x8d, 0xac)); this.ok = !!(this.effect && this.constant && this.run);
  }
  send(f, v) { return this.dev.sendReport(f.id, pack(f, v)); }
  async open() {
    const top = f => f.hi; if (this.control) { for (const n of [0x9a, 0x97]) await this.send(this.control, { [P(n)]: 1 }); } if (this.gain) await this.send(this.gain, { [P(0x7e)]: top }); this.block = 1;
    if (this.make) try { await this.dev.sendFeatureReport(this.make.id, pack(this.make, { [P(0x26)]: 1 })); if (this.loaded) { const d = await this.dev.receiveFeatureReport(this.loaded.id), f = this.loaded.list.find(f => f.use === P(0x22)), off = d.byteLength > this.loaded.bytes ? 8 : 0; let n = 0; for (let b = 0; b < f.size; b++) { const at = f.at + b + off; n |= (d.getUint8(at >> 3) >> (at & 7) & 1) << b; } this.block = n || 1; } } catch { /* wheels that keep fixed places for effects */ }
    const quarter = f => f.lo + (f.hi - f.lo) / 4; await this.send(this.effect, { [P(0x22)]: this.block, [P(0x26)]: 1, [P(0x50)]: FOREVER, [P(0x52)]: top, [P(0x53)]: top, [P(0x56)]: 1, 0x00010030: f => f.size > 1 ? quarter(f) : 1, 0x000a0001: quarter, 0x000a0002: 0 });
    await this.push(0); await this.send(this.run, { [P(0x22)]: this.block, [P(0x79)]: 1, [P(0x7c)]: 1 });
  }
  push(f) { return this.send(this.constant, { [P(0x22)]: this.block, [P(0x70)]: q => -f * q.hi }); }
  range() { return null; }
  lights() {}
  async stop() { await this.push(0); }
}

// The helper program on this computer, which passes the forces on through the wheel's own Windows driver. It lets go by itself if it hears nothing for a while.
const HELPER = 'ws://127.0.0.1:47615';
// Its line can run through a thread of its own (rimWorker.js), which then plays the forces evenly while the page draws. It looks like a WebSocket from here.
class Thread {
  constructor(make, url) { this.readyState = 0; this.plays = true; const w = this.worker = make(); w.onmessage = ({ data: d }) => { if (d.state) this.readyState = d.state; else if (d.text !== undefined) this.onmessage?.({ data: d.text }); else if (d.error) this.fail(this.onerror); else if (d.close) this.fail(this.onclose); else this.seen = d; }; w.onerror = () => this.fail(this.onerror); w.postMessage({ open: url }); }
  fail(tell) { if (this.readyState === 3) return; this.readyState = 3; this.worker.terminate(); tell?.({}); }
  send(text) { this.worker.postMessage({ send: text }); }
  play(p) { this.worker.postMessage(p); }
  close() { if (this.readyState === 3) return; this.readyState = 3; setTimeout(() => this.worker.terminate(), 80); } // a moment for the last word, which lets go of the wheel
}
class Helper {
  constructor(line) { this.line = line; this.beat = 50; if (line.plays) { this.play = p => { if (line.readyState !== 1) throw new Error('The helper was closed'); line.play(p); }; } }
  get seen() { return this.line.seen; }
  push(f) { if (this.line.readyState !== 1) throw new Error('The helper was closed'); this.line.send('f ' + Math.round(clamp(-f) * 10000)); }
  range() { return null; }
  lights() {}
  stop() { this.push(0); }
}

// Finds the language a device speaks, or null if none is known.
export function driver(dev) {
  const out = outputs(dev), v = dev.vendorId; if (v === 0x046d) { if ([0xc262, 0xc26e, 0xc261, 0xc26d].includes(dev.productId)) return out.some(r => r.reportId === 0x11) ? new Plus(dev) : null; const r = out.find(r => bits(r) === 56) ?? out.find(r => r.reportId === 0x30) ?? out.find(r => bits(r) >= 56); if (r) return new Seven(dev, r); }
  if (v === 0x044f) { const r = out.find(r => r.reportId === 0x60); if (r) return new Thrust(dev, r); } if (v === 0x0eb7) { const r = out.find(r => bits(r) === 56); if (r) return new Seven(dev, r, true); }
  const s = new Standard(dev); return s.ok ? s : null;
}

export class Force {
  constructor() { this.state = 'none'; this.flip = 1; this.busy = false; this.want = 0; this.sent = null; this.at = 0; }
  get possible() { return typeof navigator !== 'undefined' && !!navigator.hid; }
  // A wheel the player allowed before comes back by itself.
  async again() { if (!this.possible) return false; for (const d of await navigator.hid.getDevices().catch(() => [])) if (await this.take(d)) return true; return false; }
  async choose() {
    const list = await navigator.hid.requestDevice({ filters: [0x046d, 0x044f, 0x0eb7, 0x346e, 0x3416, 0x3670, 0x2433].map(vendorId => ({ vendorId })).concat([{ vendorId: 0x0483, productId: 0x0522 }, { usagePage: 0x0f }, { usagePage: 1, usage: 4 }, { usagePage: 1, usage: 5 }]) }); if (!list.length) { this.state = 'missed'; return false; }
    // One wheel can show up as several devices, and only one of them may take forces.
    const same = (await navigator.hid.getDevices().catch(() => [])).filter(d => !list.includes(d) && list.some(l => l.vendorId === d.vendorId)); let failed = null; for (const d of [...list, ...same]) { if (await this.take(d)) return true; if (this.state === 'failed') failed = this.why; }
    this.name = list[0].productName || 'That device'; this.state = failed === null ? 'unknown' : 'failed'; this.why = failed; return false;
  }
  async take(dev) {
    const drive = driver(dev); if (!drive) { if (!this.drive) this.state = 'unknown'; return false; } await this.drop();
    try { if (!dev.opened) await dev.open(); await drive.open(); } catch (e) { this.state = 'failed'; this.why = e.message; try { await dev.close(); } catch { /* it was never open */ } return false; }
    this.dev = dev; this.drive = drive; this.state = 'on'; this.sent = null; this.bad = 0; navigator.hid.addEventListener('disconnect', this.gone ??= e => { if (e.device === this.dev) { this.drive = this.dev = null; this.state = 'none'; this.onChange?.(); } }); this.onChange?.(); return true;
  }
  // Through the helper program instead of straight from the browser. Works with every wheel that works in other PC games. `patience` is how long to wait for an answer: the browser may be asking the player first.
  async helper(Line, patience = 30000) {
    if (this.calling) return false; this.calling = true; try { await this.drop(true); const { make } = this, ways = Line ? [Line] : [...(make ? [class { constructor(at) { return new Thread(make, at); } }] : []), globalThis.WebSocket]; let why = null; for (const L of ways) { why = await this.call(L, patience); if (why === true) return true; if (why) break; }
      this.state = why ? 'refused' : 'nohelper'; this.why = why || ''; return false; } finally { this.calling = false; }
  }
  // True once connected, or what the helper had to say, or '' if nobody answered.
  async call(Line, patience) {
    let line; const answer = await new Promise(done => { const late = setTimeout(() => done(null), patience); const end = x => { clearTimeout(late); done(x); }; try { line = new Line(HELPER); } catch { end(null); return; } line.onmessage = e => end(String(e.data)); line.onerror = line.onclose = () => end(null); });
    if (!answer?.startsWith('wheel ')) { try { line?.close(); } catch { /* never open */ } return answer?.replace(/^none /, '') ?? ''; }
    const drive = this.drive = new Helper(line); this.dev = { close: () => line.close() }; this.name = answer.slice(6); this.state = 'on'; this.sent = null; this.bad = 0; if (line.plays) line.send('hello 2'); // a newer helper then tells where the rim stands
    const lost = why => { if (this.drive !== drive) return; this.drive = this.dev = null; this.state = why ? 'refused' : 'nohelper'; this.why = why; try { line.close(); } catch { /* closed */ } this.onChange?.(); }; line.onerror = null; line.onclose = () => lost(''); line.onmessage = e => { const t = String(e.data); if (/^(none|wheel)/.test(t)) lost(t.replace(/^none /, '')); }; this.onChange?.(); return true;
  }
  async drop(quiet) { const { drive, dev } = this; this.drive = this.dev = null; if (!quiet) this.state = 'none'; if (!drive) return; try { await drive.stop(); await dev.close(); } catch { /* unplugged */ } }
  // One message at a time and at most 400 a second. If one is still on its way the newest force goes out right after it.
  push(f, now = performance.now()) { this.want = f * this.flip; if (this.drive && !this.busy && !this.testing) this.flow(now); }
  // Where forces are played on a thread of their own, the page only hands over what the car did since the last time.
  play(p) { if (!this.drive?.play || this.testing) return; try { this.drive.play({ ...p, way: this.flip }); this.sent = null; } catch { this.onLost?.(); } }
  // Let go at once, whatever is still on its way.
  letGo() { this.want = 0; this.halt = true; if (!this.drive) return; try { Promise.resolve(this.drive.push(0)).catch(() => {}); } catch { /* it is gone */ } this.sent = 0; }
  async flow(now) {
    if (now - this.at < 2.5 || this.want === this.sent && !(now - this.at > this.drive.beat)) return; this.busy = true; this.at = now; const f = this.sent = this.want, d = this.drive;
    try { await d.push(f); if (this.lit !== undefined && now - (this.litAt ?? 0) > 60) { this.litAt = now; await d.lights(this.lit); } this.bad = 0; } catch { if (++this.bad > 30 && this.drive === d) { await this.drop(); this.state = 'failed'; this.why = 'The wheel stopped answering.'; this.onChange?.(); } } this.busy = false;
  }
  async range(deg) { if (!this.drive || this.busy) return null; try { this.busy = true; return await this.drive.range(deg); } catch { return null; } finally { this.busy = false; } }
  // A gentle push to the right, then one to the left: if the wheel answers the other way round, so are the forces from then on. A wheel that is being held or
  // turned by hand does not answer both, and then nothing is changed. `angle` gives the wheel's own angle in degrees. letGo() ends it at once: then the answer is null.
  async test(angle) {
    if (!this.drive || this.testing) return null; this.testing = true; this.halt = false; const wait = ms => new Promise(r => setTimeout(r, ms)), d = this.drive; let moved = 0;
    const nudge = async f => { const a = angle(); for (let i = 0; i < 9; i++) { if (this.halt) throw null; await d.push(f); await wait(20); } const m = angle() - a; await d.push(0); await wait(160); return m; };
    try { while (this.busy) await wait(5); for (const f of [.05, .1, .18, .3, .42]) { const r = await nudge(f), l = await nudge(-f); if (Math.abs(r) > 2 && Math.abs(l) > 2 && r * l < 0) { moved = (r - l) / 2; if (Math.abs(moved) > 3) break; } if (Math.abs(r) > 40 || Math.abs(l) > 40) break; } if (Math.abs(moved) > 3) this.flip = moved > 0 ? 1 : -1; } catch { moved = this.halt ? null : NaN; } finally { try { await d.push(0); } catch { /* unplugged */ } this.testing = false; this.sent = null; } return moved;
  }
}
