// The guided setup of a steering wheel: its steps, what counts as done, what it leaves alone, and the moments in which it moves the wheel.
import test from 'node:test';
import assert from 'node:assert/strict';
import { BASES, baseOf, hint, kept, LAST, levels, Motion, progress, software, SORTS, STEPS, usual, WAIT, WIDE } from '../src/wheelSetup.js';
import { CONTROLS, Guard, WHEEL_DEFAULTS } from '../src/wheel.js';
import { Rim } from '../src/rim.js';
import { Force } from '../src/force.js';

const state = more => ({ saved: kept(null), id: 'alpha', most: 15, nm: 8, on: false, helper: true, sure: false, span: 900, sets: null, gas: null, brake: null, clutch: null, ...more });
test('the steps are ticked by what is so, in the order of the page', () => {
  const p = progress(state()); assert.deepEqual(p.steps.map(s => s.id), STEPS.map(s => s[0])); assert.equal(p.next, 'base'); assert.ok(p.steps.every(s => !s.done));
  const saved = kept({ base: true, turn: true }), q = progress(state({ saved, on: true, sure: true, gas: {}, brake: {} })); assert.deepEqual(q.left, ['force']); assert.equal(q.next, 'force'); assert.equal(q.steps[2].note, '900°, matched'); assert.equal(q.steps[1].note, 'Helper found your wheel'); assert.equal(q.steps[3].note, 'Gas and brake');
  const all = state({ saved: kept({ base: true, turn: true, force: true, drive: true }), on: true, sure: true, gas: {}, brake: {}, clutch: {} }); assert.ok(progress(all).steps.every(s => s.done)); assert.equal(progress(all).next, 'drive');
  assert.ok(!progress({ ...all, on: false }).steps[1].done, 'without the helper there is no force, whatever was once checked'); assert.ok(!progress({ ...all, on: false }).steps[5].done); assert.ok(!progress({ ...all, brake: null }).steps[3].done); assert.ok(progress(state({ sets: 900 })).steps[2].done, 'the game set the rotation itself');
});
test('players from before the setup keep everything: nothing is ticked that nobody confirmed, and odd saved values do no harm', () => {
  for (const x of [undefined, null, 5, 'yes', [], { base: 'true', check: 7 }]) assert.deepEqual(kept(x), { base: false, turn: false, force: false, drive: false, check: '' });
  const old = { ...WHEEL_DEFAULTS, wheelNm: 11.5, wheelMost: 18, wheelSpan: 1080 }, was = JSON.stringify(old), p = progress(state({ saved: kept(old.wheelSetup), most: old.wheelMost, nm: old.wheelNm, span: old.wheelSpan, on: true, sure: true, gas: {}, brake: {} })); assert.equal(JSON.stringify(old), was); assert.deepEqual(p.left, ['base', 'turn', 'force']); assert.equal(p.steps[4].note, '11.5 N·m');
});
test('Simagic bases are told apart by name, and unknown ones are not guessed', () => {
  for (const [name, id] of [['SIMAGIC Alpha', 'alpha'], ['SIMAGIC Alpha Mini', 'mini'], ['SIMAGIC Alpha Ultimate', 'ultimate'], ['Simagic Alpha EVO', 'evo'], ['Simagic Alpha EVO Sport', 'sport'], ['Simagic Alpha EVO Pro', 'evopro'], ['Simagic Alpha EVO Ultra', null], ['G29 Driving Force', 'other'], ['', null]]) assert.equal(baseOf(name), id, name);
  assert.equal(baseOf('Wheel (Vendor: 0483 Product: 0522)', true), null); assert.equal(BASES.find(b => b[0] === 'alpha')[2], 15); for (const [id] of BASES) for (const [name, , value, x] of software(id)) assert.ok(name && value && x >= 0 && x <= 1);
});
test('strengths fit the base, and a rotation close to a usual one is that one', () => {
  assert.deepEqual(levels(15).map(l => l.nm), [5, 8, 12]); assert.deepEqual(levels(23).map(l => l.nm), [5, 8, 12]); for (const most of [2, 2.5, 4, 9, 10, 12, 18, 25]) { const l = levels(most); assert.ok(l.length >= 1 && l.every((x, i) => x.nm > 0 && x.nm <= most && (!i || x.nm > l[i - 1].nm)), `${most}: ${l.map(x => x.nm)}`); }
  assert.equal(usual(null), null); assert.equal(usual(880), 900); assert.equal(usual(920), 900); assert.equal(usual(550), 540); assert.equal(usual(1200), 1200); assert.equal(hint(84).text, '6° to go'); assert.ok(hint(90.4).good); assert.ok(!hint(95).good); assert.ok(hint(-60).way);
});
test('every control has its place among the buttons, once', () => { const all = SORTS.flatMap(s => s[1]); assert.equal(new Set(all).size, all.length); assert.deepEqual([...all].sort(), CONTROLS.map(c => c[0]).sort()); });

