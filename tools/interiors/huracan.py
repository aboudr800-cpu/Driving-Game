"""Writes src/interiors/huracan.bin, the parts of the Huracan's cabin that take a colour. Its cabin came apart by material already, so this needs neither picks nor the packages zones.py does:
    blender -b --factory-startup --python tools/interiors/huracan.py
The format is the one zones.py writes. Run it again whenever src/models/huracan.bin has changed."""
import bpy, gzip, json, os, struct, tempfile, numpy as np
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); ZONES = ['keep', 'main', 'insert', 'dash', 'wheel', 'carpet', 'roof', 'trim', 'belts', 'stitch']; Z = {k: i for i, k in enumerate(ZONES)}
MATS = {'hq_leather': 'main', 'hq_leather_orange': 'insert', 'Interior_C1': 'stitch', 'Interior_C2': 'stitch', 'hq_leather_wheel': 'wheel', 'hq_carpet': 'carpet', 'hq_alcantara': 'roof', 'hq_forged_carbon': 'trim', 'hq_carbon_twill': 'trim'}; CLOTH = ('hq_alcantara',)
raw = gzip.open(os.path.join(ROOT, 'src', 'models', 'huracan.bin')).read(); n = struct.unpack('<I', raw[:4])[0]; h = json.loads(raw[4:4 + n]); d = raw[4 + n:]
def ground(i):  # how light a material's picture is on the whole, 0 to 255
    a, k = h['images'][i]; p = os.path.join(tempfile.gettempdir(), 'ground.webp'); open(p, 'wb').write(d[a:a + k]); b = bpy.data.images.load(p, check_existing=False); b.colorspace_settings.name = 'Non-Color'; q = np.empty(b.size[0] * b.size[1] * 4, np.float32); b.pixels.foreach_get(q); bpy.data.images.remove(b); return float(np.median(q.reshape(-1, 4)[:, :3] @ (.2126, .7152, .0722))) * 255
blob, head, seen = b'', {'v': 1, 'zones': ZONES, 'parts': [], 'lift': []}, np.zeros(len(ZONES))
for i, p in enumerate(h['parts']):
    zone = MATS.get(p['mat'])
    if not zone or p['group'] not in ('body', 'steering'): continue
    m = h['mats'][p['mat']]; v = np.frombuffer(d, '<u2', p['verts'] * 4, p['pos']).reshape(-1, 4)[:, :3] / 65535 * p['size'] + p['lo']; t = np.frombuffer(d, '<u4' if p.get('wide') else '<u2', p['tris'] * 3, p['idx']).reshape(-1, 3).astype(int); c = v[t].mean(1); x, y, z = np.abs(c[:, 0]), c[:, 1], c[:, 2]; a = np.full(len(t), Z[zone], np.uint8)
    if p['mat'] == 'hq_leather' and p['group'] == 'body': a[(z < -.42) & ((x < .67) | (y > .7)) & (y > .5)] = Z['dash']; a[(y > .74) & (x > .66) & (z < .2)] = Z['dash']  # the dash, and the tops of the doors
    if p['mat'] == 'hq_leather_orange': a[(z < -.46) | ((x < .125) & (z < -.3))] = Z['dash']  # below the dash and down the console
    seat = (x > .08) & (x < .63) & (z > -.2) & (y < 1.1); area = np.linalg.norm(np.cross(v[t[:, 1]] - v[t[:, 0]], v[t[:, 2]] - v[t[:, 0]]), axis=1) / 2; seen += np.bincount(a, area, len(ZONES))
    light = np.full(len(t), np.clip(round(ground(m['map'])) if 'map' in m else 255, 1, 255), np.uint8); more = np.where(seat, 1, 3).astype(np.uint8)  # 1: nothing printed on it; 2: nobody sits there, so no holes
    if p['mat'] in CLOTH: a = a | 32
    head['parts'].append({'part': i, 'tris': len(t), 'at': len(blob)}); blob += a.astype(np.uint8).tobytes() + light.tobytes() + more.tobytes()
j = json.dumps(head, separators=(',', ':')).encode(); j += b' ' * (-len(j) % 4); f = os.path.join(ROOT, 'src', 'interiors', 'huracan.bin'); open(f, 'wb').write(gzip.compress(struct.pack('<I', len(j)) + j + blob, 9, mtime=0)); print('@ huracan', os.path.getsize(f), 'bytes', {k: round(float(s), 2) for k, s in zip(ZONES, seen) if s > 0})
