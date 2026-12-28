// The big files are part of the page in the one-file build, and files next to it in the website build.
export async function bytes(from) {
  if (from.startsWith('data:')) { const text = atob(from.slice(from.indexOf(',') + 1)), out = new Uint8Array(text.length); for (let i = 0; i < out.length; i++) out[i] = text.charCodeAt(i); return out; }
  const r = await fetch(from); if (!r.ok) throw new Error(`${from}: ${r.status}`); return new Uint8Array(await r.arrayBuffer());
}
