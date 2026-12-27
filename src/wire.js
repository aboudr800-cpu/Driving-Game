// What friends' games tell each other many times a second, packed small. Pure functions, so the tests can run them.
import { LANES } from './world.js';

const clamp = (x, a, b) => Math.max(a, Math.min(b, x)), int = (x, k, top) => clamp(Math.round((Number.isFinite(x) ? x : 0) * k), -top, top), S = 32767;
export const CAR = 1, TRAFFIC = 2, PING = 3, PONG = 4, CAR_SIZE = 71, PER = 18, LOOSE = 16, CHUNK = 1150;

// One player's car. `t` is the sender's own clock in milliseconds; `jump` counts the times it was put somewhere else.
export function packCar(car, t, extra) {
  const v = new DataView(new ArrayBuffer(CAR_SIZE)); let i = 0; const u8 = x => v.setUint8(i++, clamp(Math.round(x), 0, 255)), i16 = (x, k) => { v.setInt16(i, int(x, k, S)); i += 2; }, f32 = x => { v.setFloat32(i, x); i += 4; };
  u8(CAR); v.setFloat64(i, t); i += 8; f32(car.pos.x); f32(car.pos.y); f32(car.pos.z); for (const k of ['x', 'y', 'z', 'w']) i16(car.quat[k], S); for (const k of ['x', 'y', 'z']) i16(car.vel[k], 200); for (const k of ['x', 'y', 'z']) i16(car.ang[k], 1000);
  i16(car.facing ?? car.steer, 20000); i16(car.rpm, 2); u8(clamp(car.throttle ?? 0, 0, 1) * 255); u8(clamp(car.gear + 1, 0, 15)); u8((extra.brake ? 1 : 0) | (extra.beams ? 2 : 0) | (extra.near ? 4 : 0) | (extra.radio ? 8 : 0) | (car.grounded ? 16 : 0) | (extra.off ? 32 : 0)); u8(extra.channel ?? 1); u8((extra.jump ?? 0) % 256); u8((car.blip ?? 0) * 255);
  for (const w of car.wheels) v.setInt8(i++, int(w.drop, 800, 127)); i16((car.wheels[0].omega + car.wheels[1].omega) / 2, 60); i16((car.wheels[2].omega + car.wheels[3].omega) / 2, 60); for (const a of [0, 2]) u8(Math.max(car.wheels[a].slide, car.wheels[a + 1].slide) * 255); u8(clamp(car.pedal ?? 0, 0, 1) * 255); u8(clamp(car.window ?? 0, 0, 1) * 255);
  return v.buffer;
}
export function readCar(buf) {
  if (buf.byteLength < CAR_SIZE) return null; const v = new DataView(buf); let i = 1; const u8 = () => v.getUint8(i++), i16 = k => { const x = v.getInt16(i) / k; i += 2; return x; }, f32 = () => { const x = v.getFloat32(i); i += 4; return x; }, o = { t: v.getFloat64(1) }; i = 9;
  o.pos = { x: f32(), y: f32(), z: f32() }; o.quat = { x: i16(S), y: i16(S), z: i16(S), w: i16(S) }; o.vel = { x: i16(200), y: i16(200), z: i16(200) }; o.ang = { x: i16(1000), y: i16(1000), z: i16(1000) };
  o.steer = i16(20000); o.rpm = i16(2); o.throttle = u8() / 255; o.gear = u8() - 1; const f = u8(); Object.assign(o, { brake: !!(f & 1), beams: !!(f & 2), near: !!(f & 4), radio: !!(f & 8), grounded: !!(f & 16), off: !!(f & 32) }); o.channel = u8(); o.jump = u8(); o.blip = u8() / 255;
  o.drop = [0, 0, 0, 0].map(() => v.getInt8(i++) / 800); o.omega = [i16(60), i16(60)]; o.slide = [u8() / 255, u8() / 255]; o.pedal = u8() / 255; o.window = u8() / 255;
  const q = Math.hypot(o.quat.x, o.quat.y, o.quat.z, o.quat.w); return [o.t, o.pos.x, o.pos.y, o.pos.z].every(Number.isFinite) && Math.abs(o.pos.x) < 1e5 && Math.abs(o.pos.y) < 1e5 && Math.abs(o.pos.z) < 1e5 && q > .9 && q < 1.1 ? o : null;
}

