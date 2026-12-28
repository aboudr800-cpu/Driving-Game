"""Builds the materials of the road, its lines, the ground and what stands along the road, inside Unreal. Run make_surfaces.py first, then in the editor's Output Log (Cmd):
    py "<this repository>/tools/unreal/unreal_materials.py"
It may be run again after RideSurface.ush or the pictures change; the materials are made afresh, their instances and MPC_Ride are kept. The sums themselves are in unreal/Shaders/RideSurface.ush."""
import json, os
import unreal
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(os.path.dirname(HERE)); PICTURES = os.path.join(ROOT, 'unreal', 'Import', 'Surfaces'); MATS, TEXS = '/Game/World/Materials', '/Game/World/Textures'
INFO = json.load(open(os.path.join(PICTURES, 'surfaces.json'))); SUMS = open(os.path.join(ROOT, 'unreal', 'Shaders', 'RideSurface.ush'), encoding='utf-8').read()
lib, assets, tools = unreal.MaterialEditingLibrary, unreal.EditorAssetLibrary, unreal.AssetToolsHelpers.get_asset_tools(); F1, F2, F3, F4 = (getattr(unreal.CustomMaterialOutputType, 'CMOT_FLOAT' + k) for k in '1234'); P = unreal.MaterialProperty

# ---- the pictures
SCANS = ('Asphalt', 'Needles', 'Straw', 'Moss', 'Soil', 'Rock', 'Concrete', 'Stone'); NAMES = [f'T_{s}_{k}' for s in SCANS for k in 'CM'] + ['T_Macro', 'T_RoadWear']; tasks = []
for n in NAMES:
    t = unreal.AssetImportTask()
    for k, v in dict(filename=os.path.join(PICTURES, n + '.png'), destination_path=TEXS, destination_name=n, automated=True, replace_existing=True, save=True).items(): t.set_editor_property(k, v)
    tasks.append(t)
tools.import_asset_tasks(tasks); T = {}
for n in NAMES:
    T[n] = t = unreal.load_asset(f'{TEXS}/{n}'); t.set_editor_property('srgb', n.endswith('_C')); t.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_BC7); assets.save_loaded_asset(t)

# ---- the weather, one place for all materials: Wet is 0 dry, .42 damp as in the target pictures, 1 streaming
if assets.does_asset_exist(f'{MATS}/MPC_Ride'): MPC = unreal.load_asset(f'{MATS}/MPC_Ride')
else:
    MPC = tools.create_asset('MPC_Ride', MATS, unreal.MaterialParameterCollection, unreal.MaterialParameterCollectionFactoryNew()); w = unreal.CollectionScalarParameter(); w.set_editor_property('parameter_name', 'Wet'); w.set_editor_property('default_value', .42); MPC.set_editor_property('scalar_parameters', [w]); assets.save_loaded_asset(MPC)

