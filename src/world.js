// The test track as pure maths: the physics, the tests and the graphics all read from here.
import { CatmullRomCurve3, Vector3 } from 'three';

export const HALF_ROAD = 9.6;   // four lanes plus shoulders
export const RAIL = 10.3;       // guardrail distance from the centre line
export const PAD = { x: 0, z: 0, r: 80 };
const REACH = 72, CELL = 36;

const smooth = (a, b, x) => { const t = Math.min(1, Math.max(0, (x - a) / (b - a))); return t * t * (3 - 2 * t); };

export class World {
  constructor() {
    const pts = [
      [560, 2, 260], [610, 5, 0], [560, 14, -270], [350, 22, -400], [90, 24, -330], [-130, 18, -400],
      [-390, 12, -390], [-590, 6, -210], [-540, 3, 40], [-610, 2, 250], [-420, 1, 410], [-100, 1, 380], [250, 1, 420],
    ].map(p => new Vector3(...p));
    const curve = new CatmullRomCurve3(pts, true, 'centripetal');
    curve.arcLengthDivisions = 2000;
    this.length = curve.getLength();
    const n = this.n = Math.round(this.length / 4);
    this.pts = curve.getSpacedPoints(n).slice(0, n);
    this.dir = this.pts.map((p, i) => {
      const a = this.pts[(i + n - 1) % n], b = this.pts[(i + 1) % n], l = Math.hypot(b.x - a.x, b.z - a.z);
      return { x: (b.x - a.x) / l, z: (b.z - a.z) / l };
    });
    // Curves lean inwards a little, like a real highway.
    const turn = this.dir.map((d, i) => { const e = this.dir[(i + 1) % n]; return d.z * e.x - d.x * e.z; });
    this.bank = turn.map((_, i) => {
      let s = 0; for (let k = -10; k <= 10; k++) s += turn[(i + k + n) % n];
      return Math.max(-.06, Math.min(.06, s / 21 * 3));
    });
    this.grid = new Map();
    this.pts.forEach((p, i) => {
      const r = Math.ceil((REACH + 4) / CELL), cx = Math.floor(p.x / CELL), cz = Math.floor(p.z / CELL);
      for (let a = -r; a <= r; a++) for (let b = -r; b <= r; b++) {
        const k = (cx + a) * 4096 + cz + b;
        if (!this.grid.has(k)) this.grid.set(k, []);
        this.grid.get(k).push(i);
      }
    });
    // The rail runs along the outside of the loop only; the infield is open.
    let area = 0; this.pts.forEach((p, i) => { const q = this.pts[(i + 1) % n]; area += p.x * q.z - q.x * p.z; });
    this.outer = area < 0 ? 1 : -1;
  }

  // Closest road point: lat is metres to the right of the centre line (Infinity when far away).
  road(x, z, out = {}) {
    out.lat = Infinity;
    const list = this.grid.get(Math.floor(x / CELL) * 4096 + Math.floor(z / CELL));
    if (!list) return out;
    let best = Infinity, bi = 0;
    for (const i of list) { const p = this.pts[i], d = (p.x - x) ** 2 + (p.z - z) ** 2; if (d < best) { best = d; bi = i; } }
    if (best > REACH * REACH) return out;
    const n = this.n, p0 = this.pts[bi], d0 = this.dir[bi];
    const i = (x - p0.x) * d0.x + (z - p0.z) * d0.z >= 0 ? bi : (bi + n - 1) % n, j = (i + 1) % n;
    const a = this.pts[i], b = this.pts[j], ex = b.x - a.x, ez = b.z - a.z;
    const t = Math.min(1, Math.max(0, ((x - a.x) * ex + (z - a.z) * ez) / (ex * ex + ez * ez)));
    let dx = this.dir[i].x * (1 - t) + this.dir[j].x * t, dz = this.dir[i].z * (1 - t) + this.dir[j].z * t;
    const l = Math.hypot(dx, dz); dx /= l; dz /= l;
    out.i = i; out.dx = dx; out.dz = dz;
    out.lat = (x - a.x - ex * t) * -dz + (z - a.z - ez * t) * dx;
    out.bank = this.bank[i] * (1 - t) + this.bank[j] * t;
    out.y = a.y * (1 - t) + b.y * t;
    return out;
  }

  terrain(x, z) {
    const r = Math.hypot(x, z);
    const roll = 3 + 2.2 * Math.sin(x * .013 + 1) * Math.cos(z * .016) + 1.1 * Math.sin(x * .031 + z * .027);
    const ridge = Math.abs(Math.sin(x * .0042 + 1.3) * Math.cos(z * .0051 - .4) + .45 * Math.sin(x * .011 - z * .009));
    return roll * smooth(PAD.r + 2, PAD.r + 70, r) + smooth(760, 1500, r) * (60 + 230 * ridge);
  }

  // Ground height and grip at a point.
  sample(x, z, out = {}) {
    const q = this.road(x, z, out), a = Math.abs(q.lat);
    if (a === Infinity) out.h = this.terrain(x, z);
    else {
      const road = q.y + Math.max(-HALF_ROAD, Math.min(HALF_ROAD, q.lat)) * q.bank;
      const k = smooth(HALF_ROAD + 2, REACH - 4, a);
      out.h = road * (1 - k) + (k ? this.terrain(x, z) * k : 0);
    }
    out.paved = a < HALF_ROAD || Math.hypot(x - PAD.x, z - PAD.z) < PAD.r;
    return out;
  }

  normal(x, z, out) {
    const e = .35, s = this._s ??= {};
    const hx = this.sample(x + e, z, s).h - this.sample(x - e, z, s).h;
    const hz = this.sample(x, z + e, s).h - this.sample(x, z - e, s).h;
    return out.set(-hx / (2 * e), 1, -hz / (2 * e)).normalize();
  }

  // Depth past the guardrail and the direction that pushes back onto the road.
  rail(x, z, out) {
    const q = this.road(x, z, out), side = q.lat * this.outer;
    out.depth = side === Infinity || side === -Infinity ? 0 : Math.max(0, side - RAIL);
    if (out.depth) { out.nx = q.dz * this.outer; out.nz = -q.dx * this.outer; }
    return out;
  }

  spawn(i = 0, lane = 5.5) {
    const p = this.pts[i], d = this.dir[i];
    return { x: p.x - d.z * lane, z: p.z + d.x * lane, yaw: Math.atan2(-d.x, -d.z) };
  }
}
