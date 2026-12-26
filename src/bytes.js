// The big model files are part of the page in the one-file build, and files next to it in the website build.
export async function bytes(from) {
  if (from.startsWith('data:')) return Uint8Array.from(atob(from.slice(from.indexOf(',') + 1)), c => c.charCodeAt(0));
  const r = await fetch(from); if (!r.ok) throw new Error(`${from}: ${r.status}`); return new Uint8Array(await r.arrayBuffer());
}