class Mat:
    """One material: a few pictures, one block of sums, and what comes out of it."""
    def __init__(self, name, world_normal=False):
        path = f'{MATS}/{name}'; self.name = name; self.row = 0
        if assets.does_asset_exist(path): self.m = unreal.load_asset(path); lib.delete_all_material_expressions(self.m)
        else: self.m = tools.create_asset(name, MATS, unreal.Material, unreal.MaterialFactoryNew())
        for k, v in dict(used_with_nanite=True, used_with_instanced_static_meshes=True, tangent_space_normal=not world_normal).items(): self.m.set_editor_property(k, v)
        self.ins = []
    def node(self, kind, **props):
        e = lib.create_material_expression(self.m, getattr(unreal, 'MaterialExpression' + kind), -1400, self.row * 130); self.row += 1
        for k, v in props.items(): e.set_editor_property(k, v)
        return e
    def link(self, a, b, into='', out=''):
        if not lib.connect_material_expressions(a, out, b, into): raise RuntimeError(f'{self.name}: cannot connect {a.get_name()}.{out} to {b.get_name()}.{into}')
    def uv(self, across, along=None, pair=0): return self.node('TextureCoordinate', coordinate_index=pair, u_tiling=1 / across, v_tiling=1 / (along or across))
    def world(self, axes, metres, flip=False):
        """The place in the world, two of its axes, as a picture's place. flip: the second one upside down, for walls."""
        if not hasattr(self, 'pos'): self.pos = self.node('WorldPosition')
        k = self.node('ComponentMask', **{c: c in axes for c in 'rgba'}); self.link(self.pos, k); s = self.node('Constant2Vector', r=.01 / metres, g=(-.01 if flip else .01) / metres); m = self.node('Multiply'); self.link(k, m, 'A'); self.link(s, m, 'B'); return m
    def give(self, name, e, out=''): self.ins.append((name, e, out))
    def picture(self, name, tex, at):
        color = tex.endswith('_C'); e = self.node('TextureSample', texture=T[tex], sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_COLOR if color else unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR, sampler_source=unreal.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS); self.link(at, e); self.give(name, e, 'RGBA')
    def number(self, name, value): self.give(name, self.node('ScalarParameter', parameter_name=name, default_value=value))
    def wet(self): self.give('Wet', self.node('CollectionParameter', collection=MPC, parameter_name='Wet'))
    def sums(self, code, outs, metal=False):
        """code sets Color, Normal, Rough, Spec, Shade and Metal."""
        c = self.node('Custom', description=self.name, output_type=F3, code='#define OUT(T) out T\n#define INOUT(T) inout T\nstruct FRideSurface\n{\n' + SUMS + '\n};\n#undef OUT\n#undef INOUT\nFRideSurface S; float3 Color; Normal = float3(0, 0, 1); Rough = 1; Spec = 0.5; Shade = 1; Metal = 0; float Spare;\n' + code + '\nreturn Color;'); ins = []
        for n, _, _ in self.ins: i = unreal.CustomInput(); i.set_editor_property('input_name', n); ins.append(i)
        c.set_editor_property('inputs', ins); more = []
        for n, k in (('Normal', F3), ('Rough', F1), ('Spec', F1), ('Shade', F1), ('Metal', F1)): o = unreal.CustomOutput(); o.set_editor_property('output_name', n); o.set_editor_property('output_type', k); more.append(o)
        c.set_editor_property('additional_outputs', more)
        for n, e, out in self.ins: self.link(e, c, n, out)
        for out, to in (('return', P.MP_BASE_COLOR), ('Normal', P.MP_NORMAL), ('Rough', P.MP_ROUGHNESS), ('Spec', P.MP_SPECULAR), ('Shade', P.MP_AMBIENT_OCCLUSION), ('Metal', P.MP_METALLIC)):
            if not lib.connect_material_property(c, out, to) and not (out == 'return' and lib.connect_material_property(c, '', to)): raise RuntimeError(f'{self.name}: {out} has no place')
        lib.recompile_material(self.m); assets.save_loaded_asset(self.m); unreal.log('made ' + self.name)
def mean(name): return 'float3(%s)' % ', '.join(f'{v:.5f}' for v in INFO[name]['mean'])

# ---- asphalt and paint
def asphalt(name, paint=None, edge=None, dust=.1, lane=1.85, plain=False):
    m = Mat(name); m.give('Uv', m.uv(1)); m.give('Beside', m.uv(1, pair=1)); m.picture('GrainC', 'T_Asphalt_C', m.uv(2)); m.picture('GrainM', 'T_Asphalt_M', m.uv(2)); m.picture('FarC', 'T_Asphalt_C', m.world('rg', 10.6)); m.picture('Wear', 'T_RoadWear', m.uv(8, 16)); m.picture('Macro', 'T_Macro', m.world('rg', 64)); m.wet()
    m.number('Age', .35); m.number('Lane', lane); m.number('Between', 0); m.number('Lanes', 1); at = 'Beside.x' if edge is None and not plain else f'{edge if edge is not None else -5.:.2f}'
    code = f'Color = S.Asphalt({"100.0" if plain else "Uv.x"}, {at}, GrainC, GrainM, FarC, Wear, Macro, {mean("Asphalt")}, Lane, Between, Lanes, Age, Wet, Normal, Rough, Spec, Shade, Spare);'
    if paint: code += f'\nColor = S.Paint(Color, float3({paint}), Beside.x, GrainC, Wear, Macro, {dust}, Age, Wet, Normal, Rough, Spec, Shade, Spare);'
    m.sums(code, None); return m.m
