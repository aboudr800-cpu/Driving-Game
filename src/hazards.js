// The hazard lights as they are seen from outside: an amber glow at each corner of the car, in the lamps it has there. They flash with the relay in the cabin (cabinMotion.js).
import * as T from 'three';
import { flash } from './cabinMotion.js';

// The left side's lamps, front and rear, in the model's own coordinates; the right side's are their mirror image. The race car has none.
export const CORNERS = { m4: [[-.8, .64, -1.85], [-.72, .84, 2.2]], svj: [[-.78, .5, -2.02], [-.7, .72, 2.05]], huracan: [[-.74, .6, -1.86], [-.77, .75, 1.79]], trackhawk: [[-.8, .89, -1.95], [-.72, .98, 2.25]], mclaren: [[-.8, .58, -1.9], [-.72, .75, 1.9]], gt2rs: [[-.76, .61, -1.75], [-.72, .77, 1.98]], nismo: [[-.76, .62, -2.02], [-.58, .77, 2.23]], rx7: [[-.75, .51, -1.68], [-.8, .69, 2.04]], gtd: [[-.82, .67, -1.95], [-.68, .85, 2.25]] };
const AMBER = [1, .4, .035], _p = new T.Vector3(), _f = new T.Vector3(), _e = new T.Vector3();
// `cars`: [{ id, shell }] with their hazard lights on. `dark`: 0 to 1; `now` in seconds. A lamp is seen from its own end of the car and from the side, not through the body.
export function hazards(glows, cars, eye, dark, now) {
  const on = flash(now); if (on < .01) return; for (const { id, shell } of cars) { shell.updateWorldMatrix(true, false); (CORNERS[id] ?? []).forEach((at, rear) => { for (const s of [1, -1]) {
    _p.set(at[0] * s, at[1], at[2]).applyMatrix4(shell.matrixWorld); _e.copy(eye).sub(_p); const far = _e.length(); if (far > 700) continue; _f.set(-s * .55, .05, rear ? 1 : -1).transformDirection(shell.matrixWorld); const see = Math.min(1, Math.max(0, _e.dot(_f) / far * 2.4 + .35)); if (see <= 0) continue;
    const k = on * see * (7 - 4 * dark); glows.add(_p.x, _p.y, _p.z, AMBER[0] * k, AMBER[1] * k, AMBER[2] * k, .36); } }); }
}
// Cars far enough away that their strips are thinner than a dot: one faint spot of light where the cabin is.
export function aglow(glows, models, eye, dark) { if (dark < .2) return; for (const m of models) { const c = m?.leds?.seen; if (!c || m.inside || !m.group.visible) continue; _p.set(0, m.spec.eye[1] - .1, 0).applyMatrix4(m.shell.matrixWorld); const far = _p.distanceTo(eye), k = Math.min(1, Math.max(0, (far - 18) / 14)) * Math.min(1, Math.max(0, (130 - far) / 40)) * .25 * dark; if (k > 0) glows.add(_p.x, _p.y, _p.z, c[0] * k, c[1] * k, c[2] * k, 1.1); } }
