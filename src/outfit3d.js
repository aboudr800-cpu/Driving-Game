// Puts an outfit (outfit.js) on a RealCar: rims and tires from rimKit.js, the cabin from interior.js, a body kit from kits.js. This file and everything it brings along is fetched the first time a car wears something.
//   const car = await dressCar(model, spec);   everything on, before the car is shown (outfit.js)
//   car.outfit.set(outfit, gl)                 what is here already takes effect at once, so it can follow a slider; the rest as soon as it has come and is ready to be drawn
//   car.outfit.detail(false)                   the light version, for a car in the distance
import * as T from 'three';
import { dressInterior, undress } from './interior.js';
import { CAR, rankAll } from './order.js';
import { STOCK_OUTFIT } from './outfit.js';
import { ready } from './ready.js';
import { trouble } from './stock.js';
import { corner } from './wheelFit.js';

// The rims and the kits have files of their own, which are only fetched for a car that wears some. The game in one single file has neither (vite.config.js).
const shelf = load => { let got = null; return () => got ??= load().catch(e => { got = null; throw e; }); };
const rims = shelf(() => Promise.all([import('./rimKit.js'), import('./tireKit.js')]).then(([kit, tires]) => ({ ...kit, tireReady: tires.tireReady }))), kits = shelf(() => import('./kits.js'));
const ENDS = ['front', 'rear'], same = (a, b) => JSON.stringify(a ?? null) === JSON.stringify(b ?? null);

export function sendFor(id, o) { if (o.kit) kits().then(k => k.loadBodyKit(o.kit)).catch(() => {}); if (o.rims) rims().then(k => { k.loadStyle(o.rims.style); for (const e of ENDS) k.tireReady(o.rims[e].tire); }).catch(() => {}); }

// Which shaders a set of rims needs that no car has worn yet: there are not many, as every finish of a sort is the same shader with other numbers. A car that is on screen has them built before they are put on.
const built = new Set(), sorts = (k, r) => [...new Set([...['face', 'lip', 'barrel', 'bolts', 'caliper'].map(p => r[p] != null && k.finish(r[p]).paint ? 'paint' : 'metal'), 'tire ' + r.front.tire, 'tire ' + r.rear.tire])];

