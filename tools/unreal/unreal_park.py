"""Puts what stands at the race park (racepark.json) into its level, and brings in the dyno that rolls under the player's car. After park_parts.py, unreal_materials.py and unreal_scene.py ... racepark, in the Output Log (Cmd):
    py "<this repository>/tools/unreal/unreal_park.py" [world] [parts]        world: into the big map; parts: only the meshes and materials, without the level (enough for the dyno)"""
import importlib, json, math, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ride_editor; importlib.reload(ride_editor)
from ride_editor import *
FOLDER = os.path.join(ROOT, 'unreal', 'Import', 'ParkParts'); PLACE = '/Game/World/Park'; INFO, LOOKS = (json.load(open(os.path.join(FOLDER, n + '.json'))) for n in ('parts', 'looks')); actors, levels = (unreal.get_editor_subsystem(k) for k in (unreal.EditorActorSubsystem, unreal.LevelEditorSubsystem))
def newer(asset, file): a = os.path.join(ROOT, 'unreal', 'Content', *asset.split('/')[2:]) + '.uasset'; return os.path.exists(a) and os.path.getmtime(a) > os.path.getmtime(file)
SIGNS = sorted({q['picture'] for q in LOOKS.values() if q['picture']}); pictures(FOLDER, PLACE + '/Pictures', SIGNS); T.update({k: unreal.load_asset(f'{TEXS}/{k}') for k in ('T_Macro',)})
m = Mat('M_Park'); m.map('Map', f'{TEXS}/T_White_C'); m.picture('Macro', 'T_Macro', m.world('rg', 2.6)); m.picture('Fine', 'T_Macro', m.world('gb', .41)); m.colour('Colour', (1, 1, 1, 1)); m.colour('Shine', (0, 0, 0, 1)); [m.number(*v) for v in (('Rough0', .5), ('Metal0', 0), ('Worn', .3), ('Always', 0))]; m.wet(); m.give('Lamps', m.node('CollectionParameter', collection=MPC, parameter_name='Lamps'))  # paint, metal, rubber and plastic: dust in the hollows of a large pattern, scuffs in a small one
m.snowy(); m.sums('float Dust = saturate((Macro.x - 0.45) * 2.2) * Worn; float Scuff = saturate((Fine.y - 0.62) * 5.0) * Worn; Color = Map.xyz * Colour * lerp(1.0, 0.78 + 0.4 * Macro.z, Worn); Color = lerp(Color, float3(0.20, 0.175, 0.145), Dust * 0.16); Color = lerp(Color, Color * 1.35 + 0.012, Scuff * 0.35 * (1.0 - Metal0)); Rough = saturate(Rough0 + (Macro.y - 0.5) * 0.34 * Worn + Dust * 0.14 + Scuff * 0.10); S.Soak(Wet, 0.12, 0.7, Color, Rough, Normal, Spec); Color = S.Lying(Color, Snow, Up.z, 0.5, Macro, Normal, Rough, Spec, Shade); Metal = Metal0 * (1.0 - Dust * 0.3); Glow = Map.xyz * Shine * lerp(Lamps, 1.0, Always) * 20.0;', dict(Glow=F3), dict(Glow=P.MP_EMISSIVE_COLOR)); basic = m.m
m = Mat('M_ParkScreen'); m.map('Picture', f'{TEXS}/T_White_C'); m.picture('Macro', 'T_Macro', m.world('rg', 2.6)); m.give('Spot', m.node('TextureCoordinate')); m.number('Bright', 0); m.wet()  # a wall of small lamps with a picture on it, which the game paints
m.sums('float2 Q = frac(Spot * float2(520.0, 292.0)) - 0.5; float Near = saturate(1.0 - fwidth(Spot.x * 520.0) * 1.4); float Dot = lerp(1.0, 1.9 * (1.0 - smoothstep(0.26, 0.46, length(Q))), Near); Color = 0.012; Rough = 0.42 + 0.1 * Macro.x; Glow = Picture.xyz * Picture.xyz * Bright * Dot * 6.0;', dict(Glow=F3), dict(Glow=P.MP_EMISSIVE_COLOR)); screen = m.m
m = Mat('M_ParkBulb', used_with_nanite=False); [m.give(n, m.node('PerInstanceCustomData', data_index=k, const_default_value=0)) for k, n in enumerate(('R0', 'G0', 'B0'))]; m.give('Spot', m.node('TextureCoordinate')); m.away()  # one lamp of the start tree: a lens full of small lamps, as bright as the game says
m.sums('float3 On = float3(R0, G0, B0); float E = 1.0 - saturate(Away); Color = lerp(0.03, 0.09, E); Rough = 0.14; Glow = On * (60.0 + 190.0 * E * E);', dict(Glow=F3), dict(Glow=P.MP_EMISSIVE_COLOR)); bulb = m.m
m = Mat('M_ParkCloth', two_sided=True, used_with_nanite=False, shading_model=unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE); m.colour('Colour', (.86, .20, .02, 1)); m.number('Rough0', .8); m.give('Uv', m.node('TextureCoordinate')); m.wet()  # the parachute's nylon: the sun shines through it, and it flutters, most at its edge
m.sums('float Weave = 0.92 + 0.08 * sin(Uv.x * 5200.0) * sin(Uv.y * 1500.0); Color = Colour * Weave; Rough = Rough0; Spec = 0.25; Through = Colour * 0.55;', dict(Through=F3), dict(Through=P.MP_SUBSURFACE_COLOR))
c = m.node('Custom', description='flutter', output_type=F3, code='float A = Uv.x * 6.2832; float W = sin(A * 16.0 + T * 47.0) * 0.55 + sin(A * 7.0 - T * 31.0 + Uv.y * 9.0) * 0.45; return Up * (W * (0.6 + 2.6 * (1.0 - Uv.y) * (1.0 - Uv.y)));'); l = []
for n in ('Uv', 'T', 'Up'): i = unreal.CustomInput(); i.set_editor_property('input_name', n); l.append(i)
c.set_editor_property('inputs', l); [m.link(m.node(k), c, n) for n, k in (('Uv', 'TextureCoordinate'), ('T', 'Time'), ('Up', 'VertexNormalWS'))]
if not lib.connect_material_property(c, '', P.MP_WORLD_POSITION_OFFSET): raise RuntimeError('M_ParkCloth: the flutter has no place')
m.done(); cloth = m.m
m = Mat('M_ParkFlag', two_sided=True, used_with_nanite=False, shading_model=unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE); m.map('Map', f'{TEXS}/T_White_C'); m.give('Uv', m.node('TextureCoordinate')); m.wet()  # a flag on its pole, from which it blows away in slow waves
m.sums('float Weave = 0.94 + 0.06 * sin(Uv.x * 2600.0) * sin(Uv.y * 8200.0); Color = Map.xyz * Weave; Rough = 0.78; Spec = 0.25; Through = Map.xyz * 0.5;', dict(Through=F3), dict(Through=P.MP_SUBSURFACE_COLOR))
c = m.node('Custom', description='wind', output_type=F3, code='float A = saturate(Uv.x); float Of = frac(dot(floor(At.xy * 0.0015), float2(0.37, 0.61))) * 6.28; float Gust = 0.75 + 0.25 * sin(T * 0.7 + Of); float W = sin(A * 4.6 - T * 5.2 + Uv.y * 1.7 + Of) * 0.7 + sin(A * 9.0 - T * 8.7 - Uv.y * 3.1 + Of * 2.0) * 0.3; return Up * (W * A * 16.0 * Gust);'); l = []
for n in ('Uv', 'T', 'Up', 'At'): i = unreal.CustomInput(); i.set_editor_property('input_name', n); l.append(i)
c.set_editor_property('inputs', l); [m.link(m.node(k), c, n) for n, k in (('Uv', 'TextureCoordinate'), ('T', 'Time'), ('Up', 'VertexNormalWS'), ('At', 'ObjectPositionWS'))]
if not lib.connect_material_property(c, '', P.MP_WORLD_POSITION_OFFSET): raise RuntimeError('M_ParkFlag: the wind has no place')
m.done(); flying = m.m
pictures(FOLDER, TEXS, ['T_Wire_C', 'T_Wire_M']); T.update({k: unreal.load_asset(f'{TEXS}/{k}') for k in ('T_Wire_C', 'T_Wire_M')})
m = Mat('M_ParkWire', two_sided=True, used_with_nanite=False, blend_mode=unreal.BlendMode.BLEND_MASKED, dither_opacity_mask=True); m.give('Uv', m.uv(1)); m.picture('Map', 'T_Wire_C', m.uv(1)); m.picture('Shape', 'T_Wire_M', m.uv(1)); m.wet()  # chain link: from afar the mask is a grey between wire and air, which the dither turns into something to look through
m.sums('float Blur = saturate(fwidth(Spot.x) * 60.0); Color = Map.xyz * 0.62; Metal = 0.9; Rough = Shape.z; Normal = normalize(float3((Shape.xy - 0.5) * 1.6, 1.0)); Shade = Shape.w; Hole = lerp(saturate((Map.w - 0.5) / max(fwidth(Map.w), 0.05) + 0.5), Map.w, Blur);'.replace('Spot', 'Uv'), dict(Hole=F1), dict(Hole=P.MP_OPACITY_MASK)); wire = m.m
skins = {n: instance('MI_Park_' + n, cloth if n.startswith('Cloth') else flying if n.startswith('Flag') else basic, PLACE + '/Materials', dict(Rough0=q['rough']) if n.startswith('Cloth') else {} if n.startswith('Flag') else dict(Rough0=q['rough'], Metal0=q['metal'], Worn=q['worn'], Always=q['always']), dict(Colour=q['color']) if n.startswith('Cloth') else {} if n.startswith('Flag') else dict(Colour=q['color'], Shine=q['glow']), dict(Map=T[q['picture']]) if q['picture'] else {}) for n, q in LOOKS.items() if n not in ('Screen', 'Bulb')}
skins |= dict(Wire=wire, CapCloth=instance('MI_Park_Cap', basic, PLACE + '/Materials', dict(Rough0=.85, Metal0=0, Worn=.3), dict(Colour=(.03, .03, .035))), Screen=screen, Bulb=bulb, Stonework=unreal.load_asset(f'{MATS}/M_Concrete'), Pane=instance('MI_Park_Pane', unreal.load_asset(f'{MATS}/M_CarGlass'), PLACE + '/Materials', dict(Tint=.12), dict(Colour=(.05, .06, .062)))); meshes = {}
for x in INFO['models']:
    path, file = f"{PLACE}/{x['file']}", os.path.join(FOLDER, x['file'] + '.rmesh'); solid = not ({'Pane', 'Bulb', 'Cord', 'Wire', 'CapCloth'} & set(x['slots']) or x['file'].startswith('SM_Flag')); mesh = unreal.load_asset(path) if newer(path, file) else unreal.RideEditor.import_parts(file, path, False, solid)  # glass and the tree's lamps are no Nanite meshes
    lost = [s for s in x['slots'] if mesh.get_material(mesh.get_material_index(s)) != skins[s]]; [mesh.set_material(mesh.get_material_index(s), skins[s]) for s in lost]; assets.save_loaded_asset(mesh); meshes[x['file'][3:]] = mesh
