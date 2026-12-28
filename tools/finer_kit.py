"""Puts finer pictures into a packed scenery file, leaving everything else in it alone.

    python -I tools/finer_kit.py folder_of_4k_originals src/scenery/kit.bin road
    python -I tools/finer_kit.py folder_of_4k_originals src/scenery/canyon/kit.bin canyon
    python -I tools/finer_kit.py folder_of_4k_originals src/scenery/canyon/station.bin station

The originals are Poly Haven's 4K Diffuse and nor_gl pictures (CC0, see CREDITS.md), saved as <name>_Diffuse.jpg and <name>_nor_gl.jpg."""
import gzip, io, json, struct, sys
import numpy as np
from PIL import Image
src, out, which = sys.argv[1:4]; raw = gzip.open(out).read(); n = struct.unpack('<I', raw[:4])[0]; head = json.loads(raw[4:4 + n]); old = head['images']; fresh = {}
def original(name, kind): return Image.open(f'{src}/{name}_{kind}.jpg').convert('RGB')
def swap(name, im, size, q): b = io.BytesIO(); im.resize((size, size), Image.LANCZOS).save(b, 'WEBP', quality=q, method=6); fresh[head['names'][name]] = b.getvalue()
def shade(im, tint, grey): x = np.asarray(im, np.float32); x = x * (1 - grey) + x.mean(2, keepdims=True) * grey; return Image.fromarray(np.clip(x * np.array(tint), 0, 255).astype(np.uint8))  # as in tools/build_station.py
if which == 'road':
    for name in ('concrete_road_barrier_02', 'concrete_road_barrier', 'rock_face_02', 'namaqualand_boulder_05'): swap(f'{name}:{name}', original(name, 'Diffuse'), 2048, 84); swap(f'{name}:{name}_n', original(name, 'nor_gl'), 2048, 86)
elif which == 'canyon':
    for name in ('namaqualand_boulder_02', 'namaqualand_boulder_03', 'namaqualand_boulder_06', 'dead_tree_trunk'): swap(name, original(name, 'Diffuse'), 2048, 84); swap(name + '_n', original(name, 'nor_gl'), 2048, 86)
else:
    for name, folder, size, tint, grey in (('stone', 'stacked_stone_wall', 2048, (2.0, 2.05, 2.1), .5), ('plaster', 'white_stucco_02', 2048, (.62, .63, .72), 0), ('tiles', 'floor_tiles_06', 2048, (1.15, 1.13, 1.08), .7), ('sheet', 'box_profile_metal_sheet', 1024, (3.6, 3.6, 3.6), 1), ('slab', 'concrete_floor_worn_001', 2048, (1.55, 1.5, 1.42), 0)):
        swap(name, shade(original(folder, 'Diffuse').resize((size, size), Image.LANCZOS), tint, grey), size, 84)
        if name + '_n' in head['names']: swap(name + '_n', original(folder, 'nor_gl'), size, 84)
# Swapped pictures go to the end, where nothing else has to move; their old places are emptied, which packs away to nothing.
body = bytearray(raw[4 + n:]); add = b''; at = len(body)
for i, b in fresh.items(): a, l = old[i]; body[a:a + l] = bytes(l); old[i] = [at + len(add), len(b)]; add += b + b'\0' * (-len(b) % 4)
h = json.dumps(head, separators=(',', ':')).encode(); h += b' ' * (-(len(h) + 4) % 4); open(out, 'wb').write(gzip.compress(struct.pack('<I', len(h)) + h + bytes(body) + add, 9, mtime=0)); print({i: len(b) // 1024 for i, b in fresh.items()})