export class Outfit {
  constructor(car) { this.car = car; this.now = STOCK_OUTFIT; this.near = true; this.kit = this.rack = null; this.busy = null; this.next = null; this.gone = false; }
  // Resolves to whether everything asked for is on. While one thing is being got ready, only the last of what is asked for meanwhile is done after it.
  // The body kit is the one thing that cannot be changed on a car that stands there: for that the car is made anew.
  set(outfit, gl = null) {
    this.next = { outfit: outfit ?? STOCK_OUTFIT, gl }; if (this.quick()) return Promise.resolve(true);
    return this.busy ??= (async () => { let ok = true; try { while (this.next && !this.gone) { const { outfit, gl } = this.next; this.next = null; ok = await this.change(outfit, gl); } } catch (e) { console.error('Could not put everything on the car', e); trouble.tell?.(); ok = false; } finally { this.busy = null; } return ok && !this.gone; })();
  }
  // Everything that takes no waiting, which is all of it once a car wears its rims and its trim.
  quick() {
    const { outfit } = this.next, { now, car } = this; if (this.busy || this.gone || this.due(outfit)) return false;
    if (outfit.interior && !car.cabinWear?.on) return false; if (outfit.rims && !(this.rack && this.k.styleOf(outfit.rims.style) && this.rack.corners && sorts(this.k, outfit.rims).every(s => built.has(s)))) return false;
    this.next = null; this.stand(outfit); if (!same(outfit.interior, now.interior)) this.trim(outfit.interior); if (this.rack && !same(outfit.rims, now.rims)) this.rack.set(outfit.rims); this.now = outfit; return true;
  }
  // Whether the kit still has to be hung on. Only a car that was built for one can take it.
  due(outfit) { return !!outfit.kit && !this.kit && this.car.spec.mods.kit === outfit.kit; }
  trim(v, before) { if (!v) { undress(this.car); return Promise.resolve(true); } return dressInterior(this.car, v, this.car.spec.id, before); }
  // While a slider moves, the body goes up and down on its wheels. What the car weighs and where its weight hangs changes when it is let go: main.js then gives the car its new data.
  stand(outfit) { const { car } = this, { spec } = car; car.stand(spec, spec.drop - (outfit.ride - (spec.outfit?.ride ?? 0)) / 1000); }
  async change(outfit, gl) {
    const { car } = this, id = car.spec.id, dead = () => this.gone; let ok = true;
    if (this.due(outfit)) { const k = await kits(), near = this.near || !await k.loadBodyKit(outfit.kit, false), got = near ? await k.loadBodyKit(outfit.kit, true) : true; if (dead()) return false; if (got) this.kit = new k.BodyKit(car, outfit.kit, near); ok &&= got; }
    this.stand(outfit); if (dead()) return false;
    if (!same(outfit.interior, this.now.interior) || outfit.interior && !car.cabinWear?.on) { const fine = await this.trim(outfit.interior, gl && (list => this.prepare(gl, list.map(([g, m]) => new T.Mesh(g, m))))); if (dead()) return false; ok &&= fine; }
    if (outfit.rims ? !same(outfit.rims, this.now.rims) || !this.rack?.corners : this.rack) {
      if (outfit.rims) {
        const k = this.k = await rims(), [st] = await Promise.all([k.loadStyle(outfit.rims.style), ...ENDS.map(e => k.tireReady(outfit.rims[e].tire))]); if (dead()) return false;
        const fresh = sorts(k, outfit.rims).filter(s => !built.has(s)); if (st && gl && fresh.length) await this.tryOn(k, st, outfit.rims, gl); if (dead()) return false; for (const s of fresh) built.add(s);
        if (!this.rack) { this.rack = await k.dress(car, null, id, car.spec.mods); if (dead()) { this.rack.undress(); return false; } this.rack.detail(this.near); }
        const fine = await this.rack.set(outfit.rims); if (dead()) return false; ok &&= !!st && fine;
      } else this.rack.set(null);
    }
    this.now = ok ? outfit : { ...outfit, ...(!car.cabinWear?.on && { interior: null }), ...(!this.rack?.corners && { rims: null }) }; rankAll(car.group, CAR); return ok;
  }
  // One corner out of sight, only to have its shaders built.
  async tryOn(k, st, r, gl) {
    const corners = ENDS.map(end => { const c = new k.RimCorner(end, 'left', this.car.arch); c.set(st, corner(this.car.spec.id, r, end, this.car.spec.mods), { ...r, tire: r[end].tire, stretch: r[end].stretch }); return c; }), all = new T.Group(); all.add(...corners.map(c => c.group)); corners[0].detail(false); await ready({ group: all }, gl); corners.forEach(c => c.dispose());
  }
  async prepare(gl, meshes) { const g = new T.Group(); if (meshes.length) g.add(...meshes); rankAll(g, CAR); await ready({ group: g }, gl); }
  // The calipers take the colour from the Paint page as long as the rims have none of their own.
  look() { if (this.rack?.corners && this.now.rims && this.now.rims.caliper == null) this.rack.set(this.now.rims); }
  // From afar: about a tenth of the triangles. The full kit is only fetched for a car that has been close.
  detail(near) { if (this.near === near) return; this.near = near; this.rack?.detail(near); if (this.kit && !this.kit.detail(near) && !this.gone) kits().then(k => k.loadBodyKit(this.kit.id, near)).then(ok => { if (ok && !this.gone && this.near === near) { this.kit.detail(near); rankAll(this.car.group, CAR); } }).catch(() => {}); }
  // The car one drives is always near, but the wheels behind its body need not be drawn in full, and from the driver's seat none of them. `eye`: the camera, in the world. It takes a little more to change than to stay, so that nothing goes back and forth.
  watch(eye, inside) { const r = this.rack; if (!r?.corners || this.busy) return; const x = _v.copy(eye).applyMatrix4(_m.copy(this.car.group.matrixWorld).invert()).x; for (let i = 0; i < 4; i++) { const beyond = i % 2 ? -x : x, far = r.corners[i].close === false; r.close(i, !(inside || beyond > (far ? .4 : .7))); } }
  dispose() { this.gone = true; this.next = null; if (this.car.cabinWear) undress(this.car); this.rack?.undress(); this.kit?.dispose(); this.rack = this.kit = null; }
}
const _v = new T.Vector3(), _m = new T.Matrix4();
