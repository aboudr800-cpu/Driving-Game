// Builds seamless engine loops from measured harmonics (see tools/build_trackhawk_sound.py), with the small cycle-to-cycle
// variation of a real engine, so they never audibly repeat. Every loop holds a whole number of engine cycles.
export const RATE = 32000, SIZE = 65536;

function fft(re, im) { // in place, size SIZE, positive exponent
  const n = SIZE;
  for (let i = 1, j = 0; i < n; i++) { let b = n >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) { let t = re[i]; re[i] = re[j]; re[j] = t; t = im[i]; im[i] = im[j]; im[j] = t; } }
  for (let len = 2; len <= n; len <<= 1) {
    const h = len >> 1, step = n / len;
    for (let k = 0; k < h; k++) { const c = COS[k * step], s = SIN[k * step]; for (let i = k; i < n; i += len) { const j = i + h, a = re[j] * c - im[j] * s, b = re[j] * s + im[j] * c; re[j] = re[i] - a; im[j] = im[i] - b; re[i] += a; im[i] += b; } }
  }
}
const COS = new Float64Array(SIZE / 2), SIN = new Float64Array(SIZE / 2); for (let i = 0; i < SIZE / 2; i++) { COS[i] = Math.cos(2 * Math.PI * i / SIZE); SIN[i] = Math.sin(2 * Math.PI * i / SIZE); }
const bytes = s => Uint8Array.from(atob(s), c => c.charCodeAt(0)), level = s => Float64Array.from(bytes(s), v => v ? 10 ** ((v - 255) / 51) : 0);

// Returns { data, rpm }: the exact engine speed is rounded so the loop closes perfectly.
export function buildLoop({ rpm, off, A, N }, phases, seed) {
  let u = seed * 7919 + 1; const rnd = () => (u = u * 16807 % 2147483647) / 2147483647, normal = () => Math.sqrt(-2 * Math.log(rnd())) * Math.cos(2 * Math.PI * rnd());
  const a = level(A), noise = level(N), phase = new Int8Array(bytes(phases).buffer), C = Math.round(SIZE / RATE * rpm / 120), ref = C * 120 * RATE / SIZE, top = Math.floor((RATE / 2 - 600) / (ref / 120));
  const re = new Float64Array(SIZE), im = new Float64Array(SIZE), J = Math.min(14, C >> 1), wander = off ? 1.5 : 1;
  for (let i = 0; i < Math.min(a.length, top); i++) {
    const c = (i + 1) * C, p = i < phase.length ? phase[i] / 127 * Math.PI : rnd() * 6.283, x = Math.cos(p), y = Math.sin(p), r = a[i] * (.05 + .13 * Math.min(1, i / 60)) * wander / Math.sqrt(J);
    re[c] += a[i] * x; im[c] += a[i] * y;
    for (let j = 1; j < J; j++) { const g = r / (1 + j / 8), s = normal() * g, t = normal() * g; re[c + j] += s * x - t * y; im[c + j] += s * y + t * x; re[c - j] += s * x + t * y; im[c - j] += s * y - t * x; }
  }
  const nr = new Float64Array(SIZE), ni = new Float64Array(SIZE), end = Math.min(noise.length * C, SIZE / 2 - 1);
  for (let k = 1; k < end; k++) { const g = noise[Math.min(noise.length - 1, Math.floor(k / C))] / Math.sqrt(C); nr[k] = normal() * g; ni[k] = normal() * g; }
  for (let k = 0; k < SIZE / 2; k++) { const f = 1 / Math.sqrt(1 + (28 / Math.max(k * RATE / SIZE, 1)) ** 6); re[k] *= f; im[k] *= f; nr[k] *= f; ni[k] *= f; }
  fft(re, im); fft(nr, ni);
  // The noise breathes with the exhaust pulses.
  let env = 0, mean = 0; for (let i = 0; i < SIZE; i++) mean += Math.abs(re[i]); mean /= SIZE; for (let i = SIZE - 400; i < SIZE; i++) env += (Math.abs(re[i]) - env) * .04;
  const data = new Float32Array(SIZE); let sum = 0; for (let i = 0; i < SIZE; i++) { env += (Math.abs(re[i]) - env) * .04; data[i] = re[i] + nr[i] * (.55 + .45 * env / mean); sum += data[i] ** 2; }
  const g = .16 / Math.sqrt(sum / SIZE); for (let i = 0; i < SIZE; i++) data[i] = Math.tanh(data[i] * g * 1.1) / 1.1;
  return { data, rpm: ref };
}
