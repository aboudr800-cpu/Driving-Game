// The one thing the website cannot do as plain files: song names and cover pictures for YouTube links, which YouTube does not hand to other sites' pages.
// Cloudflare serves the files itself and only comes here for addresses no file has. Answers are kept for a day, so YouTube is rarely asked twice.
const VIDEO = /^[\w-]{11}$/, LIST = /^[\w-]{12,64}$/, MOST = 20, DAY = 86400, keep = { cf: { cacheEverything: true, cacheTtlByStatus: { '200-299': DAY, 400: 3600, 401: 3600, 403: 600, 404: 3600, '500-599': 0 } } };

// { title, artist }, `false` when YouTube says there is no such thing to show, null when it could not be asked.
async function name(id, get) {
  const page = VIDEO.test(id) ? 'watch?v=' + id : 'playlist?list=' + id;
  try { const r = await get(`https://www.youtube.com/oembed?format=json&url=${encodeURIComponent('https://www.youtube.com/' + page)}`, keep); if (!r.ok) return [400, 401, 403, 404].includes(r.status) ? false : null; const j = await r.json(); return { title: String(j.title ?? '').slice(0, 200), artist: String(j.author_name ?? '').slice(0, 100) }; } catch { return null; }
}

export async function answer(request, get = fetch) {
  const url = new URL(request.url), no = (status, text) => new Response(text, { status }); if (!['GET', 'HEAD'].includes(request.method)) return no(405, 'Only reading here');
  if (url.pathname === '/youtube/names') {
    const ids = [...new Set((url.searchParams.get('ids') ?? '').split(','))].filter(i => VIDEO.test(i) || LIST.test(i)).slice(0, MOST); if (!ids.length) return no(400, 'No ids');
    const got = await Promise.all(ids.map(i => name(i, get))); return Response.json(Object.fromEntries(ids.map((id, k) => [id, got[k]])), { headers: { 'Cache-Control': got.includes(null) ? 'no-store' : 'public, max-age=3600' } });
  }
  const cover = url.pathname.match(/^\/youtube\/cover\/([\w-]{11})$/);
  if (cover) { let r; try { r = await get(`https://i.ytimg.com/vi/${cover[1]}/mqdefault.jpg`, keep); } catch { return no(502, 'No answer'); } const type = r.headers.get('content-type') ?? ''; return r.ok && type.startsWith('image/') ? new Response(r.body, { headers: { 'Content-Type': type, 'Cache-Control': 'public, max-age=' + DAY } }) : no(404, 'No cover'); }
  return no(404, 'Not found');
}
export default { fetch: request => answer(request) };
