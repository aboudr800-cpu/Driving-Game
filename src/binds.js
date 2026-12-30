// Which key and controller button does what. A layout is { keys: { action: [key codes] }, pad: { action: [button numbers] } },
// with buttons numbered as in the browser's standard gamepad layout.
export const GROUPS = [
  ['Driving', [['throttle', 'Accelerate'], ['brake', 'Brake, reverse'], ['left', 'Steer left'], ['right', 'Steer right'], ['handbrake', 'Handbrake'], ['up', 'Shift up'], ['down', 'Shift down'], ['gearbox', 'Automatic or manual']]],
  ['View', [['camera', 'Change view'], ['back', 'Look back'], ['glance', 'Look at the dash screen'], ['map', 'Map'], ['minimap', 'Mini map on or off']]],
  ['Car', [['reset', 'Back to road'], ['home', 'Back to the start'], ['car', 'Next car'], ['wipers', 'Wipers'], ['window', 'Driver’s window'], ['door', 'Driver’s door'], ['doorPass', 'Passenger’s door']]],
  ['Cabin', [['dome', 'Dome light'], ['mapLight', 'Map light on your side'], ['leds', 'Ambient light'], ['ledColor', 'Next ambient color'], ['ledBright', 'Ambient brightness'], ['stars', 'Starlights'], ['hazard', 'Hazard lights'], ['lookUp', 'Look up at the lights']]],
  ['Sound', [['music', 'Play or pause music'], ['track', 'Next song'], ['trackBack', 'Previous song'], ['mute', 'Mute']]],
  ['With friends', [['radio', 'Talk on the radio (hold)'], ['near', 'Talk to cars nearby (hold)'], ['race', 'Ask for a race, or join one'], ['raceType', 'Next kind of race']]],
  ['Game', [['menu', 'Pause']]],
];
export const NAMES = Object.fromEntries(GROUPS.flatMap(g => g[1]));
// These need the button held on a controller, so a tap of the same button can do something else.
export const HOLDS = { home: .6, window: .35, map: .35, minimap: .35, leds: .35, race: .35 };
// These last as long as the key is down, and do nothing at the moment it is pressed.
export const STEADY = new Set(['throttle', 'brake', 'left', 'right', 'handbrake', 'back', 'radio', 'near']);
const channels = Object.fromEntries([1, 2, 3, 4, 5].map(n => ['channel' + n, ['Digit' + n]]));
const keys = { throttle: ['KeyW', 'ArrowUp'], brake: ['KeyS', 'ArrowDown'], left: ['KeyA', 'ArrowLeft'], right: ['KeyD', 'ArrowRight'], handbrake: ['Space'], up: ['KeyE'], down: ['KeyQ'], gearbox: ['KeyT'], camera: ['KeyC'], back: ['KeyB'], glance: ['KeyV'], reset: ['KeyR'], home: ['KeyH', 'Home'], car: ['KeyN'], wipers: ['KeyI'], window: ['KeyO'], door: ['BracketLeft'], doorPass: ['BracketRight'], dome: ['KeyY'], mapLight: ['KeyU'], leds: ['Comma'], ledColor: ['Period'], ledBright: ['Slash'], stars: ['Semicolon'], hazard: ['Backspace'], lookUp: ['Quote'], music: ['KeyK'], track: ['KeyL'], trackBack: ['KeyJ'], mute: ['KeyM'], radio: ['KeyF'], near: ['KeyX'], map: ['KeyG'], minimap: ['KeyZ'], menu: ['KeyP'], race: ['Enter'], raceType: ['Backslash'], ...channels };
export const PRESETS = {
  standard: { name: 'Default', keys, pad: { throttle: [7], brake: [6], handbrake: [5], up: [0], down: [2], gearbox: [12], camera: [3], back: [1], glance: [11], reset: [8], home: [8], car: [15], window: [13], music: [13], track: [14], leds: [14], radio: [4], near: [10], map: [12], minimap: [15], menu: [9], race: [3] } },
  forza: { name: 'Forza Horizon', keys: { ...keys, camera: ['Tab'], home: ['Home'] }, pad: { throttle: [7], brake: [6], handbrake: [0], up: [1], down: [2], gearbox: [12], camera: [5], back: [11], reset: [3], home: [8], car: [15], window: [13], music: [13], track: [14], leds: [14], radio: [4], near: [10], map: [12], minimap: [15], menu: [9], race: [5] } },
};
export const layout = b => b?.preset === 'custom' && b.keys && b.pad ? whole(b) : PRESETS[b?.preset] ?? PRESETS.standard;
// A player's own layout from before an action existed gets that action's usual key, unless they gave that key another job.
function whole(b) {
  const o = { ...b }; for (const kind of ['keys', 'pad']) { const map = o[kind] = { ...b[kind] }; for (const [a, codes] of Object.entries(PRESETS.standard[kind])) if (!map[a]) map[a] = codes.filter(c => !Object.entries(map).some(([q, l]) => (kind === 'keys' || !!HOLDS[q] === !!HOLDS[a]) && l?.includes(c))); } return o;
}
const copy = l => Object.fromEntries(['keys', 'pad'].map(k => [k, Object.fromEntries(Object.entries(l[k]).map(([a, v]) => [a, [...v]]))]));
// Puts a key or button on an action, taking it off whatever had it. The result is the player's own layout.
export function rebind(binds, kind, action, code) {
  const l = copy(layout(binds)), map = l[kind];
  for (const a in map) if (a !== action && !(kind === 'pad' && !!HOLDS[a] !== !!HOLDS[action])) map[a] = map[a].filter(c => c !== code);
  map[action] = [code, ...(map[action] ?? []).slice(1).filter(c => c !== code)]; return { preset: 'custom', ...l };
}
const KEY = { Space: 'Space', ArrowUp: '↑', ArrowDown: '↓', ArrowLeft: '←', ArrowRight: '→', ShiftLeft: 'Left Shift', ShiftRight: 'Right Shift', ControlLeft: 'Left Ctrl', ControlRight: 'Right Ctrl', AltLeft: 'Left Alt', AltRight: 'Right Alt', Backquote: '`', Minus: '-', Equal: '=', BracketLeft: '[', BracketRight: ']', Backslash: '\\', Semicolon: ';', Quote: '’', Comma: ',', Period: '.', Slash: '/', Backspace: 'Backspace' };
export const keyName = c => KEY[c] ?? c.replace(/^(Key|Digit)/, '').replace(/^Numpad/, 'Num ');
export const BUTTONS = ['A / ✕', 'B / ○', 'X / □', 'Y / △', 'LB / L1', 'RB / R1', 'LT / L2', 'RT / R2', 'View / Create', 'Menu / Options', 'Left stick press', 'Right stick press', 'D-pad up', 'D-pad down', 'D-pad left', 'D-pad right'];
export const label = (l, kind, action) => (l[kind][action] ?? []).map(kind === 'keys' ? keyName : i => (BUTTONS[i] ?? 'Button ' + (i + 1)) + (HOLDS[action] ? ' (hold)' : '')).join(' or ');
