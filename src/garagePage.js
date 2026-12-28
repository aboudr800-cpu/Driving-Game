// The Garage: everything that can be changed on a car, one section at a time, with the car itself in view beside it. Rims, tires, stance and cabin are an outfit (outfit.js); parts and paint are the player's `mods` and `looks`.
// Whatever is touched goes on the car at once: while a slider moves only the picture follows, and a moment after it is let go the car is refitted, saved and shown to friends (`change` in main.js).
import { CARS, enginesOf, FACTORY, FINISHES as COATS, fit, lightThrough, LOOK, lookOf, MODS, NO_ROOF, STOCK, STRIPES, VOICES } from './cars.js';
import { hasLights } from './cabinLights.js';
import { COLORS, FITTED, MODES } from './cabinState.js';
import { materialsOf, SETS, setFor, wornSet, zonesOf } from './interiors/sets.js';
import DOORS from './doors/list.json' with { type: 'json' };
import { cleanCrew, CREW, LOOKS as SUITS, plainCrew, wornLook } from './driverLook.js';
import { KITS } from './kits/list.js';
import { cleanOutfit, PARTS_HERE, partsOf, RIDE, rideRange, RIM_LIMITS, STOCK_OUTFIT } from './outfit.js';
import { rate, toSixty, tuned } from './rating.js';
import { both, ENDS, flush, fresh, gaps, setup, SETUPS, show, together } from './setups.js';
import { views } from './showcase.js';
import { compare } from './tires.js';
import { cleanRims, corner, limits, stockEnds, TIRES } from './wheelFit.js';

