// The mini map in the corner and the full map screen: the land seen from above, the roads, the stations and everybody on them.
const _q = {}, TAU = Math.PI * 2, RUN = 32, clamp = (x, a, b) => Math.max(a, Math.min(b, x)), css = n => '#' + (n & 0xffffff).toString(16).padStart(6, '0');

// The roads as short runs, so only those in view are drawn: { path, x, z, reach, half, tunnel }.
export function runs(world, Path = Path2D) {
  const out = [], roads = world.roads ?? [{ from: 0, n: world.n, loop: true }], wide = i => world.half ? world.half[i] : 17;
  for (const r of roads) { const last = r.loop ? r.n : r.n - 1; for (let a = 0; a < last;) {
    const kind = world.kind[r.from + a] === 1; let b = a + 1; while (b < last && b - a < RUN && (world.kind[r.from + b % r.n] === 1) === kind) b++;
    const path = new Path(), pts = []; let x0 = 1e9, x1 = -1e9, z0 = 1e9, z1 = -1e9; for (let i = a; i <= b; i++) { const p = world.pts[r.from + i % r.n]; pts.push(p); if (i === a) path.moveTo(p.x, p.z); else path.lineTo(p.x, p.z); x0 = Math.min(x0, p.x); x1 = Math.max(x1, p.x); z0 = Math.min(z0, p.z); z1 = Math.max(z1, p.z); }
    out.push({ path, pts, x: (x0 + x1) / 2, z: (z0 + z1) / 2, reach: Math.hypot(x1 - x0, z1 - z0) / 2, half: wide(r.from + a), tunnel: kind, loop: r.loop }); a = b;
  } }
  // The streets of a town that can be driven.
  if (world.gates) for (const [along, at, step] of [[true, -17.5, 230], [false, 3142.5, 184]]) for (let c = at % step - step * 60; c < 6100; c += step) { let pts = []; const end = () => { if (pts.length > 2) { const path = new Path(), a = pts[0], b = pts.at(-1); path.moveTo(a.x, a.z); path.lineTo(b.x, b.z); out.push({ path, pts, x: (a.x + b.x) / 2, z: (a.z + b.z) / 2, reach: Math.hypot(b.x - a.x, b.z - a.z) / 2, half: 6, tunnel: false, loop: false, street: true }); } pts = []; };
    for (let t = -6100; t < (along ? 100 : 6100); t += 24) { const x = along ? c : t, z = along ? t : c; if (Math.abs(x) < 6100 && z > -6100 && z < 0 && world.urban(x, z) > .35 && !(Math.abs(world.road(x, z, _q).lat) < 6)) { pts.push({ x, z }); if (pts.length > 24) { const l = pts.at(-1); end(); pts.push(l); } } else end(); } end(); }
  return out;
}
// Where a friend out of view is shown: on the edge, in the right direction.
export const pin = (x, y, edge) => { const d = Math.hypot(x, y); return d <= edge ? { x, y, off: false } : { x: x / d * edge, y: y / d * edge, off: true }; };

const middle = list => { const l = list.filter(r => r.street), n = l.length; return n ? { x: l.reduce((a, r) => a + r.x, 0) / n, z: l.reduce((a, r) => a + r.z, 0) / n } : null; };