# ---- the track itself: rubber on the asphalt and its paint, kerbs, gravel. RideWorld takes MI_<skin>_racepark when it bakes the map, so these must be there before
SURFACES, OWN = (json.load(open(os.path.join(*p))) for p in ((PICTURES, 'surfaces.json'), (FOLDER, 'pictures.json'))); mean = lambda n: 'float3(%s)' % ', '.join(f'{v:.5f}' for v in (SURFACES | OWN)[n]['mean'])
pictures(FOLDER, TEXS, ['T_Pebbles_C', 'T_Pebbles_M']); T.update({k: unreal.load_asset(f'{TEXS}/{k}') for k in ('T_Asphalt_C', 'T_Asphalt_M', 'T_RoadWear', 'T_Concrete_C', 'T_Concrete_M')})
def far(m): m.give('Depth', m.node('PixelDepth'))  # centimetres
def track(name, paint=None):
    m = Mat(name); m.give('Uv', m.uv(1)); m.give('Beside', m.uv(1, pair=1)); m.give('Rub', m.uv(1, pair=2)); m.picture('GrainC', 'T_Asphalt_C', m.uv(2)); m.picture('GrainM', 'T_Asphalt_M', m.uv(2)); m.picture('FarC', 'T_Asphalt_C', m.world('rg', 10.6)); m.picture('Wear', 'T_RoadWear', m.uv(8, 16)); m.picture('Macro', 'T_Macro', m.world('rg', 64)); m.wet(); m.snowy(); far(m); m.number('Age', .14)
    code = f'Color = S.Asphalt(Uv.x, {"-3.0" if paint else "min(Beside.x, -1.0)"}, GrainC, GrainM, FarC, Wear, Macro, {mean("Asphalt")}, Rub.x, 0.0, 1.0, Age, Wet, Normal, Rough, Spec, Shade, Spare);'  # nothing is swept from the side onto a race track
    if paint: code += f'\nColor = S.Paint(Color, float3({paint}), Beside.x, GrainC, Wear, Macro, 0.1, Age, Wet, Normal, Rough, Spec, Shade, Spare);'
    m.sums(code + '\nColor = S.Rubbered(Color, Uv.x, Uv.y, Rub.x, Rub.y, Depth * 0.01, GrainC, Macro, Normal, Rough, Spec, Shade); Color = S.Lying(Color, Snow, Up.z, GrainC.w, Macro, Normal, Rough, Spec, Shade);')
