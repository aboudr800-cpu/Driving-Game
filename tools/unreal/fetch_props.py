"""Downloads the scanned things that stand at the forest's stops, and the surfaces of their buildings. All are CC0 from Poly Haven; about 700 MB. What is there already is kept.
    python tools/unreal/fetch_props.py unreal/Import/Props"""
import concurrent.futures as cf, hashlib, json, os, sys, urllib.request
OUT = sys.argv[1]
MODELS = '''wooden_picnic_table stone_fire_pit modular_wooden_pier painted_wooden_bench metal_trash_can Barrel_01 barrel_03 wooden_barrels_01 wooden_crate_01 wooden_crate_02 old_tyre rusted_wheel_rim_01 wooden_ladder
rusted_spade_01 handsaw_wood wooden_axe propane_tank exterior_aircon_unit utility_box_01 power_box_01 modular_electricity_poles modular_electric_cables modular_chainlink_fence concrete_road_barrier street_lamp_01
industrial_wall_lamp fire_hydrant korean_fire_extinguisher_01 plastic_crate_01 cardboard_box_01 trashbag planter_box_01 rollershutter_door outdoor_table_chair_set_01 WetFloorSign_01 namaqualand_cliff_01 namaqualand_cliff_02'''.split()
SURFACES = 'weathered_planks weathered_brown_planks old_planks_02 raw_plank_wall roof_planks corrugated_iron_02 rusty_corrugated_iron rusty_metal_sheet grey_roof_tiles gravel_floor_02 gravel_concrete box_profile_metal_sheet floor_tiles_06 beige_wall_001 oak_veneer_01 wood_planks wood_cabinet_worn_long'.split()  # the last five: inside the shops

def get(url): return urllib.request.urlopen(urllib.request.Request(url, headers={'User-Agent': 'asset-fetch/1.0'}), timeout=120).read()
def files(a): return json.loads(get(f'https://api.polyhaven.com/files/{a}'))
def model(a): f = files(a)['gltf']; e = f['2k' if '2k' in f else '1k']['gltf']; return [(e, f'models/{a}/{a}.gltf')] + [(v, f'models/{a}/{k}') for k, v in e['include'].items()]
def surface(a): f = files(a); return [(f[kind]['2k']['jpg'], f'surfaces/{a}/{part}.jpg') for kind, part in (('Diffuse', 'diff'), ('nor_dx', 'nor'), ('Rough', 'rough'), ('Displacement', 'disp'), ('AO', 'ao')) if kind in f]
def save(job):
    e, path = job; path = os.path.abspath(os.path.join(OUT, path)); assert path.startswith(os.path.abspath(OUT) + os.sep), path
    if os.path.exists(path): return 0
    raw = get(e['url']); assert hashlib.md5(raw).hexdigest() == e['md5'], 'damaged: ' + path
    os.makedirs(os.path.dirname(path), exist_ok=True); open(path + '.part', 'wb').write(raw); os.replace(path + '.part', path); return len(raw)

with cf.ThreadPoolExecutor(8) as pool:
    jobs = [j for part in list(pool.map(model, MODELS)) + list(pool.map(surface, SURFACES)) for j in part]; much = sum(pool.map(save, jobs)); print(len(jobs), 'files in', OUT, much // 1000000, 'MB new')
