"""Downloads what the houses are furnished and built with: scanned surfaces, furniture, plants, rocks and skies. All CC0 from Poly Haven. What is there already is kept.
    python tools/unreal/houses/fetch.py unreal/Import/HouseScans"""
import concurrent.futures as cf, hashlib, json, os, sys, urllib.request
OUT = sys.argv[1]
MODELS = '''sofa_02 sofa_03 modern_arm_chair_01 mid_century_lounge_chair Ottoman_01 modern_coffee_table_01 modern_coffee_table_02 dining_table dining_chair_02 bar_chair_round_01 modern_ceiling_lamp_01 modern_wooden_cabinet
coastal_cliff_01 coastal_cliff_02 coastal_cliff_04 coast_rocks_01 coast_rocks_02 coast_rocks_03 coast_rocks_05 coast_land_rocks_02 coast_land_rocks_03 coast_land_rocks_04 rock_face_01 rock_face_02 namaqualand_boulders_01
shrub_01 shrub_02 shrub_03 shrub_04 searsia_burchellii searsia_lucida wild_rooibos_bush didelta_spinosa island_tree_01 island_tree_02 island_tree_03 quiver_tree_01 quiver_tree_02 tree_small_02 potted_plant_01 potted_plant_02 potted_plant_04 pachira_aquatica_01 calathea_orbifolia_01 anthurium_botany_01 grass_medium_01 grass_medium_02
rock_moss_set_01 rock_moss_set_02 fern_02 shrub_04
metal_tool_chest metal_toolbox adjustable_wrench combination_wrench cross_pein_hammer flathead_screwdriver Drill_01 bench_vice_01 korean_fire_extinguisher_01 covered_car ceramic_vase_01 ceramic_vase_02 ceramic_vase_03 ceramic_vase_04 decorative_book_set_01 lambis_shell bronze_whale_statue horse_statue_01 marble_bust_01 throw_pillows_01 throw_pillows_02'''.split()
SURFACES = '''brushed_concrete brushed_concrete_2 concrete_slab_wall_02 concrete_floor_worn_001 concrete_wall_008 concrete_tiles_02 grey_cartago_01 grey_cartago_03 marble_01 beige_wall_001 american_walnut_veneer teak_veneer black_oak_veneer oak_veneer_01 wood_floor_deck herringbone_parquet rock_face rock_face_03 rock_face_04 cliff_side coast_sand_rocks_02 aerial_grass_rock aerial_rocks_02 seaside_rock
poly_wool_herringbone brown_leather leather_white curly_teddy_natural sandstone_blocks_05 sandstone_cracks stone_tile_wall asphalt_02 asphalt_04 dense_sand bark_willow gravel_floor sparse_grass leafy_grass clay_plaster granite_tile'''.split()
SKIES = sys.argv[2].split(',') if len(sys.argv) > 2 else []

def get(url): return urllib.request.urlopen(urllib.request.Request(url, headers={'User-Agent': 'asset-fetch/1.0'}), timeout=120).read()
def files(a):
    try: return json.loads(get(f'https://api.polyhaven.com/files/{a}'))
    except Exception as e: print('not there:', a, e); return {}
def model(a):
    f = files(a).get('gltf')
    if not f: return []
    e = f['2k' if '2k' in f else '1k']['gltf']; return [(e, f'models/{a}/{a}.gltf')] + [(v, f'models/{a}/{k}') for k, v in e['include'].items()]
def surface(a): f = files(a); return [(f[kind]['4k' if kind == 'Diffuse' else '2k']['jpg'], f'tex/{a}/{part}.jpg') for kind, part in (('Diffuse', 'diff'), ('nor_gl', 'nor'), ('Rough', 'rough'), ('Displacement', 'disp')) if kind in f]
def heaven(a): f = files(a).get('hdri'); return [(f['4k']['hdr'], f'hdri/{a}.hdr')] if f else []
def save(job):
    e, path = job; path = os.path.abspath(os.path.join(OUT, path)); assert path.startswith(os.path.abspath(OUT) + os.sep), path
    if os.path.exists(path): return 0
    raw = get(e['url']); assert hashlib.md5(raw).hexdigest() == e['md5'], 'damaged: ' + path
    os.makedirs(os.path.dirname(path), exist_ok=True); open(path + '.part', 'wb').write(raw); os.replace(path + '.part', path); return len(raw)

with cf.ThreadPoolExecutor(12) as pool:
    jobs = [j for part in list(pool.map(model, MODELS)) + list(pool.map(surface, SURFACES)) + list(pool.map(heaven, SKIES)) for j in part]; much = sum(pool.map(save, jobs)); print(len(jobs), 'files in', OUT, much // 1000000, 'MB new')
fish = os.path.join(OUT, 'models/BarramundiFish/BarramundiFish.glb')  # the big fish of the aquarium: Khronos sample models, CC0
if not os.path.exists(fish): os.makedirs(os.path.dirname(fish), exist_ok=True); raw = get('https://raw.githubusercontent.com/KhronosGroup/glTF-Sample-Assets/main/Models/BarramundiFish/glTF-Binary/BarramundiFish.glb'); open(fish, 'wb').write(raw)