track('MI_Asphalt_racepark'); track('MI_White_racepark', '0.62, 0.60, 0.54')
for name in ('M_Kerb', 'M_Gravel'):
    m = Mat(name); m.give('Uv', m.uv(1)); m.give('Beside', m.uv(1, pair=1)); what, size = ('Concrete', 2.) if name == 'M_Kerb' else ('Pebbles', OWN['Pebbles']['size']); [m.picture('Scan' + k, f'T_{what}_{k}', m.uv(size)) for k in 'CM']; m.picture('Macro', 'T_Macro', m.world('rg', 9. if name == 'M_Kerb' else 23.)); m.wet(); m.snowy()
    m.sums(('Color = S.KerbStone(Uv.x, Uv.y, Beside.x, ScanC, ScanM, Macro, Wet, Normal, Rough, Spec, Shade);' if name == 'M_Kerb' else f'Color = S.GravelBed(Uv.x, Uv.y, Beside.x, ScanC, ScanM, {mean("Pebbles")}, Macro, Wet, Normal, Rough, Spec, Shade);') + ' Color = S.Lying(Color, Snow, Up.z, ScanC.w, Macro, Normal, Rough, Spec, Shade);')
if 'parts' in sys.argv[1:]: unreal.log(f'{len(meshes)} parts of the race park are ready')
else:
    WORLD = 'world' in sys.argv[1:]; levels.load_level('/Game/Maps/' + ('World' if WORLD else 'Racepark')); LAND = json.load(open(os.path.join(ROOT, 'unreal', 'Data', 'racepark.json')))['things']; [t.update(x=t['x'] + 12992, y=t['y'] + 20, z=t['z'] - 960) for t in LAND if WORLD]  # where the race park lies on the big map: tools/world/ride.py
    [actors.destroy_actor(a) for a in actors.get_all_level_actors() if 'RidePark' in [str(t) for t in a.tags]]; count = 0
    def stand(name, t, along=0., tag=None):
        """One part at a thing's place, or so many metres along it. Gives back what it has put there last."""
        global count
        a_ = math.radians(t['turn']); x, z = t['x'] + math.cos(a_) * along, t['z'] + math.sin(a_) * along
        for part in (name, name + 'Glass'):
            if part not in meshes: continue
            a = actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(x * 100, z * 100, t['y'] * 100), unreal.Rotator(roll=0, pitch=t.get('pitch', 0), yaw=t['turn'])); a.set_actor_label('Park' + part); a.set_folder_path('Park/' + t['kind']); a.tags = ['RidePark'] + ([tag] if tag else []); c = a.static_mesh_component; c.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION); c.set_static_mesh(meshes[part]); count += 1  # what is solid is in racepark.ride
        return a
    def many(label, kinds, things):  # hundreds of the same: one actor for all of them
        global count
        if not things: return
        names = sorted({kinds(t) for t in things}); a = unreal.RideEditor.put_many('Park' + label, [pool[n] for n in names], [names.index(kinds(t)) for t in things], [unreal.Transform(unreal.Vector(t['x'] * 100, t['z'] * 100, t['y'] * 100), unreal.Rotator(roll=0, pitch=t.get('pitch', 0), yaw=t['turn']), unreal.Vector(1, 1, 1)) for t in things]); a.set_folder_path('Park'); a.tags = ['RidePark']; count += len(things)
    pool = dict(meshes); fences = [t for t in LAND if t['kind'] == 'Fence']; many('Fences', lambda t: 'Fence', fences); many('FenceWire', lambda t: 'FenceWire', fences); many('Boards', lambda t: t['kind'], [t for t in LAND if t['kind'][:2] == 'Ad']); many('Flags', lambda t: t['kind'], [t for t in LAND if t['kind'].startswith('Flag')])
    cars = [t for t in LAND if t['kind'] == 'Parked']; has = {c: m for c in {t['car'] for t in cars} if (m := unreal.load_asset('/Game/World/City/SM_Car_' + c))}; pool |= has  # the town's own cars, each its own paint
    if has: known = sorted(has); many('Cars', lambda t: t['car'] if t['car'] in has else known[int(abs(t['x'] * 7)) % len(known)], cars)
    else: unreal.log_warning('no cars on the meadow: unreal_city.py brings them in; run this again after it')
    for t in LAND:
        k = t['kind']
        if k in ('Fence', 'Parked') or k[:2] == 'Ad' or k.startswith('Flag'): continue
        if k == 'Stand': stand(f"Stand{t['rows']}", t)
        elif k == 'PitBuilding': [stand('PitBay', t, (i - (t['bays'] - 1) / 2) * 8) for i in range(t['bays'])]
        elif k == 'PitWall': n = round(t['long'] / 10); [stand('PitWall', t, (i - (n - 1) / 2) * 10) for i in range(n)]
        elif k == 'Marker': stand(f"Marker{t['metres']}", t)
        elif k == 'Board': stand('Board', t, 0, f"ParkBoard{t['lane']}")
        elif k == 'Hoarding': stand('Hoarding', t, 0, 'ParkHoarding')
        elif k == 'Tree': stand('Tree', t, 0, 'ParkTree')
        elif k == 'Gantry': stand('Gantry', t, 0, 'ParkGantry')
        elif k == 'Dyno':  # empty, as it waits for the next car: axles 2.7 m apart
            [stand('DynoUnit', t, s * 1.35) for s in (-1, 1)]; [stand('DynoDrum', dict(t, y=t['y'] + .137), s * 1.35) for s in (-1, 1)]; stand('DynoRamp', t, 1.9); stand('DynoFan', t, 4.65); stand('DynoRamp', dict(t, x=t['x'] - 1.9 * math.cos(math.radians(t['turn'])), z=t['z'] - 1.9 * math.sin(math.radians(t['turn'])), turn=t['turn'] + 180)); stand('DynoDesk', dict(t, z=t['z'] + 2.9, turn=t['turn'] + 90)); stand('DynoPlate', t).set_actor_scale3d(unreal.Vector(1.6, 1, 1))
        elif k == 'Diner':
            mesh = unreal.load_asset('/Game/World/Stops/SM_Diner')  # the one of the canyon, if it has been brought in: its door towards the paddock
            if mesh: meshes['Diner'] = mesh; g = unreal.load_asset('/Game/World/Stops/SM_DinerGlass'); g and meshes.update(DinerGlass=g); stand('Diner', dict(t, turn=t['turn'] + 90))
        elif k == 'Mast':
            stand('Mast', t); s = -1 if abs(t['turn']) < 90 else 1  # towards the strip
            a = actors.spawn_actor_from_class(unreal.SpotLight, unreal.Vector(t['x'] * 100, t['z'] * 100 + s * 60, (t['y'] + 26) * 100), unreal.Rotator(roll=0, pitch=-44, yaw=90 * s)); a.set_actor_label('ParkLight'); a.set_folder_path('Park/Lights'); a.tags = ['RidePark', 'RideNight']; c = a.get_component_by_class(unreal.SpotLightComponent); c.set_mobility(unreal.ComponentMobility.MOVABLE)
            for n, v in dict(intensity_units=unreal.LightUnits.CANDELAS, intensity=52000., attenuation_radius=9000., inner_cone_angle=24., outer_cone_angle=58., use_temperature=True, temperature=5200., cast_shadows=False, source_radius=60., max_draw_distance=42000., max_distance_fade_range=8000., volumetric_scattering_intensity=.5).items(): c.set_editor_property(n, v)
        elif k in meshes: stand(k, t)
        else: unreal.log_warning('nothing is modelled for ' + k)
    levels.save_current_level(); unreal.log(f'{count} things stand at the race park')
