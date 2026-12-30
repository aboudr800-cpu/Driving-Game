"""Brings the scanned trees, saplings, ferns and rocks of plant_parts.py into Unreal, into the folders RideForest is filled from. After unreal_materials.py, in the Output Log (Cmd):
    py "<this repository>/tools/unreal/unreal_plants.py" [canyon] [kind ...]        canyon: what canyon_plants.py made, for the canyon map only
A kind whose folder /Game/World/Models/<kind> already holds other models, such as the Megaplants of MODELS.md, is left alone."""
import importlib, json, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ride_editor; importlib.reload(ride_editor)
from ride_editor import *
dry = 'canyon' in sys.argv[1:]; FOLDER = os.path.join(ROOT, 'unreal', 'Import', 'CanyonParts' if dry else 'PlantParts'); MODELS = '/Game/World/Models' + '/canyon' * dry; INFO = json.load(open(os.path.join(FOLDER, 'parts.json'))); T['T_Macro'] = unreal.load_asset(f'{TEXS}/T_Macro'); only = [k for k in sys.argv[1:] if k != 'canyon']

# ---- two materials: needles and leaves, which let light through, and bark and rock
def leaf(name, **props):
    m = Mat(name, two_sided=True, shading_model=unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE, **props); m.map('Map', f'{TEXS}/T_White_C'); m.give('Who', m.node('PerInstanceRandom')); m.wet(); cut = 'blend_mode' in props
    m.picture('Macro', 'T_Macro', m.world('rg', 3.1)); m.snowy()
    m.sums('Color = S.Leaf(Map, Who, Wet, Rough, Spec, Through); if (Snow > 0.0) { float3 N_ = float3(0, 0, 1); float Sh = 1.0; float R_ = Rough; float3 Was = Color; Color = S.Lying(Color, Snow, abs(Up.z) * 0.55 + 0.45, 0.4, Macro, N_, R_, Spec, Sh); Rough = R_; Through *= 1.0 - 0.6 * saturate(Snow) * step(0.02, dot(abs(Color - Was), 1.0)); }' + (' Hole = Map.w;' if cut else ''), {'Through': F3, **({'Hole': F1} if cut else {})}, {'Through': P.MP_SUBSURFACE_COLOR, 'Shade': None, 'Metal': None, **({'Hole': P.MP_OPACITY_MASK} if cut else {})}); return m.m
whole, holed = leaf('M_Leaf'), leaf('M_LeafCut', blend_mode=unreal.BlendMode.BLEND_MASKED)
m = Mat('M_Bark'); m.map('Map', f'{TEXS}/T_White_C'); m.map('More', f'{TEXS}/T_Flat_M'); m.give('Who', m.node('PerInstanceRandom')); m.give('Face', m.node('VertexNormalWS')); m.give('Place', m.node('LocalPosition')); m.picture('Macro', 'T_Macro', m.world('rg', 7.)); m.number('Mossy', .6); m.wet()
m.snowy(); m.sums('Color = S.Bark(Map, More, Who, saturate(Face.z), Place.z * 0.01, Macro, Mossy, Wet, Normal, Rough, Spec, Shade);' + LIES); bark = m.m

ours = {x['file'] for x in INFO['models']}; busy = set()
for kind in ('Old', 'Tree', 'Young', 'Fern', 'Rock', 'Log', 'Stump', 'Grass', 'Shrub'):
    have = [str(a).split('/')[-1].split('.')[0] for a in assets.list_assets(f'{MODELS}/{kind}', recursive=True)] if assets.does_directory_exist(f'{MODELS}/{kind}') else []
    if any(h.startswith('SM_') and h not in ours for h in have): busy.add(kind); unreal.log(f'{kind}: there are other models already')
todo = [x for x in INFO['models'] if x['kind'] not in busy and (not only or x['kind'] in only)]; need = {s for x in todo for s in x['slots']}; made = {}
pictures(FOLDER, MODELS + '/Pictures', [f"T_{x['name']}_{k}" for x in INFO['materials'] if x['name'] in need for k in ('C', *(() if x['leaf'] else 'M'))])
for x in INFO['materials']:
    n = x['name']
    if n in need: made[n] = instance('MI_' + n, (holed if x['cut'] else whole) if x['leaf'] else bark, MODELS + '/Materials', {} if x['leaf'] else dict(Mossy=0) if dry else dict(Mossy=.9 if 'rock' in n or 'moss' in n else .6), maps={'Map': T[f'T_{n}_C'], **({} if x['leaf'] else {'More': T[f'T_{n}_M']})})
with unreal.ScopedSlowTask(len(todo), 'Bringing in trees and plants') as task:
    task.make_dialog(True)
    for x in todo:
        if task.should_cancel(): break
        task.enter_progress_frame(1, x['file']); path = f"{MODELS}/{x['kind']}/{x['file']}"; file = os.path.join(FOLDER, x['file'] + '.rmesh'); asset = os.path.join(ROOT, 'unreal', 'Content', *path.split('/')[2:]) + '.uasset'; same = os.path.exists(asset) and os.path.getmtime(asset) > os.path.getmtime(file)
        mesh = unreal.load_asset(path) if same else unreal.RideEditor.import_parts(file, path, True)  # same: nothing new since it was brought in, only its materials
        if dress(mesh, made, x['slots']) or not same: assets.save_loaded_asset(mesh)
        unreal.log(f"made {x['file']}")
