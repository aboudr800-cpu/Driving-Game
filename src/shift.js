// How many of the ten shift lights are on, and whether it is time to change up (all of them flash).
export const shiftLights = (rpm, redline) => { const r = rpm / redline; return { lit: Math.max(0, Math.min(10, Math.ceil((r - .6) / .034))), flash: r > .955 }; };
