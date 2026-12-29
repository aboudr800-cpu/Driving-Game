"""Downloads the player's arms and small things for the stores: Sketchfab models under open licences from the Objaverse collection, and scans from Poly Haven (CC0), and the real products on the shelves (goods.py). The people themselves are MetaHumans, made in Unreal (tools/unreal/HOME.md). Who made what is in tools/unreal/STORE_CREDITS.md. What is there already is kept.
    python tools/unreal/fetch_people.py unreal/Import/People"""
import concurrent.futures as cf, json, os, sys, urllib.request
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); from goods import GSO, LABELS, SKETCH
OUT = sys.argv[1]; os.makedirs(OUT, exist_ok=True); H = 'https://huggingface.co/datasets/allenai/objaverse/resolve/main/glbs/000-%03d/%s.glb'
MODELS = dict(arms=(77, '81706ab4fce644c69fa486de2c6e4953'), coffee=(45, 'bab05bc7805d4b0dbc2cdcbb48441956'), **{'goods/' + n: v[:2] for n, v in (SKETCH | LABELS).items()})
SCANS = 'cigarette_pack vintage_lighter wine_bottles_01 metal_stool_01 wall_clock television_02 plastic_broom wooden_stool_01 bananas'.split()
get = lambda u: urllib.request.urlopen(urllib.request.Request(u, headers={'User-Agent': 'asset-fetch/1.0'}), timeout=180).read()
def keep(path, make):
    if os.path.exists(path): return 0
    raw = make(); os.makedirs(os.path.dirname(path), exist_ok=True); open(path + '.part', 'wb').write(raw); os.replace(path + '.part', path); return len(raw)
def model(n):
    def make(): raw = get(H % MODELS[n]); assert raw[:4] == b'glTF', n; return raw
    return keep(f'{OUT}/{n}.glb', make)
def scan(a):
    if os.path.exists(f'{OUT}/scans/{a}/{a}.gltf'): return 0
    f = json.loads(get(f'https://api.polyhaven.com/files/{a}'))['gltf']; e = f.get('2k', f.get('1k'))['gltf']; much = sum(keep(f'{OUT}/scans/{a}/{k}', lambda v=v: get(v['url'])) for k, v in e['include'].items()); return much + keep(f'{OUT}/scans/{a}/{a}.gltf', lambda: get(e['url']))
def real(n): return sum(keep(f'{OUT}/goods/{n}/{b}', lambda a=a: get(f'https://fuel.gazebosim.org/1.0/GoogleResearch/models/{GSO[n][0]}/tip/files/{a}')) for a, b in (('meshes/model.obj', 'model.obj'), ('materials/textures/texture.png', 'texture.png')))
def sharp(k): f = json.loads(get('https://api.polyhaven.com/files/cigarette_pack')); return keep(f'{OUT}/scans/cigarette_pack/textures/cigarette_pack_{k}_8k.jpg', lambda: get(f[dict(diff='Diffuse').get(k, k)]['8k']['jpg']['url']))  # the one in the hand is seen from a finger's breadth
with cf.ThreadPoolExecutor(8) as pool: print(sum(pool.map(model, MODELS)) // 10 ** 6 + sum(pool.map(scan, SCANS)) // 10 ** 6 + sum(pool.map(real, GSO)) // 10 ** 6 + sum(pool.map(sharp, ('diff', 'nor_gl'))) // 10 ** 6, 'MB new in', OUT)