// The traffic around one player, split so that each piece fits in one packet and a lost one costs little.
export function packTraffic(list, t, tables) {
  const out = []; let v, i = 0; const done = () => { if (v) out.push(v.buffer.slice(0, i)); v = null; };
  for (const c of list) {
    if (v && i + PER + LOOSE > CHUNK) done(); if (!v) { v = new DataView(new ArrayBuffer(CHUNK)); v.setUint8(0, TRAFFIC); v.setFloat64(1, t); i = 9; }
    const m = c.loose, at = i; v.setUint16(at, c.id); v.setUint8(at + 2, (c.side > 0 ? 8 : 0) | c.lane << 4 | (m ? 64 : 0) | (c.honk > 3.6 ? 128 : 0)); v.setUint8(at + 3, Math.max(0, tables.paints.indexOf(c.paint)) | Math.max(0, tables.loads.indexOf(c.load)) << 4);
    v.setUint8(at + 4, c.signal + 1 | (c.brake > .5 ? 4 : 0) | (c.hazard ? 8 : 0)); v.setFloat32(at + 5, c.s); v.setInt16(at + 9, int(c.lat, 1000, S)); v.setUint16(at + 11, clamp(Math.round(c.v * 500), 0, 65535)); v.setInt8(at + 13, int(c.acc, 12, 127)); v.setUint8(at + 14, clamp(Math.round((c.move + .25) * 200), 0, 250)); v.setUint8(at + 15, clamp(Math.round(c.from * 18), 0, 255)); v.setInt8(at + 16, int(c.slip ?? 0, 500, 127)); v.setUint8(at + 17, tables.kinds.indexOf(c.kind)); i += PER;
    if (m) { v.setFloat32(i, c.x); v.setFloat32(i + 4, c.z); v.setInt16(i + 8, int(Math.atan2(Math.sin(c.yaw), Math.cos(c.yaw)), 10000, S)); v.setInt16(i + 10, int(m.vx, 300, S)); v.setInt16(i + 12, int(m.vz, 300, S)); v.setInt16(i + 14, int(m.w, 2000, S)); i += LOOSE; }
  }
  done(); return out;
}
export function readTraffic(buf, tables) {
  const v = new DataView(buf), list = []; if (buf.byteLength < 9) return null; let i = 9;
  while (i + PER <= buf.byteLength) {
    const a = v.getUint8(i + 2), b = v.getUint8(i + 3), f = v.getUint8(i + 4), c = { id: v.getUint16(i), kind: tables.kinds[v.getUint8(i + 17)], side: a & 8 ? 1 : -1, lane: Math.min(2, a >> 4 & 3), honk: !!(a & 128), paint: tables.paints[b & 15] ?? tables.paints[0], load: tables.loads[b >> 4] ?? tables.loads[0], signal: (f & 3) - 1, brake: f & 4 ? 1 : 0, hazard: !!(f & 8), s: v.getFloat32(i + 5), lat: v.getInt16(i + 9) / 1000, v: v.getUint16(i + 11) / 500, acc: v.getInt8(i + 13) / 12, move: v.getUint8(i + 14) / 200 - .25, from: v.getUint8(i + 15) / 18, slip: v.getInt8(i + 16) / 500, loose: null };
    i += PER; if (a & 64) { if (i + LOOSE > buf.byteLength) break; c.loose = { x: v.getFloat32(i), z: v.getFloat32(i + 4), yaw: v.getInt16(i + 8) / 10000, vx: v.getInt16(i + 10) / 300, vz: v.getInt16(i + 12) / 300, w: v.getInt16(i + 14) / 2000 }; i += LOOSE; if (!(Math.abs(c.loose.x) < 1e5 && Math.abs(c.loose.z) < 1e5)) continue; }
    if (c.kind && Math.abs(c.s) < 1e6 && Math.abs(c.lat) < 20 && LANES[c.lane]) list.push(c);
  }
  return { t: v.getFloat64(1), list };
}

// Room codes: no letters or digits that are easily mixed up when read out loud.
const LETTERS = 'ABCDEFGHJKLMNPQRSTUVWXYZ23456789';
export const newCode = (random = n => crypto.getRandomValues(new Uint8Array(n))) => [...random(6)].map(b => LETTERS[b % 32]).join('');
export const cleanCode = s => { const m = String(s).match(/[?&#]room=([\w-]+)/i); return (m ? m[1] : String(s)).toUpperCase().replace(/O/g, '0').replace(/[^A-Z0-9]/g, '').replace(/0/g, '').replace(/[1I]/g, '').slice(0, 6); };
export const cleanName = s => String(s ?? '').replace(/[\p{C}]/gu, '').replace(/\s+/g, ' ').trim().slice(0, 18);