road = [asphalt('M_Asphalt'), asphalt('M_White', '0.62, 0.60, 0.54', -.35, .5), asphalt('M_Yellow', '0.58, 0.30, 0.025', -3.)]; asphalt('M_Paving', plain=True)
for of, numbers in dict(canyon=dict(Lane=2.35, Age=.5), highway=dict(Lane=3.2, Between=3.6, Lanes=3, Age=.25)).items():  # RideWorld takes MI_<skin>_<map> where there is one
    for m, skin in zip(road, ('Asphalt', 'White', 'Yellow')):
        name = f'MI_{skin}_{of}'; i = unreal.load_asset(f'{MATS}/{name}') if assets.does_asset_exist(f'{MATS}/{name}') else tools.create_asset(name, MATS, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew()); lib.set_material_instance_parent(i, m)
        for k, v in numbers.items(): lib.set_material_instance_scalar_parameter_value(i, k, v)
        assets.save_loaded_asset(i)

# ---- the ground. Its normals are the world's own, so that rock can be laid on from three sides
m = Mat('M_Land', world_normal=True); m.give('Beside', m.uv(1, pair=1)); m.give('Up', m.node('VertexNormalWS')); m.give('Place', m.node('WorldPosition')); m.picture('Macro', 'T_Macro', m.world('rg', 64)); m.wet()
for s, size in (('Needles', 64 / 42), ('Straw', 2.), ('Moss', 2.), ('Soil', 3.2)):
    at = m.uv(size); [m.picture(s + k, f'T_{s}_{k}', at) for k in 'CM']
for side, at in (('A', m.world('gb', 4., True)), ('B', m.uv(4.)), ('D', m.world('rb', 4., True))): [m.picture(f'Rock{k}{side}', f'T_Rock_{k}', at) for k in 'CM']
m.sums(f'''float3 G = normalize(Up); float3 Q = pow(abs(G), 4.0); Q = Q / (Q.x + Q.y + Q.z); float4 RockC = RockCA * Q.x + RockCB * Q.z + RockCD * Q.y; float4 RockM = RockMA * Q.x + RockMB * Q.z + RockMD * Q.y;
Color = S.Land(Beside.y, G.z, Beside.x, Place.z * 0.01, Macro, NeedlesC, NeedlesM, StrawC, StrawM, MossC, MossM, SoilC, SoilM, RockC, RockM, {mean("Needles")}, {mean("Straw")}, {mean("Moss")}, {mean("Soil")}, {mean("Rock")}, Wet, Normal, Rough, Spec, Shade);
float3 Tx = normalize(float3(1, 0, 0) - G * G.x); float3 Ty = normalize(float3(0, 1, 0) - G * G.y); Normal = normalize(Tx * Normal.x + Ty * Normal.y + G * Normal.z);''', None)

# ---- what stands along the road
def built(name, scan, size, want, run, pores):
    m = Mat(name); at = m.uv(size); [m.picture('Scan' + k, f'T_{scan}_{k}', at) for k in 'CM']; m.picture('Macro', 'T_Macro', m.world('rg', 13.)); m.wet(); m.sums(f'Color = S.Built(ScanC, ScanM, {mean(scan)}, float3({want}), Macro, {run}, {pores}, Wet, Normal, Rough, Spec, Shade);', None)
built('M_Concrete', 'Concrete', 2., '0.26, 0.25, 0.23', 1., .8); built('M_Stone', 'Stone', 2., '0.17, 0.155, 0.135', .7, .7); built('M_Lining', 'Concrete', 2., '0.20, 0.195, 0.18', .8, .4)
m = Mat('M_Steel'); m.picture('Macro', 'T_Macro', m.world('rg', 9.)); m.picture('Wear', 'T_RoadWear', m.uv(8, 16)); m.wet(); m.sums('Color = S.Steel(Macro, Wear, Wet, Rough, Metal);', None)
# The needles, twigs and pebbles of RideLitter, which bring their own colours; damp with everything else.
m = Mat('M_Litter'); m.m.set_editor_property('two_sided', True); m.give('RedGreen', m.uv(1, pair=1)); m.give('Blue', m.uv(1, pair=2)); m.wet(); m.sums('Color = float3(RedGreen.x, RedGreen.y, Blue.x); Rough = 0.72; S.Soak(Wet, 0.9, 0.85, Color, Rough, Normal, Spec);', None)
unreal.log('all materials made')