const $ = id => document.getElementById(id), clamp = (x, a, b) => Math.max(a, Math.min(b, x)), esc = s => String(s).replace(/[&<>"]/g, c => `&#${c.charCodeAt(0)};`), hex = n => '#' + (n ?? 0).toString(16).padStart(6, '0'), num = s => parseInt(s.slice(1), 16), same = (a, b) => JSON.stringify(a ?? null) === JSON.stringify(b ?? null), low = s => s[0].toLowerCase() + s.slice(1);
const icon = d => `<svg viewBox="0 0 24 24" aria-hidden="true">${d}</svg>`, pressed = on => `aria-pressed="${!!on}"`;
const ICONS = {
  parts: '<path d="M14.700 6.300a4 4 0 0 1 5-1l-2.600 2.600.5 2 2 .5 2.600-2.600a4 4 0 0 1-5.700 4.700L8.600 20.400a2.100 2.100 0 0 1-3-3l7.900-7.900a4 4 0 0 1 1.200-3.200z" transform="translate(-1.500 0)"/>', rims: '<circle cx="12" cy="12" r="9"/><circle cx="12" cy="12" r="1.800"/><path d="M12 10.200V3M13.700 11.400l6.900-2.200M13.100 13.500l4.200 5.800M10.900 13.500l-4.200 5.800M10.300 11.400L3.400 9.200"/>',
  tires: '<circle cx="12" cy="12" r="9"/><circle cx="12" cy="12" r="5"/><path d="M12 3v2M12 19v2M3 12h2M19 12h2M5.600 5.600L7 7M17 17l1.400 1.400M18.400 5.600L17 7M7 17l-1.400 1.400"/>', stance: '<path d="M4 17.500h16"/><path d="M5.500 16.500 7 7.500M18.500 16.500 17 7.500"/><path d="M9 5.500h6M12 5.500v7M9.700 10.300 12 12.600l2.300-2.300"/>',
  paint: '<path d="M12 3s6.200 6.600 6.200 11.200A6.200 6.200 0 0 1 12 20.500a6.200 6.200 0 0 1-6.200-6.300C5.800 9.600 12 3 12 3z"/><path d="M9 15a3 3 0 0 0 2.600 2.700"/>', interior: '<path d="M8.300 3.800h3.400l1.900 9.400M7.400 6.300l1.900 9.200h7.100a2.200 2.200 0 0 1 2.200 2.200v1.300H8.200a2.300 2.300 0 0 1-2.200-1.800L4.600 8.400a2.300 2.300 0 0 1 1.800-2.700z"/>',
  driver: '<path d="M4.500 13.500a7.500 7.500 0 0 1 15 0v3a3 3 0 0 1-3 3h-6.500l-2.500-3H5.500a1 1 0 0 1-1-1z"/><path d="M19.500 11.500H12a1.800 1.800 0 0 0 0 3.800h7.500"/>',
  tune: '<path d="M4 6.500h7M15 6.500h5M4 12h3M11 12h9M4 17.500h9M17 17.500h3"/><circle cx="13" cy="6.500" r="2"/><circle cx="9" cy="12" r="2"/><circle cx="15" cy="17.500" r="2"/>', car: '<path d="M3 16v-3.200l2.200-1 2.300-3.600A2.400 2.400 0 0 1 9.600 7h5a3 3 0 0 1 2.200 1l3 3.400 1.200 1.200V16h-1.600M9 16h6M3 16h1.400"/><circle cx="6.800" cy="16.200" r="2.100"/><circle cx="17.200" cy="16.200" r="2.100"/>',
};
const SECTIONS = [['parts', 'Upgrades'], ['rims', 'Rims'], ['tires', 'Tires'], ['stance', 'Stance'], ['paint', 'Paint'], ['interior', 'Interior'], ['driver', 'Driver'], ['tune', 'Tuning']].filter(([k]) => PARTS_HERE || k !== 'rims' && k !== 'tires');
const PARTS = [['face', 'Face'], ['lip', 'Lip'], ['barrel', 'Barrel'], ['bolts', 'Bolts'], ['caliper', 'Caliper']], ROWS = [['size', 'Size'], ['width', 'Width'], ['concave', 'Concave'], ['spacing', 'Spacing'], ['camber', 'Camber'], ['stretch', 'Tire stretch'], ['ride', 'Ride height']];
const PAINTS = [0xe9e9e6, 0x9a9da1, 0x2b2e33, 0x0b0c0e, 0xa81118, 0xd9531e, 0xe3b21c, 0x1f5c3a, 0x1b4f9c, 0x4b2a7b], INK = [[0xf2f2ee, 'White'], [0xf2a516, 'Amber'], [0xc9202c, 'Red'], [0x2f7fe0, 'Blue'], [0x2f9d57, 'Green'], [0x8a4fd0, 'Purple'], [0xf07ab0, 'Pink']]; // INK: for the letters on the tires
const RUBBER = { street: ['Good in the rain, easy to read', 'Less grip than the stickier kinds'], semi: ['More grip, quicker steering', 'Weaker in the rain, firmer ride'], track: ['Most grip, sharpest steering', 'Poor in rain and on grass, hard ride'], drift: ['Lets go gently, holds long slides', 'Brakes and corners with less grip'], drag: ['Launches hardest of all', 'Slow steering, weak in corners and rain'] };
// Where the camera goes for each part, and for each part of the cabin.
const CLOSE = ['driver', 'dash', 'three'], SEEN = { engine: 'three', exhaust: 'tail', wing: 'tail', wide: 'three', lowered: 'side', wheels: 'fwheel', splitter: 'front', skirts: 'side', hood: 'high', roof: 'high' }, ROOMS = { main: 'seats', insert: 'seats', belts: 'seats', stitch: 'seats', dash: 'dash', wheel: 'dash', trim: 'dash', carpet: 'floor', roof: 'roof' }, OUTSIDE = ['three', 'side', 'front', 'tail', 'fwheel', 'rwheel'], INSIDE = ['seats', 'dash', 'floor', 'roof', 'three'];

// ---- The card with the car's class and figures. In the Garage it lies along the bottom as a strip, and says how the car drives with everything that is on it, beside the car as it left the factory.
// `quick`: while a slider moves. Timing a run to 60 mph takes a while, so until the hand rests it is reckoned from the last one that was timed.
let run = { t: 0, from: 1 }; const badge = r => `<span class="class" data-class="${r.name}"><i>${r.name}</i><b>${r.score}</b></span>`, sixty = x => clamp((1 / x - 1 / 8) / (1 / 2 - 1 / 8), 0, 1);
export function card(spec, set, quick) {
  const stock = fit(CARS.find(c => c.id === spec.id), STOCK), now = tuned(spec, set), r = rate(now), o = rate(stock), list = Object.fromEntries(compare(now, stock).map(b => [b.id, b])), t0 = toSixty(stock), t = quick && run.t ? run.t * list.launch.now / run.from : toSixty(spec, set); if (!quick || !run.t) run = { t, from: list.launch.now };
  const say = (v, digits = 0) => v.toLocaleString('en-US', { minimumFractionDigits: digits, maximumFractionDigits: digits }), gap = (a, b, digits, up, unit = '') => { const d = +(a - b).toFixed(digits); return d ? `<em class="${d > 0 === up ? 'gain' : 'loss'}">${d > 0 ? '+' : '−'}${say(Math.abs(d), digits)}${unit}</em>` : ''; };
  const bar = (name, v, was, text, d) => `<div class="fig"><p><span>${name}</span><b>${text}</b>${d}</p><i style="--v:${v.toFixed(3)};--s:${was.toFixed(3)}"><u></u></i></div>`, { corner: c, stop: s, sharp: q, slide: l } = list, plain = b => bar(b.name, b.value / 100, b.stock / 100, b.value, gap(b.value, b.stock, 0, true));
  return `<h2>${spec.name.replace(/^(\d{4}) /, '<span>$1 </span>')}</h2><p id="figures">${badge(r)}<small>${r.score !== o.score ? `Stock ${o.score}` : 'Stock'}</small></p><dl>`
    + [['Top speed', say(r.top) + ' mph', gap(r.top, o.top, 0, true)], ['0–60 mph', t.toFixed(2) + ' s', gap(t, t0, 2, false)], ['Power', say(r.hp) + ' hp', gap(r.hp, o.hp, 0, true)], ['Weight', say(r.pounds) + ' lb', gap(r.pounds, o.pounds, 0, false)]].map(([k, v, d]) => `<div><dt>${k}</dt><dd>${d}${v}</dd></div>`).join('') + '</dl><div class="at-home">'
    + Object.entries(r.bars).map(([k, v]) => `<div class="bar"><span>${k}</span><meter min="0" max="10" value="${(v * 10).toFixed(1)}" style="--v:${v.toFixed(3)}"></meter><b>${(v * 10).toFixed(1)}</b></div>`).join('') + '</div><div class="in-bay">'
    + bar('0–60 mph', sixty(t), sixty(t0), t.toFixed(2) + ' s', gap(t, t0, 2, false)) + bar('60–0 mph', s.value / 100, s.stock / 100, Math.round(s.now) + ' ft', gap(Math.round(s.now), Math.round(s.was), 0, false)) + bar('Cornering', c.value / 100, c.stock / 100, c.now.toFixed(2) + ' g', gap(c.now, c.was, 2, true)) + plain({ ...q, name: 'Turn-in' }) + plain(l) + '</div>';
}

// ---- The pages. `p` is the page object below.
const seg = (list, now, key, label) => `<div class="seg" role="group" aria-label="${label}">${list.map(([k, n]) => `<button data-${key}="${k}" ${pressed(k === now)}>${n}</button>`).join('')}</div>`, head = title => `<header class="top"><h2>${title}</h2><button data-back>Back to factory</button></header>`, own = (id, label, value) => `<label class="own" for="${id}">${label}<input type="color" id="${id}" value="${value}"></label>`;
const ends = p => seg([['both', 'Both ends'], ['front', 'Front'], ['rear', 'Rear']], p.end, 'end', 'Which wheels to change'), needs = what => `<div class="needs"><p>${what} go with new rims. Pick a design and it is fitted to this car for you.</p><button class="go" data-sub="rims">Pick rims</button></div>`;
const swatch = (attr, on, fill, name, short) => `<button class="sw" ${attr} ${pressed(on)}${short ? ` aria-label="${name}" title="${name}"` : ''}>${fill}${short ? '' : name}</button>`, dab = c => `<i style="--c:${hex(c)}"></i>`, asIs = '<i class="match"></i>';
const range = p => ({ ...RIM_LIMITS, ride: RIDE, size: { ...RIM_LIMITS.size, min: Math.min(17, stockEnds(p.id).front.size) } });
const slide = (p, [k, name]) => { const { min, max, step } = range(p)[k]; return `<div class="slide" data-k="${k}"><div><label for="s-fit-${k}">${name}</label><output for="s-fit-${k}"></output></div><div class="track"><i class="all"></i><i class="on"></i><i class="no lo"></i><i class="no hi"></i><i class="end lo"></i><i class="end hi"></i><i class="was"></i><input type="range" id="s-fit-${k}" data-slide="${k}" min="${min}" max="${max}" step="${step}" aria-describedby="w-${k}"></div><p class="why" id="w-${k}"></p></div>`; };
const photo = (p, s) => { const u = p.shelf?.PICS['cabin-' + s.id]; return u ? `<img src="${u}" alt="" loading="lazy" decoding="async">` : seat(setFor(p.id, s.id)); };
const seat = z => { const c = k => hex(z[k]?.color ?? 0x222224); return `<svg class="seat" viewBox="0 0 120 84" aria-hidden="true"><path fill="${c('dash')}" d="M0 0h120v84H0z"/><path fill="${c('roof')}" d="M0 0h120v13L104 9H16L0 13z"/><path fill="${c('carpet')}" d="M0 70h120v14H0z"/><path fill="${c('trim')}" d="M0 47l22-4v5L0 52zM120 47l-22-4v5l22 4z"/><path fill="${c('main')}" d="M47 13q13-4 26 0l2 13 12 7 4 30 6 13q-3 6-9 6H32q-6 0-9-6l6-13 4-30 12-7z"/><path fill="${c('insert')}" d="M51 29h18l5 9 1 25H45l1-25zM43 67h34l4 11H39z"/><path fill="none" stroke="${c('stitch')}" stroke-width="1.6" stroke-dasharray="3 1.6" d="M49.500 27h21l5.500 10 1 27M49.500 27L44 37l-1 27M41.500 65.500h37"/><path fill="none" stroke="${c('belts')}" stroke-width="4" d="M85 12L79 40 73 66"/></svg>`; };

const PAGES = {
  parts: p => {
    const m = p.mods, kits = PARTS_HERE ? KITS.filter(k => k.car === p.id) : [], kit = kits.find(k => k.id === p.o.kit), out = new Set(kit?.instead);
    return head('Upgrades') + kits.map(k => `<button class="card kit" data-kit="${k.id}" ${pressed(k === kit)}>${p.pic(k.id)}<span><b>${k.name}</b><small>${k.note}</small></span></button><p class="soft">${k === kit ? 'On the car.' : 'Goes on over the car’s own body.'} It takes the place of ${k.instead.map(i => ({ wide: 'the wide body', wing: 'rear wing', skirts: 'side skirts', splitter: 'front splitter' })[i]).join(', ').replace(/, ([^,]+)$/, ' and $1')}.</p>`).join('')
      + `<label class="row">Engine<select id="g-engine">${enginesOf(CARS.find(c => c.id === p.id)).map((e, i) => `<option value="${i}"${i === m.engine ? ' selected' : ''}>${e}</option>`).join('')}</select></label>`
      + (p.id === 'gtd' ? `<label class="row">Engine sound<select id="g-voice">${VOICES.map((e, i) => `<option value="${i}"${i === p.look.voice ? ' selected' : ''}>${e}</option>`).join('')}</select></label>` : '')
      + p.fittable.map(([id, label, note]) => `<label class="part${out.has(id) ? ' out' : ''}"><input type="checkbox" id="g-${id}"${m[id] && !out.has(id) ? ' checked' : ''}${out.has(id) ? ' disabled' : ''}><span>${label}<small>${out.has(id) ? `${kit.name.split(' ')[0]} has its own${m[id] ? '. Yours comes back when you take the kit off' : ''}` : id === 'wheels' && p.rims ? 'Lighter wheels. Your new rims stay on' : note}</small></span></label>`).join('');
  },
  rims: p => head('Rims') + seg([['designs', 'Designs'], ['finish', 'Colors']], p.sheet.rims, 'sheet', 'Designs or colors') + (p.sheet.rims === 'designs' ? designs(p) : p.rims ? colors(p) : needs('Colors')),
  tires: p => {
    const r = p.rims; if (!r) return head('Tires') + needs('Tires'); const on = t => p.end === 'both' ? ENDS.every(e => r[e].tire === t) : r[p.end].tire === t, { LETTERS, KINDS } = p.shelf, inked = ENDS.map(e => r[e].tire).filter(t => t in LETTERS), v = r.letters ?? null;
    return head('Tires') + ends(p) + `<div class="cards">${TIRES.map(t => `<button class="card tire" data-tire="${t.id}" ${pressed(on(t.id))}>${p.pic('tire-' + t.id)}<span><b>${t.name}<em>${KINDS[t.id].name}</em></b><small class="pro">${RUBBER[t.id][0]}</small><small class="con">${RUBBER[t.id][1]}</small></span></button>`).join('')}</div>`
      + (inked.length ? `<h3>Letter color</h3><div class="grid swatches ink">${swatch('data-ink=""', v === null, `<i style="--c:${hex(LETTERS[inked[0]])}" class="own-ink"></i>`, 'As it comes')}${INK.filter(([c]) => c !== LETTERS[inked[0]] || v === c).map(([c, n]) => swatch(`data-ink="${c}"`, v === c, dab(c), n)).join('')}${swatch('data-ink="off"', v === 'off', dab(0x1a1b1d), 'Black')}</div>${own('own-ink', 'Any color', hex(typeof v === 'number' ? v : LETTERS[inked[0]]))}` : '<p class="soft">Slick, drift and drag tires have painted letters. Their color can be picked here once they are on.</p>');
  },
  stance: p => {
    const r = p.rims; if (!PARTS_HERE) return head('Stance') + slide(p, ROWS.at(-1));
    return head('Stance') + seg([['setups', 'Ready setups'], ['tune', 'Fine tune']], p.sheet.stance, 'sheet', 'Setups or sliders') + (p.sheet.stance === 'setups' ? setups(p) : (r ? ends(p) : needs('Size, spacing and camber')) + `<div class="slides">${ROWS.filter(([k]) => r || k === 'ride').map(x => slide(p, x)).join('')}</div>` + (r ? `<h3>Clearance</h3><div class="cuts">${ENDS.map(e => `<div class="cut" data-cut="${e}"><b>${e === 'front' ? 'Front' : 'Rear'}</b><svg viewBox="-215 -470 430 870" role="img" aria-label="Cross-section of the ${e} wheel in its arch"></svg><dl></dl></div>`).join('')}</div><ul class="notes"></ul>` : ''));
  },
  paint: p => {
    const l = p.look, f = FACTORY[p.id], m = p.mods, base = CARS.find(c => c.id === p.id), r = p.rims, body = l.paint ?? base.paints[0], coats = ['secondFin', 'rimFin', 'caliperFin'], pick = (k, label, list) => `<label class="row">${label}<select id="g-${k}">${list.map((e, i) => `<option value="${i}"${i === l[k] ? ' selected' : ''}>${e}</option>`).join('')}</select></label>`;
    const color = (k, label, v, fin) => `<div class="row"><label for="g-${k}">${label}</label><span class="${fin ? 'two' : ''}"><input type="color" id="g-${k}" value="${hex(v)}">${fin ? `<select id="g-${fin}" aria-label="${label}, material">${(coats.includes(fin) ? ['Factory'] : []).concat(COATS).map((e, i) => { const n = coats.includes(fin) ? i : i + 1; return `<option value="${n}"${n === l[fin] ? ' selected' : ''}>${e}</option>`; }).join('')}</select>` : ''}</span></div>`, there = (label, text) => `<div class="row"><span>${label}</span><button data-sub="rims" data-open="finish">${text}</button></div>`;
    return head('Paint') + `<div class="grid swatches paints">${[...new Set([...base.paints, ...PAINTS])].slice(0, 12).map((c, i) => swatch(`data-paint="${c}"`, c === body, dab(c), base.livery && !i ? 'Race livery' : `Body color ${hex(c)}`, true)).join('')}</div>` + color('paint', 'Body', body, 'paintFin') + color('second', `Secondary (${f.part})`, l.second ?? f.second, 'secondFin')
      + (r ? there('Rims', 'On the Rims page') : color('rim', 'Rims', l.rim ?? (m.wheels ? 0x9a7436 : f.rim), 'rimFin')) + (r?.caliper != null ? there('Brake calipers', 'On the Rims page') : color('caliper', 'Brake calipers', l.caliper ?? (r ? 0xa81118 : f.caliper), 'caliperFin'))
      + pick('stripes', 'Stripes', STRIPES) + (l.stripes ? color('stripe', 'Stripe color', l.stripe, 'stripeFin') : '') + `<label class="row"><span>Window tint<small>All windows, seen from outside only. <b id="tint-now">${through(l.tint)}</b></small></span><input type="range" id="g-tint" min="0" max="1" step=".05" value="${l.tint}"></label>`
      + `<label class="part"><input type="checkbox" id="g-under"${l.under ? ' checked' : ''}><span>Underglow<small>Light on the road under the car, brightest after dark</small></span></label>` + (l.under ? color('glow', 'Underglow color', l.glow) : '') + (p.o.interior ? '' : color('accent', 'Interior accents', l.accent ?? f.accent ?? body)) + '<div class="pair"><button id="g-random">Random body color</button></div>';
  },
  interior: p => {
    const v = p.o.interior, worn = v && wornSet(p.id, v); return head('Interior') + seg([['sets', 'Ready sets'], ['zones', 'Part by part'], ...hasLights(p.id) ? [['lights', 'Lights']] : []], p.sheet.interior, 'sheet', 'Whole sets or single parts') + (p.sheet.interior === 'sets'
      ? `<div class="grid sets">${SETS.map(s => `<button class="pick set" data-set="${s.id}" ${pressed(s.id === worn)}>${photo(p, s)}<span>${s.name}<small>${s.note}</small></span></button>`).join('')}</div>` : p.sheet.interior === 'lights' && hasLights(p.id) ? glows(p) : zones(p));
  },
};
PAGES.driver = p => { const v = p.on.set.crew, on = wornLook(v)?.id, fill = s => `<i class="kit4" style="--a:${hex(s.helmet ?? CREW[0][2])};--b:${hex(s.suit ?? CREW[3][2])};--c:${hex(s.trim ?? CREW[4][2])};--d:${hex(s.gloves ?? CREW[5][2])}"></i>`;
  return head('Driver') + (p.on.set.driver === 'off' ? '<p class="soft">The race driver is removed. Bring them back under Tuning, Equipment.</p>' : '') + `<div class="grid swatches suits">${SUITS.map(s => swatch(`data-suit="${s.id}"`, s.id === on, fill(s), s.name)).join('')}</div>` + CREW.map(([k, name, usual]) => own('crew-' + k, name, hex(v[k] ?? usual))).join('') + '<p class="soft">The same driver sits in all of your cars, and friends see these colors.</p>'; };
const designs = p => { const { STYLES } = p.shelf, groups = [...new Set(STYLES.map(s => s.group))]; return `<div class="stick"><div class="jump" role="group" aria-label="Jump to">${groups.map(g => `<button data-jump="${g}">${g}</button>`).join('')}</div></div><button class="card plain" data-style="" ${pressed(!p.rims)}>${icon(ICONS.rims)}<span><b>Factory wheels</b></span></button>${groups.map(g => `<h3 id="g-${g}">${g}</h3><div class="grid">${STYLES.filter(s => s.group === g).map(s => `<button class="pick" data-style="${s.id}" ${pressed(s.id === p.rims?.style)}>${p.pic(s.id)}<span>${s.name}</span></button>`).join('')}</div>`).join('')}`; };
const colors = p => { const { FINISHES, finish } = p.shelf, r = p.rims, v = r[p.part], mine = v != null && !(v in FINISHES), none = p.part === 'caliper' ? 'As on the Paint page' : 'As designed'; return seg(PARTS, p.part, 'part', 'Which part') + `<div class="grid swatches">${swatch('data-finish=""', v == null, asIs, none)}${Object.entries(FINISHES).map(([k, f]) => swatch(`data-finish="${k}"`, k === v, p.shelf.PICS['finish-' + k] ? `<i class="pic" style="background-image:url('${p.shelf.PICS['finish-' + k]}')"></i>` : dab(f.color), f.name)).join('')}</div>${own('own-finish', 'Any color', mine ? typeof v === 'number' ? hex(v) : v : hex(finish(v ?? (p.part === 'caliper' ? 'red' : p.style()?.finish ?? 'silver')).color))}`; };
const setups = p => `<p class="soft">Rims, tires and stance in one go, worked out for this car. Change anything afterwards.</p><div class="cards">${SETUPS.map(s => `<button class="card" data-setup="${s.id}" ${pressed(p.isSetup(s.id))}>${p.pic(p.keepRims && p.rims ? p.rims.style : s.style)}<span><b>${s.name}</b><small>${s.note}</small></span></button>`).join('')}</div>${p.rims ? `<label class="tick"><input type="checkbox" id="keep-rims" ${p.keepRims ? 'checked' : ''}>Keep my rims and colors</label>` : ''}`;
// The part of a look that belongs to the lights inside.
const inside = l => Object.fromEntries(['stars', 'starBright', 'twinkle', 'leds', 'led', 'ledBright', 'mode'].map(k => [k, l[k]]));
const through = t => `${Math.round(lightThrough(t) * 100)}% light`;
const glows = p => { const l = p.look, lamp = (k, label, note) => `<label class="part"><input type="checkbox" id="g-${k}"${l[k] ? ' checked' : ''}><span>${label}<small>${note}</small></span></label>`, level = (k, label) => `<label class="row">${label}<input type="range" id="g-${k}" min=".05" max="1" step=".05" value="${l[k]}"></label>`;
  const has = FITTED[p.id], race = p.id === 'nascar', mine = !COLORS.some(c => c[0] === l.led);
  return (has.ambient ? lamp('leds', race ? 'Glow under the dash' : 'Ambient light', race ? 'A soft light at your feet' : 'Along the doors and dash, and hidden above the feet') + (l.leds ? `<div class="grid swatches paints">${COLORS.map(([c, name]) => swatch(`data-led="${c}"`, l.led === c, dab(c), name, true)).join('')}</div>` + own('g-led', mine ? 'Your own color' : 'Any color', hex(l.led)) + level('ledBright', 'Brightness') + seg(MODES, l.mode, 'mode', 'How the light moves') + `<p class="soft">${{ steady: 'One color, always the same.', breathe: 'Slowly brighter and darker.', flow: 'The colors wander from your feet to the doors.', music: 'Follows the bass of the radio and your own songs. YouTube cannot be heard by the lights, so there they keep a beat of their own.' }[l.mode]}</p>` : '') : '')
    + (has.stars ? lamp('stars', 'Starlights', 'Small white lights in the ceiling, like a night sky') + (l.stars ? level('starBright', 'Star brightness') + lamp('twinkle', 'Twinkle', 'Some of them flicker a little') : '') : ''); };
const zones = p => {
  const list = zonesOf(p.id), z = list.find(z => z.id === p.zone) ?? list[0], v = p.o.interior ?? {}, now = v[z.id], kinds = materialsOf(z.id), dabs = apart([...SETS.map(s => setFor(p.id, s.id)[z.id]?.color).filter(c => c !== undefined), ...HIDES]).slice(0, 23); p.zone = z.id;
  return `<div class="grid zones">${list.map(q => { const w = v[q.id]; return `<button class="zone" data-zone="${q.id}" ${pressed(q === z)}>${w ? dab(w.color) : asIs}<span>${q.name}<small>${w ? materialsOf(q.id).find(m => m.id === w.material).name : 'Factory'}</small></span></button>`; }).join('')}</div><h3>${z.name}</h3><p class="soft">${z.note}</p>`
    + (kinds.length > 1 ? `<label class="own wide" for="zone-material">Material<select id="zone-material">${now ? '' : '<option value="" selected>Factory material</option>'}${kinds.map(m => `<option value="${m.id}"${m.id === now?.material ? ' selected' : ''}>${m.name}</option>`).join('')}</select></label>` : '')
    + `<div class="grid swatches paints">${swatch('data-tone=""', !now, asIs, 'Factory', true)}${dabs.map(c => swatch(`data-tone="${c}"`, now?.color === c, dab(c), `${z.name} ${hex(c)}`, true)).join('')}</div>${own('own-tone', 'Any color', hex(now?.color ?? kinds[0].color ?? 0x222224))}`;
};
const HIDES = [0x141415, 0x55575b, 0xb9bbbd, 0xe0e1df, 0xcfc5b2, 0x967558, 0x6b452f, 0x3a2c22, 0x46181c, 0xa3201c, 0xc4622e, 0xd9b21c, 0x24382c, 0x2f6b4a, 0x26314a, 0x2a5caa, 0x5da2cf, 0x5a3a78]; // what any part of a cabin can be asked for, besides what the ready sets have it in
// Of colours that look nearly the same only the first is kept; the rest are put in order from dark to light.
const apart = list => { const out = []; for (const c of list) if (out.every(o => Math.abs((o >> 16) - (c >> 16)) + Math.abs((o >> 8 & 255) - (c >> 8 & 255)) + Math.abs((o & 255) - (c & 255)) > 26)) out.push(c); return out.sort((a, b) => light(a) - light(b)); };
const light = c => (c >> 16) * .3 + (c >> 8 & 255) * .59 + (c & 255) * .11;

export class GaragePage {
  // `on`: what the page needs from the game. { set, save(), menu, playing(), view (showcase.js), spec() the car as it drives, wheels() its four wheels, change(outfit, { live }), figures(outfit, exact) redraws the card for an outfit that is being tried, rebuild() puts parts on the car, paint(colour), dress() shows a new look, sunny() 1 or -1: the side the light falls on, tune { get(), put(values or nothing for the usual ones), plain() } the page of the car's own settings, which main.js draws }
  constructor(on) {
    this.on = on; this.root = $('workshop'); this.shelf = null; this.end = 'both'; this.part = 'face'; this.zone = 'main'; this.sheet = { rims: 'designs', stance: null, interior: 'sets' }; this.keepRims = false; this.apart = null; this.undo = null; this.left = {}; this.timer = 0; this.loose = false; this.turned = false; this.ajar = false; this.bare = false; this.o = STOCK_OUTFIT; this.id = '';
    $('bay').innerHTML = SECTIONS.map(([k, n]) => `<button data-sub="${k}">${icon(ICONS[k])}<span><b>${n}</b><small></small></span></button>`).join('');
    const r = this.root; r.addEventListener('click', e => this.click(e)); r.addEventListener('input', e => this.input(e)); r.addEventListener('change', e => this.changed(e));
    // Both ends keep the distance they had when the slider was picked up.
    for (const n of ['pointerdown', 'focusin']) r.addEventListener(n, e => { const k = e.target.dataset?.slide; if (!k) return; if (this.rims) this.apart = Object.fromEntries(Object.keys(RIM_LIMITS).map(k => [k, this.rims.rear[k] - this.rims.front[k]])); this.go(this.where(k)); });
    for (const n of ['pointerup', 'pointercancel', 'focusout']) addEventListener(n, () => { this.apart = null; }); addEventListener('pagehide', () => this.settle());
    new ResizeObserver(() => this.sized()).observe($('stage')); addEventListener('resize', () => this.sized()); on.view.onhand = () => this.chips();
  }

  // ---- What is on the car.
  get rims() { return this.o.rims; }
  get mods() { return this.on.set.mods[this.id]; }
  get parts() { return partsOf(this.mods, this.o, this.id); }
  get look() { return this.on.set.looks[this.id]; }
  get section() { return this.on.menu.sub; }
  get open() { return this.on.menu.tab === 'workshop' && !this.on.playing(); }
  get fittable() { return MODS.filter(([k]) => k !== 'roof' || !NO_ROOF.includes(this.id)); }
  get ride() { const l = rideRange(this.id, this.o, this.mods); return clamp(this.o.ride, l.min, l.max); } // as it stands; what was asked for is kept, for when there is room again
  style(id = this.rims?.style) { return this.shelf?.STYLES.find(s => s.id === id); }
  pic(name) { const p = this.shelf?.PICS[name]; return p ? `<img src="${p}" alt="" loading="lazy" decoding="async">` : `<span class="none">${icon(ICONS.rims)}</span>`; }
  made(id) { return setup(this.id, id, this.keepRims && this.rims ? this.rims : { caliper: this.rims?.caliper, letters: this.rims?.letters }, this.parts); }
  isSetup(id) { if (!this.rims) return false; const s = this.made(id); return this.ride === s.ride && same(cleanRims(this.id, s.rims, this.parts), cleanRims(this.id, this.rims, this.parts)); }

  // Everything that is changed on rims, tires, stance and cabin comes through here. `live`: the hand is still on it. Otherwise it is settled once the hand has rested for a moment, or when the page is left.
  put(next, { live = false, now = false, keep = false } = {}) {
    if (!keep) this.undo = null; if (this.bare) this.factory(false); this.o = cleanOutfit(this.id, next, this.mods, { asked: true }); this.loose = true; clearTimeout(this.timer); if (!now) this.on.change(this.o, { live: true }); this.on.figures(this.o); this.rail(); this.back(); this.chips();
    if (now) return this.settle(); this.timer = setTimeout(() => this.settle(), live ? 700 : 200); return Promise.resolve(true);
  }
  async settle() {
    clearTimeout(this.timer); if (!this.loose) return true; this.loose = false; const o = this.o, id = this.id, ok = await this.on.change(o); if (!ok && this.o === o && !this.loose && this.on.spec().id === id) this.say('Not everything could be loaded. It goes on the car as soon as it is here.'); return ok;
  }
  say(text) { const n = $('bay-note'); n.textContent = text; clearTimeout(this.quiet); if (text) this.quiet = setTimeout(() => { n.textContent = ''; }, 7000); }
  // The car on its factory wheels and with its factory cabin, for a look, and back.
  factory(on) { if (on === this.bare) return; this.bare = on; const o = on ? { ...STOCK_OUTFIT, kit: this.o.kit } : this.o; this.on.change(o, { live: true }); this.on.figures(o, true); this.chips(); }

  // ---- Drawing. A page is drawn anew when the section or the car changes; after that only what is different is touched, so that focus and scrolling stay.
  stock() { return this.fetching ??= import('./shelf.js').then(s => { this.shelf = s; }, e => { console.error('Could not load the shelf', e); this.fetching = null; }); }
  draw(top = false) {
    const id = this.on.spec().id, s = this.section, box = $('garage'), scroll = this.root.querySelector('.scroll');
    if (id !== this.id) { if (this.loose) { this.on.set.outfits[this.id] = this.o; this.on.save(); } this.id = id; this.undo = null; this.bare = false; this.end = 'both'; this.zone = 'main'; this.loose = false; clearTimeout(this.timer); top = true; if (this.open) this.attend(); } if (!this.loose) this.o = structuredClone(this.on.set.outfits[id] ?? STOCK_OUTFIT); this.sheet.stance ??= this.rims ? 'tune' : 'setups';
    this.rail(); this.chips(); $('tuning').hidden = s !== 'tune'; if (s === 'tune') { const held = this.holding(); box.innerHTML = head('Tuning'); this.back(); if (held) box.querySelector(held)?.focus({ preventScroll: true }); if (top) scroll.scrollTop = 0; return; }
    if (PARTS_HERE && !this.shelf && this.open) this.stock().then(() => { if (this.shelf) { this.rail(); if (this.section === s) this.draw(true); } else if (this.section === s && s !== 'paint') box.innerHTML = `${head('Garage')}<p>This page could not be loaded. Check your connection.</p><button data-again>Try again</button>`; });
    if (PARTS_HERE && !this.shelf && ['rims', 'tires', 'stance'].includes(s)) { box.innerHTML = '<p class="soft" role="status">One moment</p>'; return; }
    const held = this.holding(); box.innerHTML = PAGES[s](this); if (top) { scroll.scrollTop = 0; if (s === 'rims') box.querySelector('.grid [aria-pressed=true]')?.scrollIntoView({ block: 'nearest' }); } this.fits(); this.back(); if (held) box.querySelector(held)?.focus({ preventScroll: true });
  }
  // Which control has the focus, to give it back after a redraw.
  holding() { const e = document.activeElement; if (!e || e === document.body || !$('garage').contains(e)) return null; if (e.id) return '#' + CSS.escape(e.id); const d = Object.entries(e.dataset)[0]; return d ? `[data-${d[0]}="${CSS.escape(d[1])}"]` : null; }
  press(key, on) { for (const x of $('garage').querySelectorAll(`[data-${key}]`)) x.setAttribute('aria-pressed', !!on(x.dataset[key])); }
  // The words under each section's name.
  rail() {
    const r = this.rims, say = { parts: () => { const n = this.fittable.filter(([k]) => this.parts[k]).length + (this.mods.engine ? 1 : 0), kit = this.o.kit && KITS.find(k => k.id === this.o.kit); return kit ? kit.name : n ? `${n} fitted` : 'Stock'; }, rims: () => r ? this.style()?.name ?? 'New rims' : 'Factory', tires: () => { if (!r) return 'Factory'; const [a, b] = ENDS.map(e => TIRES.find(t => t.id === r[e].tire).name); return a === b ? a : `${a}, ${low(b)}`; },
      stance: () => { const s = r ?? stockEnds(this.id), ride = this.ride; return ride ? `${s.front.size === s.rear.size ? `${s.front.size} in` : `${s.front.size}/${s.rear.size}`}, ${show.ride(ride)}` : both(`${s.front.size} in`, `${s.rear.size} in`); }, paint: () => COATS[(this.look.paintFin || 1) - 1], interior: () => { const v = this.o.interior; return v ? SETS.find(s => s.id === wornSet(this.id, v))?.name ?? 'Your own' : 'Factory'; }, driver: () => this.on.set.driver === 'off' ? 'Removed' : wornLook(this.on.set.crew)?.name ?? 'Your own', tune: () => this.on.set.manual ? 'Manual' : 'Automatic' };
    for (const [k] of SECTIONS) { const e = $('bay').querySelector(`button[data-sub="${k}"] small`), t = say[k](); if (e.textContent !== t) e.textContent = t; }
  }

  // ---- Back to factory, one section at a time, and one step back from that.
  plain() {
    const { o, id } = this, r = o.rims, own = stockEnds(id); return { parts: () => !o.kit && same({ ...this.mods }, { ...this.mods, ...STOCK }), rims: () => !r, tires: () => !r || r.letters == null && ENDS.every(e => r[e].tire === 'street'), stance: () => !o.ride && (!r || same(this.sizes(r), this.sizes(cleanRims(id, { ...r, front: { ...own.front, tire: r.front.tire }, rear: { ...own.rear, tire: r.rear.tire } }, this.parts)))),
      paint: () => same({ ...this.look, ...inside(LOOK), paint: 0 }, { ...LOOK, paint: 0 }) && !(CARS.find(c => c.id === id).livery && this.look.paint != null), interior: () => !o.interior && (!hasLights(id) || same(inside(this.look), inside(lookOf(id)))), driver: () => plainCrew(this.on.set.crew), tune: () => this.on.tune.plain() }[this.section]?.();
  }
  sizes(r) { return ENDS.map(e => ({ ...r[e], tire: 0 })); }
  back() { const b = $('garage').querySelector('[data-back]'); if (!b) return; const u = this.undo?.section === this.section; b.textContent = u ? 'Undo' : 'Back to factory'; b.ariaLabel = `${b.textContent}: ${low(SECTIONS.find(s => s[0] === this.section)[1])}`; b.setAttribute('aria-disabled', !u && this.plain()); }
  async reset() {
    if (this.section === 'tune') { const u = this.undo; this.undo = u ? null : { section: 'tune', was: this.on.tune.get() }; this.on.tune.put(u?.was); this.draw(); return; }
    if (this.section === 'driver') { const u = this.undo; this.undo = u ? null : { section: 'driver', was: { ...this.on.set.crew } }; this.on.set.crew = cleanCrew(u?.was); this.on.crew(); this.on.save(); this.draw(); return; }
    const { id, o } = this, s = this.section, { set } = this.on; if (this.undo?.section === s) { const u = this.undo; this.undo = null; set.mods[id] = u.mods; set.looks[id] = u.look; this.o = u.o; } else {
      if (this.plain()) return; this.undo = { section: s, o, mods: structuredClone(this.mods), look: structuredClone(this.look) }; const r = o.rims, own = stockEnds(id);
      if (s === 'parts') { set.mods[id] = { ...this.mods, ...STOCK }; this.o = this.rehome({ ...o, kit: null }, this.undo.mods); } else if (s === 'rims') { this.left[id] = r; this.o = { ...o, rims: null }; } else if (s === 'tires') this.o = { ...o, rims: { ...r, letters: null, front: { ...r.front, tire: 'street' }, rear: { ...r.rear, tire: 'street' } } };
      else if (s === 'stance') this.o = { ...o, ride: 0, rims: r && { ...r, front: { ...own.front, tire: r.front.tire }, rear: { ...own.rear, tire: r.rear.tire } } }; else if (s === 'interior') { this.o = { ...o, interior: null }; Object.assign(this.look, inside(lookOf(id))); this.on.dress(); } else if (s === 'paint') { const c = CARS.find(c => c.id === id); set.looks[id] = { ...this.look, ...LOOK, ...inside(this.look), paint: c.livery ? null : this.look.paint, voice: this.look.voice }; }
    }
    if (s === 'interior') { this.on.dress(); this.on.save(); }
    if (s === 'paint') { this.on.paint(this.look.paint ?? CARS.find(c => c.id === id).paints[0], true); this.on.dress(); this.on.save(); } else if (s === 'parts') { this.stash(); await this.on.rebuild(); } else this.put(this.o, { keep: true, now: true }); this.draw();
  }
  // Rims stay as far out under other arches as they were under these: a kit or a wide body takes them along, both ways. `was`: the parts before.
  rehome(o, was) { if (!o.rims) return o; const { id } = this, before = partsOf(was, this.o, id), after = partsOf(this.on.set.mods[id], o, id); return { ...o, rims: ENDS.reduce((r, e) => flush(id, r, e, corner(id, o.rims, e, before).poke * 1000, after), o.rims) }; }
  stash() { this.loose = false; clearTimeout(this.timer); this.o = cleanOutfit(this.id, this.o, this.mods, { asked: true }); this.on.set.outfits[this.id] = this.o; this.on.save(); } // into the saved settings at once, for a car that is about to be built anew

  // ---- Hands on the page.
  async click(e) {
    const b = e.target.closest('button'); if (!b || b.getAttribute('aria-disabled') === 'true') return; const d = b.dataset, { id, o, rims: r } = this;
    if (d.open) this.sheet[d.sub] = d.open; else if ('back' in d) this.reset(); else if ('again' in d) { this.fetching = null; this.draw(); }
    else if (d.view) this.go(d.view, true); else if ('turn' in d) { this.turned = !this.turned; this.chips(); } else if ('doors' in d) { this.ajar = !this.ajar; this.chips(); } else if ('bare' in d) this.factory(!this.bare);
    else if (d.sheet) { this.sheet[this.section] = d.sheet; this.draw(true); this.attend(); $('garage').querySelector(`[data-sheet="${d.sheet}"]`)?.focus({ preventScroll: true }); } else if (d.jump) $('garage').querySelector('#' + CSS.escape('g-' + d.jump)).scrollIntoView({ block: 'start', behavior: matchMedia('(prefers-reduced-motion: reduce)').matches ? 'auto' : 'smooth' });
    else if (d.end) { this.end = d.end; this.press('end', v => v === d.end); if (this.section === 'tires') this.draw(); else this.fits(); this.attend(true); }
    else if (d.style !== undefined) {
      let next = null; if (d.style) { const was = r ?? this.left[id]; next = was ? { ...was, style: d.style } : { ...fresh(id, d.style, this.parts) }; } else if (r) this.left[id] = r; this.press('style', v => v === d.style); b.ariaBusy = 'true'; this.go('fwheel'); await this.put({ ...o, rims: next }, { now: true }); b.ariaBusy = 'false';
    } else if (d.part) { this.part = d.part; this.draw(); this.go(this.where()); } else if (d.finish !== undefined) { this.put({ ...o, rims: { ...r, [this.part]: d.finish || null } }); this.press('finish', v => v === d.finish); }
    else if (d.tire) { const on = x => this.end === 'both' || this.end === x ? { ...r[x], tire: d.tire } : r[x]; b.ariaBusy = 'true'; await this.put({ ...o, rims: { ...r, front: on('front'), rear: on('rear') } }, { now: true }); this.draw(); } else if (d.ink !== undefined) { this.put({ ...o, rims: { ...r, letters: d.ink === '' ? null : d.ink === 'off' ? 'off' : +d.ink } }); this.press('ink', v => v === d.ink); }
    else if (d.setup) { const s = this.made(d.setup); this.press('setup', v => v === d.setup); b.ariaBusy = 'true'; this.go('three'); await this.put({ ...o, rims: s.rims, ride: s.ride }, { now: true }); b.ariaBusy = 'false'; this.draw(); }
    else if (d.set) { this.put({ ...o, interior: setFor(id, d.set) }); this.press('set', v => v === d.set); } else if (d.zone) { this.zone = d.zone; this.draw(); this.go(ROOMS[d.zone]); }
    else if (d.tone !== undefined) { const v = { ...o.interior }; if (d.tone === '') delete v[this.zone]; else v[this.zone] = { color: +d.tone, material: v[this.zone]?.material ?? materialsOf(this.zone)[0].id }; this.put({ ...o, interior: v }); this.draw(); }
    else if (d.kit) { const on = o.kit !== d.kit; b.ariaBusy = 'true'; this.go('three'); const was = this.mods; await this.put(this.rehome({ ...o, kit: on ? d.kit : null }, was), { now: true }); b.ariaBusy = 'false'; this.draw(); }
    else if (d.suit) { this.undo = null; this.on.set.crew = cleanCrew(SUITS.find(s => s.id === d.suit)); this.on.crew(); this.on.save(); this.draw(); } else if (d.led || d.mode) { this.undo = null; if (d.led) this.look.led = +d.led; else this.look.mode = d.mode; this.on.dress(); this.on.save(); this.draw(); } else if (d.paint) { this.undo = null; this.on.paint(this.look.paint = +d.paint); this.on.save(); this.draw(); } else if (b.id === 'g-random') { this.undo = null; this.on.paint(this.look.paint = Math.floor(Math.random() * 0xffffff)); this.on.save(); this.draw(); }
  }
  input(e) {
    const t = e.target, { o, rims: r } = this; if (t.dataset.slide) this.slid(t.dataset.slide, +t.value); else if (t.id === 'own-finish') { this.put({ ...o, rims: { ...r, [this.part]: t.value } }, { live: true }); this.press('finish', () => false); } else if (t.id === 'own-ink') { this.put({ ...o, rims: { ...r, letters: num(t.value) } }, { live: true }); this.press('ink', () => false); }
    else if (t.id.startsWith('crew-')) { this.on.set.crew = { ...this.on.set.crew, [t.id.slice(5)]: num(t.value) }; this.on.crew(); this.undo = null; this.press('suit', v => v === wornLook(this.on.set.crew)?.id); this.rail(); this.back(); }
    else if (t.id === 'own-tone') { this.put({ ...o, interior: { ...o.interior, [this.zone]: { color: num(t.value), material: o.interior?.[this.zone]?.material ?? materialsOf(this.zone)[0].id } } }, { live: true }); this.press('tone', () => false); }
    else { const k = t.id.slice(2), l = this.look; if (k === 'paint') { this.on.paint(l.paint = num(t.value)); this.press('paint', v => +v === l.paint); } else if (['second', 'rim', 'caliper', 'accent', 'stripe', 'glow', 'led'].includes(k)) { l[k] = num(t.value); this.on.dress(); } else if (['starBright', 'ledBright'].includes(k)) { l[k] = +t.value; this.on.dress(); } else if (k === 'tint') { l.tint = +t.value; $('tint-now').textContent = through(l.tint); this.on.dress(); } else return; this.undo = null; this.back(); }
  }
  async changed(e) {
    const t = e.target, k = t.id.slice(2), { o } = this; if (t.dataset.slide || ['own-finish', 'own-ink', 'own-tone'].includes(t.id)) { clearTimeout(this.timer); this.timer = setTimeout(() => this.settle(), 200); if (t.id === 'own-tone') this.draw(); return; }
    if (t.id.startsWith('crew-')) { this.on.save(); return; }
    if (t.id === 'keep-rims') { this.keepRims = t.checked; this.draw(); return; } if (t.id === 'zone-material') { const was = o.interior?.[this.zone], m = materialsOf(this.zone).find(m => m.id === t.value); if (m) { this.put({ ...o, interior: { ...o.interior, [this.zone]: { color: m.color ?? was?.color ?? 0x1b1b1d, material: m.id } } }); this.draw(); } return; }
    if (!t.id.startsWith('g-')) return; this.undo = null; const l = this.look; if (['paint', 'second', 'rim', 'caliper', 'accent', 'stripe', 'glow', 'led', 'starBright', 'ledBright', 'tint'].includes(k)) { this.on.save(); return; }
    if (k === 'voice') { l.voice = +t.value; this.on.save(); this.on.voice(); return; } if (k.endsWith('Fin') || k === 'stripes' || ['under', 'stars', 'leds', 'twinkle'].includes(k)) { l[k] = t.type === 'checkbox' ? t.checked : +t.value; this.on.dress(); this.on.save(); this.draw(); return; }
    const was = { ...this.mods }; this.go(SEEN[k] ?? 'three'); this.mods[k] = k === 'engine' ? +t.value : t.checked; this.o = this.rehome(this.o, was); this.stash(); this.rail(); this.back(); await this.on.rebuild();
  }

  // ---- The sliders, and what they are up against.
  slid(k, v) {
    const { id, o, rims: r } = this, mods = this.parts; if (k === 'ride') { const l = rideRange(id, o, this.mods); this.put({ ...o, ride: clamp(v, l.min, l.max) }, { live: true }); this.fits(); return; } if (!r) return;
    const lim = e => limits(id, r, e, mods)[k], { step } = RIM_LIMITS[k], fix = x => Math.round(Math.round(x / step) * step * 1000) / 1000 + 0; let next; if (this.end === 'both') { const off = this.apart?.[k] ?? r.rear[k] - r.front[k], l = together(lim('front'), lim('rear'), off, k), x = clamp(v, l.min, l.max); next = { ...r, front: { ...r.front, [k]: fix(x) }, rear: { ...r.rear, [k]: fix(x + off) } }; }
    else { const l = lim(this.end); next = { ...r, [this.end]: { ...r[this.end], [k]: fix(clamp(v, l.min, l.max)) } }; } this.put({ ...o, rims: next }, { live: true }); this.fits();
  }
  fits() {
    const { id, rims: r, end } = this, mods = this.parts, box = $('garage'), all = box.querySelectorAll('.slide'); if (!all.length) return; const own = stockEnds(id), low = rideRange(id, this.o, this.mods), ranges = range(this), ride = this.ride, lim = r && { front: limits(id, r, 'front', mods), rear: limits(id, r, 'rear', mods) }, cs = r && { front: corner(id, r, 'front', mods), rear: corner(id, r, 'rear', mods) }, multi = this.style()?.multi, deep = c => Math.round((multi ? c.lip - c.face : c.depth) * 1000);
    for (const el of all) {
      const { k } = el.dataset, rg = ranges[k], input = el.querySelector('input'), at = v => `calc(5px + (100% - 10px) * ${(clamp(v, rg.min, rg.max) - rg.min) / (rg.max - rg.min)})`; let v, l, text, was; if (k === 'ride') { v = ride; l = { ...low, whyMin: low.why }; text = show.ride(v); was = 0; } else { const e = end === 'rear' ? 'rear' : 'front'; v = r[e][k]; was = k === 'concave' ? null : own[e][k]; l = end === 'both' ? together(lim.front[k], lim.rear[k], this.apart?.[k] ?? r.rear[k] - r.front[k], k) : lim[e][k]; const say = e => k === 'concave' ? `${deep(cs[e])} mm` : show[k](r[e][k]); text = end === 'both' ? both(say('front'), say('rear')) : say(e); }
      input.value = v; input.setAttribute('aria-valuetext', text); el.querySelector('output').textContent = text; const q = s => el.querySelector(s), a = l.min > rg.min + 1e-9, b = l.max < rg.max - 1e-9; { const zero = ['camber', 'spacing', 'ride'].includes(k), [x, y] = zero ? [Math.min(0, v), Math.max(0, v)] : [rg.min, v]; q('.on').style.cssText = `left:${zero ? at(x) : 0};width:calc(${at(y)} - ${zero ? at(x) : '0px'})`; } // filled from the value that changes nothing to the handle
      Object.assign(q('.no.lo').style, { left: 0, width: a ? at(l.min) : 0 }); Object.assign(q('.no.hi').style, { left: at(l.max), right: 0, display: b ? '' : 'none' }); q('.end.lo').style.cssText = a ? `left:${at(l.min)}` : 'display:none'; q('.end.hi').style.cssText = b ? `left:${at(l.max)}` : 'display:none'; q('.was').style.cssText = was === null ? 'display:none' : `left:${at(was)}`;
      const atLow = a && v <= l.min + 1e-9 && l.whyMin, atHigh = b && v >= l.max - 1e-9 && l.whyMax, held = k === 'concave' && (end === 'both' ? lim.front.concave.why ?? lim.rear.concave.why : l.why), say = k === 'concave' ? held || '' : atHigh ? l.whyMax : atLow ? l.whyMin : [b && l.whyMax && `Up to ${show[k](l.max)}. ${l.whyMax}`, a && l.whyMin && `Down to ${show[k](l.min)}. ${l.whyMin}`].find(Boolean) || ''; const w = q('.why'); if (w.textContent !== say) w.innerHTML = say ? `<span>${esc(say)}</span>` : ''; el.classList.toggle('stop', !!(atLow || atHigh || held && v >= .95));
    }
    if (!r || !box.querySelector('.cuts')) return; const notes = new Set(); for (const e of ENDS) { const c = cs[e], cell = box.querySelector(`[data-cut="${e}"]`); cell.querySelector('svg').innerHTML = cut(c, this.style(), ride); cell.querySelector('dl').innerHTML = gaps(c, id, e).map(g => `<div class="${g.state}"><i></i><dt>${g.name}</dt><dd>${g.text}</dd></div>`).join(''); for (const n of c.notes) notes.add(n); } const list = [...notes].map(n => `<li>${esc(n)}</li>`).join(''), ul = box.querySelector('.notes'); if (ul.innerHTML !== list) ul.innerHTML = list;
  }

  // ---- The camera. It goes to what is being changed, until the player moves it by hand; another section, or a touch on one of the views, takes it back.
  where(k) {
    const s = this.section, wheel = this.end === 'rear' ? 'rwheel' : 'fwheel'; if (k === 'ride') return 'side'; if (s === 'driver') return 'driver'; if (s === 'rims') return wheel; if (s === 'tires') return this.rims ? wheel : 'fwheel'; if (s === 'stance') return this.sheet.stance === 'tune' && this.rims ? wheel : 'three'; if (s === 'interior') return this.sheet.interior === 'zones' ? ROOMS[this.zone] : this.sheet.interior === 'lights' ? 'dash' : 'seats'; return 'three';
  }
  // `asked`: the player pressed that view. Without it a camera that was moved by hand stays where it is.
  go(name, asked) { const v = this.on.view; if (!asked && !v.name && this.aimed) return; const anew = asked || !this.aimed; this.aimed = true; if (anew || v.name !== name) v.look(name, views(this.on.spec(), this.on.wheels())[name]); this.chips(); }
  attend(moved) { this.aimed = false; const near = this.section === 'driver'; if (near !== !!this.near) { this.near = near; this.on.window(near); } // the driver is seen through the open window
    if (near) this.on.view.side = 1; else if (!moved) this.on.view.side = this.on.sunny(); this.go(this.where()); }
  chips() {
    const v = this.on.view, list = this.section === 'interior' ? INSIDE : this.section === 'driver' ? CLOSE : OUTSIDE, all = views(this.on.spec()), key = list.join() + all.seats.name, box = $('sights'); if (box.dataset.list !== key) { box.dataset.list = key; box.innerHTML = list.map(k => `<button data-view="${k}">${k === 'three' && list === INSIDE ? 'Outside' : all[k].name}</button>`).join(''); } for (const b of box.children) b.setAttribute('aria-pressed', b.dataset.view === v.name);
    const o = this.root.querySelector('[data-doors]'); if (o) { o.hidden = !(this.on.spec().id in DOORS); o.setAttribute('aria-pressed', this.ajar); o.textContent = this.ajar ? 'Shut doors' : 'Open doors'; }
    const t = this.root.querySelector('[data-turn]'), f = this.root.querySelector('[data-bare]'); t.hidden = this.section === 'interior' || this.section === 'driver'; t.setAttribute('aria-pressed', this.turned); f.setAttribute('aria-pressed', this.bare); f.hidden = !this.rims && !this.o.ride && !this.o.interior;
  }
  // The part of the window that nothing covers.
  sized() { const s = $('stage').getBoundingClientRect(), b = $('sightbar').getBoundingClientRect(); if (!s.width) return; this.on.view.frame = { x: s.left, y: s.top, w: s.width, h: Math.max(90, (b.height ? b.top : s.bottom) - s.top) }; }

  tuned() { if (this.undo?.section === 'tune') this.undo = null; this.rail(); this.back(); } // something on the page of the car's own settings was moved

  // ---- Coming and going.
  // Back, on a controller or a steering wheel: from the page to its section first, and only from there out of the Garage.
  up() { const e = document.activeElement; if (!this.root.contains(e) || $('bay').contains(e)) return false; $('bay').querySelector(`[data-sub="${this.section}"]`).focus({ focusVisible: true }); return true; }
  enter() { const strip = $('strip'); if ($('card').parentNode !== strip) strip.append($('card')); this.draw(true); this.sized(); this.attend(); }
  leave() { if (this.near) { this.near = false; this.on.window(false); } if ($('card').parentNode === $('strip')) $('menu').insertBefore($('card'), $('menu').querySelector('footer')); if (this.bare) this.factory(false); this.turned = this.ajar = false; this.settle(); }
  turn(sub) { if (!this.open) return; if (this.bare) this.factory(false); this.settle(); this.undo = null; this.end = 'both'; this.draw(true); this.sized(); this.attend(); }
}

// One wheel cut through the middle, seen from behind, with the arch and the inner fender where they are. All from the numbers of corner(); `ride` in millimetres.
function cut(c, st, ride) {
  const mm = v => (v * 1000).toFixed(1), R = c.R, w = c.rimWidth / 2, t = c.tireWidth / 2, f = c.rimR + .012, k = c.brake.scale, z = c.brake.z, a = c.camber, C = Math.cos(a), N = Math.sin(a), hub = c.hub, turn = ([x, y]) => [hub + (x - hub) * C + y * N, -(x - hub) * N + y * C], p = st?.p ?? 1.7, r0 = st?.r0 ?? .071, r1 = (st?.r1 ?? .243) * c.rimR / .254, L = pts => pts.map(q => mm(q[0]) + ' ' + mm(-q[1])).join('L');
  const tire = s => { const y = r => s * r; return `M${mm(-w - .004)} ${mm(-y(f - .006))}C${mm(-t - .004)} ${mm(-y(f + (R - f) * .3))} ${mm(-t)} ${mm(-y(R - .03))} ${mm(-t + .012)} ${mm(-y(R - .006))}Q${mm(-t + .02)} ${mm(-y(R))} ${mm(-t + .04)} ${mm(-y(R))}H${mm(t - .04)}Q${mm(t - .02)} ${mm(-y(R))} ${mm(t - .012)} ${mm(-y(R - .006))}C${mm(t)} ${mm(-y(R - .03))} ${mm(t + .004)} ${mm(-y(f + (R - f) * .3))} ${mm(w + .004)} ${mm(-y(f - .006))}Q${mm(0)} ${mm(-y(f - .001))} ${mm(-w - .004)} ${mm(-y(f - .006))}Z`; };
  const rim = s => { const q = [[-w - .007, f], [-w - .002, f - .012], [-w + .02, c.rimR - .008], [-w + .05, c.rimR - .03], [Math.min(c.face - .03, w - .04), c.rimR - .03], [c.face - .008, c.rimR - .012], [c.lip - .006, f - .012], [c.lip, f]].map(([x, y]) => [x, s * y]), face = []; for (let i = 0; i <= 14; i++) { const r = r1 * i / 14, u = clamp((r - r0) / (r1 - r0), 0, 1); face.push([c.face - c.depth * (1 - u) ** p, s * r]); } face.push([c.face - .002, s * (c.rimR - .01)]); return `<path d="M${L(q)}" class="b"/><path d="M${L(face)}" class="f"/>`; };
  const box = (x0, x1, y0, y1, cls) => `<rect x="${mm(x0)}" y="${mm(-y1)}" width="${mm(x1 - x0)}" height="${mm(y1 - y0)}" class="${cls}"/>`, around = [[t, R - .02], [t, .2], [w + .0075, f], [-t, R - .02], [-t, -(R - .02)], [t - .02, R], [-t + .02, R]].flatMap(([x, y]) => [turn([x, y]), turn([x, -y])]), top = around.filter(q => q[1] > 0), outX = Math.max(...top.map(q => q[0])) + c.clear.arch, inX = Math.min(...around.map(q => q[0])) - c.clear.inner, low = -Math.min(...around.map(q => q[1]), -R), up = R + Math.max(-.03, c.gap) + ride / 1000 + .004;
  return `<style>.t{fill:#33383e;stroke:#6a7178;stroke-width:3}.b{fill:none;stroke:#aeb4ba;stroke-width:8;stroke-linejoin:round;stroke-linecap:round}.f{fill:none;stroke:#f4f3ee;stroke-width:15;stroke-linecap:round;stroke-linejoin:round}.d{fill:#565d64}.c{fill:#b2321c}.w{fill:none;stroke:#8d959c;stroke-width:6;stroke-linecap:round;stroke-linejoin:round}.i{stroke-dasharray:4 14;stroke-width:5}.g{stroke:#ffffff33;stroke-width:5}.a{stroke:#ff5a2b;stroke-width:9}</style><path class="g" d="M-215 ${mm(low + .002)}H215"/><path class="w i" d="M${mm(inX)} ${mm(-(R + .03))}V${mm(R * .55)}"/><g transform="rotate(${(a * 180 / Math.PI).toFixed(2)} ${mm(hub)} 0)"><path class="t" d="${tire(1)}"/><path class="t" d="${tire(-1)}"/>${box(z - .017, z + .017, -.196 * k, .196 * k, 'd')}${box(z - .055, z + .055, .128 * k, .2145 * k, 'c')}${rim(1)}${rim(-1)}</g><path class="w" d="M${mm(inX)} ${mm(-(R + .03))}Q${mm(inX)} ${mm(-(up + .075))} ${mm((inX + outX) / 2)} ${mm(-(up + .075))}Q${mm(outX - .03)} ${mm(-(up + .075))} ${mm(outX - .012)} ${mm(-(up + .02))}"/><path class="w a" d="M${mm(outX - .014)} ${mm(-up)}H${mm(outX)}Q${mm(outX + .012)} ${mm(-(up + .06))} ${mm(outX - .002)} -470"/>`;
}
