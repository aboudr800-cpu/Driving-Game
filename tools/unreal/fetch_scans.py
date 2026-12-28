"""Downloads the scanned plants, ground and skies that blender_scene.py uses. All are CC0 from Poly Haven; about 2 GB.
    python tools/unreal/fetch_scans.py <scans folder>
"""
import concurrent.futures as cf, json, os, sys, urllib.request
OUT = sys.argv[1]
MODELS = dict(pine_tree_01='1k', **{k: '2k' for k in 'fir_tree_01 fir_sapling_medium tree_small_02 shrub_02 searsia_burchellii searsia_lucida wild_rooibos_bush grass_medium_02 fern_02 namaqualand_boulder_02 namaqualand_boulder_03 namaqualand_boulder_05 namaqualand_cliff_01 namaqualand_cliff_02 rock_moss_set_01 namaqualand_stones_01 dry_branches_medium_01 bark_debris_01'.split()})
TEX = dict(stacked_stone_wall='stone_wall', **{k: k for k in 'asphalt_02 worn_asphalt rock_face_03 marble_cliff_05 dry_ground_rocks forest_ground_04 rocky_gravel sparse_grass forest_leaves_02 forrest_ground_01'.split()})
SKIES = ('kloofendal_28d_misty_puresky', 'kloofendal_38d_partly_cloudy_puresky')

def get(url): return urllib.request.urlopen(urllib.request.Request(url, headers={'User-Agent': 'asset-fetch/1.0'}), timeout=120).read()
def save(job):
    url, path = job; path = os.path.join(OUT, path)
    if os.path.exists(path): return
    os.makedirs(os.path.dirname(path), exist_ok=True); open(path + '.part', 'wb').write(get(url)); os.replace(path + '.part', path)
files, jobs = lambda a: json.loads(get(f'https://api.polyhaven.com/files/{a}')), []
for a, res in MODELS.items(): e = files(a)['blend'][res]['blend']; jobs += [(e['url'], f'models/{a}/{a}.blend')] + [(v['url'], f'models/{a}/{k}') for k, v in e.get('include', {}).items()]
for a, name in TEX.items():
    f = files(a)
    for kind, part in (('Diffuse', 'diff'), ('nor_gl', 'nor'), ('Rough', 'rough'), ('Displacement', 'disp')):
        if kind in f: ext = 'png' if kind == 'Displacement' and 'png' in f[kind]['4k'] else 'jpg'; jobs.append((f[kind]['4k'][ext]['url'], f'tex/{name}/{part}.{ext}'))
for a in SKIES: jobs.append((files(a)['hdri']['4k']['hdr']['url'], f'hdri/{a}_4k.hdr'))
with cf.ThreadPoolExecutor(8) as pool: list(pool.map(save, jobs))
print(len(jobs), 'files in', OUT)