// A rim on a motor with the delays of a real one. `sign` -1: it takes forces the wrong way round. `hands`: how firmly it is held at `want` degrees, both of which may change with time (seconds).
function ride(kind, { sign = 1, nm = 8, delay = 18, J = .05, hands = () => 0, want = () => 0, a = 0, seconds = 12, most = 15, stop = 0 } = {}) {
  const guard = new Guard(), rim = new Rim(), get = k => WHEEL_DEFAULTS[k]; let flip = 1, v = 0, tq = 0, sent = 0, early = 0, top = 0, far = 0, hard = 0, after = 0, seen = a, speed = 0, end = null; rim.lag = .018; const m = new Motion(kind, { guard, nm, most, turned: () => { flip = -flip; } }), out = [], into = [];
  for (let ms = 0; ms < seconds * 1000; ms++) {
    if (ms % 4 === 0) { into.push([ms + delay / 2, a]); while (into[0]?.[0] <= ms) { const x = into.shift()[1]; speed += ((x - seen) / .004 - speed) * .4; seen = x; } if (stop && ms === stop) m.stop(); const x = m.tick(.004, .004, seen, speed, sent); if (m.result) end ??= ms; const f = x.pulls ? rim.update(.004, x.pull, seen, speed, m.hold(get)) : (x.force ?? 0) * most; sent = m.result ? 0 : f; out.push([ms + delay / 2, sent * sign * flip]); if (m.phase !== 'run') early = Math.max(early, Math.abs(sent)); hard = Math.max(hard, Math.abs(sent)); }
    while (out[0]?.[0] <= ms) tq = out.shift()[1]; const h = hands(ms / 1000); v += (tq - h * 4 * (a - want(ms / 1000)) / 57.3 - h * .25 * v - Math.tanh(v * 8) * .12) / J * .001; a += v * .0573; top = Math.max(top, Math.abs(v * 57.3)); far = Math.max(far, Math.abs(a)); if (end !== null && ms > end + delay) after = Math.max(after, Math.abs(tq)); }
  return { m, guard, flip, a, top, far, hard, early, after, end };
}
test('the check moves nothing at first, then finds out which way the wheel pushes, gently', () => {
  for (const sign of [1, -1]) for (const J of [.03, .065]) for (const delay of [12, 30]) { const r = ride('check', { sign, J, delay }); assert.equal(r.m.result, 'sure', `${sign} ${J} ${delay}`); assert.equal(r.flip, sign); assert.equal(r.early, 0); assert.equal(r.after, 0); assert.ok(r.end > WAIT * 1000, `${r.end}`); assert.ok(r.hard <= 2.01, `${r.hard} N·m`); assert.ok(r.top < 450, `${r.top} degrees a second`); assert.ok(r.guard.lag > .008 && r.guard.lag < .06); }
});
test('neither begins while the wheel is still being turned, and both give up in the end', () => {
  const turning = { hands: () => 3, want: t => 90 * Math.sin(t * 6) }; for (const kind of ['check', 'feel']) { const r = ride(kind, { ...turning, seconds: 26 }); assert.equal(r.m.result, 'unsure'); assert.equal(r.hard, 0, kind); }
  const far = ride('feel', { a: 140, hands: () => 1, want: () => 140, seconds: 8 }); assert.equal(far.m.phase, 'still'); assert.equal(far.hard, 0);
});
test('the pull to the middle comes up slowly, is as strong as was asked and no stronger, and lets a wheel that is let go swing back gently', () => {
  for (const nm of [3, 8, 12, 15]) for (const delay of [12, 30]) {
    const slow = { nm, delay, hands: t => t < 9 ? 8 : 0, want: t => t < 5 ? 0 : Math.min(70, (t - 5) * 60) }, r = ride('feel', { ...slow, seconds: 14 }); assert.equal(r.m.result, null, `${nm} ${delay} ${r.m.result}`); assert.equal(r.early, 0); assert.ok(r.hard > nm * .6 && r.hard <= nm + .01, `${r.hard} of ${nm} N·m`); assert.ok(Math.abs(r.a) < 8, `it ends near the middle: ${r.a}`); assert.ok(r.top < 700, `${nm} N·m, ${delay} ms: ${r.top} degrees a second`);
    const soon = ride('feel', { nm, delay, hands: () => 8, want: () => 25, a: 25, seconds: WAIT + .7 }); assert.ok(soon.hard < nm * .25, `half a second in it is still light: ${soon.hard}`);
  }
  const done = ride('feel', { hands: () => 2, seconds: WAIT + LAST + 3 }); assert.equal(done.m.result, 'done'); assert.equal(done.after, 0);
});
test('a wheel that pushes away from the middle is let go of before it gets anywhere', () => {
  for (const nm of [5, 8, 12, 15]) for (const J of [.03, .065]) for (const hold of [0, .15]) { const r = ride('feel', { sign: -1, nm, J, a: 6, hands: () => hold }); assert.equal(r.m.result, 'fast', `${nm} ${J} ${hold}`); assert.equal(r.after, 0); assert.ok(r.far < 420, `${nm} N·m, ${J}: ${r.far} degrees`); assert.ok(r.top < 700, `${r.top} degrees a second`); }
});
test('stopping is at once, and nothing comes after it', () => {
  for (const kind of ['check', 'feel']) { const r = ride(kind, { stop: 3600, hands: () => 1, want: () => 15, a: 15 }); assert.equal(r.m.result, 'stopped'); assert.equal(r.after, 0); assert.deepEqual(r.m.tick(.004, .004, 50, 0), { force: 0 }); }
  const m = new Motion('feel', { nm: 5 }); m.now = 5; m.phase = 'run'; m.want = 12; for (let i = 0; i < 50; i++) m.tick(.01, .01, 0, 0); assert.ok(m.now < 7.1 && m.now > 6.9, 'heavier bit by bit'); m.want = 4; m.tick(.01, .01, 0, 0); assert.equal(m.now, 4, 'lighter at once'); assert.ok(WIDE > 0);
});
test('the test of the older kind can be cut short too, and then says nothing about the wheel', async () => {
  const f = new Force(), sent = []; f.drive = { push: async x => { sent.push(x); }, stop: async () => {} }; f.flip = -1; setTimeout(() => f.letGo(), 50); let a = 0; assert.equal(await f.test(() => a += 5), null); assert.equal(f.flip, -1); assert.equal(sent.at(-1), 0); assert.ok(sent.length < 8, `${sent.length}`); assert.equal(f.testing, false);
});