export class Maps {
  // `town` says how much of a town there is at a place, 0 to 1.
  constructor(world, small, big, town = () => 0) {
    Object.assign(this, { world, small, big, town, runs: runs(world), open: false, land: null, view: { zoom: 1, want: 1, x: 0, z: 0, own: false } }); let x0 = 1e9, x1 = -1e9, z0 = 1e9, z1 = -1e9; for (const p of world.pts) { x0 = Math.min(x0, p.x); x1 = Math.max(x1, p.x); z0 = Math.min(z0, p.z); z1 = Math.max(z1, p.z); }
    const canyon = !!world.roads; this.mid = { x: (x0 + x1) / 2, z: (z0 + z1) / 2 }; this.span = Math.max(x1 - x0, z1 - z0) + 1500; this.box = { x: x1 - x0 + 900, z: z1 - z0 + 900 };
    this.places = canyon ? world.pads.map((p, k) => ({ x: p.x, z: p.z, name: k ? 'South station' : 'North station' })) : [{ x: world.pad.x, z: world.pad.z, name: 'Rest area' }]; this.city = middle(this.runs); this.relief();
  }
  // The land from above, lit from the north-west: worked out in small slices, so the game never waits for it.
  async relief(n = 512) {
    const w = this.world, S = this.span, at = w.roads ? (x, z) => w.raw(x, z) : (x, z) => w.terrain(x, z), H = new Float32Array(n * n), image = new ImageData(n, n), rest = () => new Promise(r => setTimeout(r, 4)), X = i => this.mid.x + ((i + .5) / n - .5) * S, Z = j => this.mid.z + ((j + .5) / n - .5) * S, step = S / n;
    for (let j = 0; j < n; j++) { for (let i = 0; i < n; i++) H[j * n + i] = at(X(i), Z(j)); if (j % 6 === 5) await rest(); }
    for (let j = 0; j < n; j++) { for (let i = 0; i < n; i++) {
      const k = j * n + i, h = H[k], dx = (H[j * n + Math.min(n - 1, i + 1)] - H[j * n + Math.max(0, i - 1)]) / (2 * step), dz = (H[Math.min(n - 1, j + 1) * n + i] - H[Math.max(0, j - 1) * n + i]) / (2 * step), lit = clamp(.78 + (dx + dz) * .55, .32, 1.25), up = clamp(h / 700, 0, 1), sea = w.roads && h < 0, town = sea ? 0 : this.town(X(i), Z(j));
      const c = sea ? [22, 46, 62] : [[70 + 70 * up, 74 + 46 * up, 58 + 34 * up], [92, 95, 100]].reduce((a, b) => a.map((v, q) => v + (b[q] - v) * town)); for (let q = 0; q < 3; q++) image.data[k * 4 + q] = c[q] * (sea ? 1 : lit); image.data[k * 4 + 3] = 255; } if (j % 24 === 23) await rest(); }
    const c = document.createElement('canvas'); c.width = c.height = n; c.getContext('2d').putImageData(image, 0, 0); this.land = c; this.drawn = null;
  }
  fit(canvas) { const k = Math.min(2, window.devicePixelRatio || 1), W = Math.round(canvas.clientWidth * k), H = Math.round(canvas.clientHeight * k); if (canvas.width !== W || canvas.height !== H) { canvas.width = W; canvas.height = H; } return { x: canvas.getContext('2d'), W, H, k }; }
  ground(x) { if (this.land) x.drawImage(this.land, this.mid.x - this.span / 2, this.mid.z - this.span / 2, this.span, this.span); }
  roads(x, list, scale, least) { // `least`: how thin a road may get, in pixels
    x.lineCap = x.lineJoin = 'round'; for (const pass of [0, 1]) for (const r of list) { const w = Math.max(least * (r.street ? .3 : r.loop ? 1 : .75), r.half * 2 * scale); x.lineWidth = (w + (pass ? 0 : least * .8)) / scale; x.strokeStyle = pass ? r.tunnel ? '#8d9196' : '#f4f2ea' : '#101215'; x.stroke(r.path); }
  }
  dot(x, px, py, r, color) { x.beginPath(); x.arc(px, py, r, 0, TAU); x.fillStyle = color; x.fill(); x.lineWidth = r * .38; x.strokeStyle = '#fff'; x.stroke(); }
  arrow(x, px, py, turn, r, color = '#ff5a2c', rim = '#fff') { x.save(); x.translate(px, py); x.rotate(turn); x.beginPath(); x.moveTo(0, -r * 1.25); x.lineTo(r * .85, r); x.lineTo(0, r * .5); x.lineTo(-r * .85, r); x.closePath(); x.fillStyle = color; x.strokeStyle = rim; x.lineWidth = r * .3; x.lineJoin = 'round'; x.stroke(); x.fill(); x.restore(); }
  pump(x, px, py, r) { x.fillStyle = '#a5160f'; x.beginPath(); x.roundRect(px - r, py - r, 2 * r, 2 * r, r * .35); x.fill(); x.fillStyle = '#fff'; x.fillRect(px - r * .5, py - r * .6, r * .7, r * 1.25); x.fillStyle = '#a5160f'; x.fillRect(px - r * .36, py - r * .44, r * .42, r * .36); x.strokeStyle = '#fff'; x.lineWidth = r * .16; x.beginPath(); x.moveTo(px + r * .2, py); x.lineTo(px + r * .5, py); x.lineTo(px + r * .5, py - r * .5); x.stroke(); }

