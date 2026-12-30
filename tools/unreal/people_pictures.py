"""One picture of all of Epic's ready-made MetaHumans with their names: unreal/Saved/People/everybody.jpg. The previews lie in the files of the plugin's content (Epic Games Launcher, the engine's options, MetaHuman Creator Core Data).
    python tools/unreal/people_pictures.py "<engine>/Engine/Plugins/MetaHuman/MetaHumanCharacter/Content/Optional/Presets" """
import glob, io, os, sys
from PIL import Image, ImageDraw
all_ = []; into = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'unreal', 'Saved', 'People')
for f in sorted(glob.glob(os.path.join(sys.argv[1], '*.uasset'))):
    b = open(f, 'rb').read(3000000); i = b.find(b'\xff\xd8\xff')
    while i >= 0:
        try:
            im = Image.open(io.BytesIO(b[i:])).convert('RGB')
            if im.size == (256, 256): r, g, b_ = im.split(); all_.append((os.path.basename(f)[:-7], Image.merge('RGB', (b_, g, r)))); break  # Unreal keeps red and blue the other way round
        except Exception: pass
        i = b.find(b'\xff\xd8\xff', i + 8)
sheet = Image.new('RGB', (8 * 256, (len(all_) + 7) // 8 * 280)); d = ImageDraw.Draw(sheet)
for k, (n, im) in enumerate(all_): sheet.paste(im, (k % 8 * 256, k // 8 * 280)); d.text((k % 8 * 256 + 8, k // 8 * 280 + 260), n, fill='white')
os.makedirs(into, exist_ok=True); sheet.save(os.path.join(into, 'everybody.jpg'), quality=93); print(len(all_), 'people')