  // Where a race ends.
  flag(x, px, py, r) { x.save(); x.translate(px, py); x.beginPath(); x.roundRect(-r, -r, 2 * r, 2 * r, r * .3); x.fillStyle = '#fff'; x.fill(); x.clip(); x.fillStyle = '#111'; const c = r / 2; for (let i = 0; i < 4; i++) for (let j = 0; j < 4; j++) if (i + j & 1) x.fillRect(-r + i * c, -r + j * c, c, c); x.restore(); x.lineWidth = r * .16; x.strokeStyle = '#ff5a2c'; x.beginPath(); x.roundRect(px - r, py - r, 2 * r, 2 * r, r * .3); x.stroke(); }

  // `me` is { x, z, yaw, look, speed }, where `look` is the way the camera faces: that is up on the map, `others` a list of { x, z, yaw, name, color }. Only the road, in white, seen at a slant with the car a little below the middle, as if it lay on the ground ahead.
  mini(me, others) {
    const { x, W, H, k } = this.fit(this.small); if (!W) return; const R = W / 2, want = 1 + Math.min(1, Math.abs(me.speed ?? 0) / 60); this.zoom = (this.zoom ?? want) + (want - (this.zoom ?? want)) * .05; const reach = 330 * this.zoom, look = me.look ?? me.yaw, c = Math.cos(look), s = Math.sin(look), foot = R * 1.2;
    const flat = (px, pz, out) => { const dx = px - me.x, dz = pz - me.z, side = (dx * c - dz * s) / reach, on = Math.max(-.62, -(dx * s + dz * c) / reach), w = 1 / (1 + on * .62); out.w = w; out.x = R + side * R * 1.25 * w; out.y = foot - on * R * 1.75 * w; return out; };
    x.setTransform(1, 0, 0, 1, 0, 0); x.clearRect(0, 0, W, H); x.save(); x.beginPath(); x.arc(R, R, R - 2 * k, 0, TAU); x.clip(); const P = {}, Q = {}, wide = R * .062;
    // Each run of road is one ribbon, narrower as it goes away, on a soft shadow that keeps it readable over bright ground.
    // Streets are only shown to somebody who is in among them; from the road, a town would be a net of lines nobody can turn into.
    const w = this.world, road = this.city && w.road(me.x, me.z, _q), inside = this.city && !(Math.abs(road.lat) < w.half[road.i] + 14) && w.urban(me.x, me.z) > .25;
    const near = this.runs.filter(r => (inside || !r.street) && Math.hypot(r.x - me.x, r.z - me.z) < reach * 1.9 + r.reach), ribbon = (r, more) => { const L = [], M = []; for (let i = 0; i < r.pts.length; i++) { const p = r.pts[i], a = r.pts[Math.max(0, i - 1)], b = r.pts[Math.min(r.pts.length - 1, i + 1)]; if ((p.x - me.x) * s + (p.z - me.z) * c > reach * .6) { if (L.length) break; continue; } flat(p.x, p.z, P); flat(a.x, a.z, Q); const ax = Q.x, ay = Q.y; flat(b.x, b.z, Q); let nx = -(Q.y - ay), ny = Q.x - ax; const l = Math.hypot(nx, ny) || 1, h = (wide * (r.loop ? 1 : .78) * P.w + more) / 2; nx *= h / l; ny *= h / l; L.push(P.x + nx, P.y + ny); M.push(P.x - nx, P.y - ny); }
      if (L.length < 4) return; x.moveTo(L[0], L[1]); for (let i = 2; i < L.length; i += 2) x.lineTo(L[i], L[i + 1]); for (let i = M.length - 2; i >= 0; i -= 2) x.lineTo(M[i], M[i + 1]); x.closePath(); };
    for (const [more, color] of [[3 * k, '#0006'], [0, '#fff']]) for (const under of [true, false]) { x.beginPath(); for (const r of near) if (r.tunnel === under) ribbon(r, more); x.fillStyle = more ? color : under ? '#c9ced4' : color; x.fill('nonzero'); }
    const fade = x.createRadialGradient(R, R, R * .62, R, R, R * .98); fade.addColorStop(0, '#000'); fade.addColorStop(1, '#0000'); x.globalCompositeOperation = 'destination-in'; x.fillStyle = fade; x.fillRect(0, 0, W, H); x.globalCompositeOperation = 'source-over'; x.restore();
    const put = o => { flat(o.x, o.z, P); const p = pin(P.x - R, P.y - R, R - 11 * k); p.x += R; p.y += R; return p; };
    x.beginPath(); x.arc(R, R, R - 2 * k, 0, TAU); x.lineWidth = 1.5 * k; x.strokeStyle = '#ffffff70'; x.stroke();
    for (const p of this.places) { const q = put(p); this.pump(x, q.x, q.y, 7.5 * k); } if (this.finish) { const q = put(this.finish); this.flag(x, q.x, q.y, 8 * k); }
    for (const o of others) { const q = put(o); if (q.off) this.dot(x, q.x, q.y, 5 * k, o.color); else this.arrow(x, q.x, q.y, look - o.yaw, 7 * k, o.color); }
    this.arrow(x, R, foot, look - me.yaw, 9.5 * k, '#fff', '#1b1f24'); const n = { x: R + Math.sin(look) * (R - 11 * k), y: R - Math.cos(look) * (R - 11 * k) }; x.font = `700 ${14 * k}px Barlow, sans-serif`; x.textAlign = 'center'; x.textBaseline = 'middle'; x.fillStyle = '#fff'; x.strokeStyle = '#0009'; x.lineWidth = 3 * k; x.strokeText('N', n.x, n.y); x.fillText('N', n.x, n.y);
  }
  // The city's blocks as one shape, with its streets left open between them, and how far it reaches.
  blocks(Path = Path2D) {
    const w = this.world, path = new Path(), X = 230, Z = 184, ox = w.roads ? -17.5 : 17.5, oz = 3142.5 % Z, H = 9, b = this.box, m = this.mid, on = (x, z) => this.town(x, z) > .4 && !(w.roads && w.raw(x, z) < 1); let n = 0, sx = 0, sz = 0;
    for (let x = Math.floor((m.x - b.x / 2 - ox) / X) * X + ox; x < m.x + b.x / 2; x += X) for (let z = Math.floor((m.z - b.z / 2 - oz) / Z) * Z + oz; z < m.z + b.z / 2; z += Z) { const cx = x + X / 2, cz = z + Z / 2; if (!on(cx, cz) || [[.2, .2], [.8, .2], [.2, .8], [.8, .8]].some(([a, c]) => !on(x + X * a, z + Z * c) || Math.abs(w.road(x + X * a, z + Z * c, _q).lat) < 40)) continue;
      const k = Math.abs(Math.round(cx * 7 + cz * 13)) % 3; for (const [a, c, d, e] of k === 0 ? [[0, 0, 1, 1]] : k === 1 ? [[0, 0, .48, 1], [.52, 0, 1, 1]] : [[0, 0, 1, .47], [0, .53, .48, 1], [.52, .53, 1, 1]]) { const wide = X - 2 * H, deep = Z - 2 * H; path.rect(x + H + a * wide, z + H + c * deep, (d - a) * wide, (e - c) * deep); } n++; sx += cx; sz += cz; }
    return { path, n, x: sx / (n || 1), z: sz / (n || 1) };
  }
  // Closer or further away: `by` doublings. With `at`, a place on the canvas from 0 to 1, what lies there stays put; otherwise the map closes in on you.
  closer(by, at) {
    const v = this.view, was = v.want; v.want = clamp(was * 2 ** by, 1, 16); if (at) { const f = this.frame; if (f) { v.own = true; const px = (at.x - .5) * f.W, pz = (at.y - .5) * f.H, a = f.z0 * was, b = f.z0 * v.want; v.x += px / a - px / b; v.z += pz / a - pz / b; } } if (v.want === 1) v.own = false;
  }
  drag(dx, dy) { const v = this.view, f = this.frame; if (!f || v.want <= 1) return; v.own = true; v.x -= dx * f.k0 / (f.z0 * v.zoom); v.z -= dy * f.k0 / (f.z0 * v.zoom); }
  // The whole map, north up, with names.
  full(me, others) {
    const { x, W, H, k } = this.fit(this.big); if (!W) return; const v = this.view, m = 30 * k, z0 = Math.min((W - m) / this.box.x, (H - m) / this.box.z); this.frame = { W, H, z0, k0: W / this.big.clientWidth }; this.city_ ??= this.blocks();
    v.zoom *= (v.want / v.zoom) ** .22; if (Math.abs(v.zoom / v.want - 1) < .002) v.zoom = v.want; if (!v.own) { v.x = me.x; v.z = me.z; }
    const z = z0 * v.zoom, room = (mid, size, seen, at) => { const free = Math.max(0, (size - seen) / 2); return clamp(at, mid - free, mid + free); }, cx = room(this.mid.x, this.box.x + m / z0, W / z, v.x), cz = room(this.mid.z, this.box.z + m / z0, H / z, v.z); if (v.own && v.zoom === v.want) { v.x = cx; v.z = cz; }
    const X = p => W / 2 + (p - cx) * z, Z = p => H / 2 + (p - cz) * z, key = [W, H, !!this.land, z.toFixed(5), cx.toFixed(1), cz.toFixed(1)].join();
    if (this.drawn !== key) { this.drawn = key; const c = this.still ??= document.createElement('canvas'); if (c.width !== W || c.height !== H) { c.width = W; c.height = H; } const y = c.getContext('2d'); y.setTransform(1, 0, 0, 1, 0, 0); y.fillStyle = '#16191d'; y.fillRect(0, 0, W, H); y.setTransform(z, 0, 0, z, W / 2 - cx * z, H / 2 - cz * z); y.imageSmoothingQuality = 'high'; this.ground(y);
      if (this.city_.n) { y.lineJoin = 'round'; y.strokeStyle = '#33383f'; y.lineWidth = Math.max(26, 3 * k / z); y.stroke(this.city_.path); y.fillStyle = '#8d959f'; y.fill(this.city_.path); } this.roads(y, this.runs.filter(r => !r.street), z, (4 + Math.min(4, v.zoom - 1)) * k); }
    x.drawImage(this.still, 0, 0); const word = (s, px, py, size, color = '#fff') => { if (px < -20 * k || px > W + 20 * k || py < -20 * k || py > H + 20 * k) return; x.font = `700 ${size * k}px Barlow, sans-serif`; const half = x.measureText(s).width / 2 + 6 * k; px = clamp(px, half, W - half); x.textAlign = 'center'; x.textBaseline = 'middle'; x.lineWidth = 4 * k; x.lineJoin = 'round'; x.strokeStyle = '#000c'; x.strokeText(s, px, py); x.fillStyle = color; x.fillText(s, px, py); };
    if (this.city_.n && v.zoom < 5) word('City', X(this.city_.x), Z(this.city_.z), 19);
    for (const p of this.places) { this.pump(x, X(p.x), Z(p.z), 11 * k); word(p.name, X(p.x), Z(p.z) + 23 * k, 16); } if (this.finish) { const f = this.finish; this.flag(x, X(f.x), Z(f.z), 11 * k); word('Finish', X(f.x), Z(f.z) + 23 * k, 16); }
    for (const o of others) { this.arrow(x, X(o.x), Z(o.z), -o.yaw, 9 * k, o.color); word(o.name, X(o.x), Z(o.z) - 22 * k, 15); }
    this.arrow(x, X(me.x), Z(me.z), -me.yaw, 12 * k, this.mine); word('You', X(me.x), Z(me.z) - 26 * k, 16);
  }
  // Called every frame of the drive.
  update(now, on, me, others) {
    this.small.hidden = !on || this.open; this.big.parentElement.hidden = !this.open; if (now - (this.at ?? 0) < 15) return; this.at = now; if (this.open) this.full(me(), others()); else if (on) this.mini(me(), others());
  }
}
export { css };
