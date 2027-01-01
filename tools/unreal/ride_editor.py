"""What the scripts that run inside Unreal share: bringing in pictures, the one number for the weather, and materials made of a few pictures and a block of sums from RideSurface.ush."""
import json, os
import unreal
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(os.path.dirname(HERE)); PICTURES = os.path.join(ROOT, 'unreal', 'Import', 'Surfaces'); MATS, TEXS = '/Game/World/Materials', '/Game/World/Textures'
SUMS = open(os.path.join(ROOT, 'unreal', 'Shaders', 'RideSurface.ush'), encoding='utf-8').read()
lib, assets, tools = unreal.MaterialEditingLibrary, unreal.EditorAssetLibrary, unreal.AssetToolsHelpers.get_asset_tools(); F1, F2, F3, F4 = (getattr(unreal.CustomMaterialOutputType, 'CMOT_FLOAT' + k) for k in '1234'); P = unreal.MaterialProperty; T = {}

def pictures(folder, into, names):
    """Imports <folder>/<name>.png. Names ending in _C are colours, in _N normal maps for lighting as they are, the rest plain numbers."""
    tasks = []
    for n in names:
        t = unreal.AssetImportTask()
        for k, v in dict(filename=os.path.join(folder, n + '.png'), destination_path=into, destination_name=n, automated=True, replace_existing=True, save=True).items(): t.set_editor_property(k, v)
        tasks.append(t)
    tools.import_asset_tasks(tasks)
    for n in names:
        T[n] = t = unreal.load_asset(f'{into}/{n}'); t.set_editor_property('srgb', n.endswith('_C')); t.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_BC7); assets.save_loaded_asset(t)
def dress(mesh, made, slots):
    """Puts the materials on a mesh, and says whether any was another one before: to set even the same one builds the whole mesh again, a minute for a tree."""
    new = False
    for s in slots:
        i = mesh.get_material_index(s); old = mesh.get_material(i)
        if old is None or old.get_path_name() != made[s].get_path_name(): mesh.set_material(i, made[s]); new = True
    return new
def instance(name, parent, folder=MATS, numbers={}, colours={}, maps={}):
    if assets.does_asset_exist(f'{folder}/{name}'):  # nothing new: saving it again takes most of a second, and a car has a hundred
        i = unreal.load_asset(f'{folder}/{name}'); near = lambda a, b: abs(a - b) <= 1e-5 + 1e-4 * abs(b); path = lambda t: t.get_path_name() if t else ''
        if path(i.get_editor_property('parent')) == path(parent) and all(near(lib.get_material_instance_scalar_parameter_value(i, k), v) for k, v in numbers.items()) and all(all(near(a, b) for a, b in zip((c.r, c.g, c.b, c.a), v)) for k, v in colours.items() for c in [lib.get_material_instance_vector_parameter_value(i, k)]) and all(path(lib.get_material_instance_texture_parameter_value(i, k)) == path(v) for k, v in maps.items()): return i
    i = unreal.load_asset(f'{folder}/{name}') if assets.does_asset_exist(f'{folder}/{name}') else tools.create_asset(name, folder, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew()); lib.set_material_instance_parent(i, parent)
    for k, v in numbers.items(): lib.set_material_instance_scalar_parameter_value(i, k, v)
    for k, v in colours.items(): lib.set_material_instance_vector_parameter_value(i, k, unreal.LinearColor(*v) if len(v) == 4 else unreal.LinearColor(*v, 1.))
    for k, v in maps.items(): lib.set_material_instance_texture_parameter_value(i, k, v)
    assets.save_loaded_asset(i, False); return i  # False: another parent alone does not count as a change, and would be lost

# ---- the weather, one place for all materials: Wet is 0 dry, .42 damp as in the target pictures, 1 streaming
if assets.does_asset_exist(f'{MATS}/MPC_Ride'): MPC = unreal.load_asset(f'{MATS}/MPC_Ride')
else:
    MPC = tools.create_asset('MPC_Ride', MATS, unreal.MaterialParameterCollection, unreal.MaterialParameterCollectionFactoryNew()); w = unreal.CollectionScalarParameter(); w.set_editor_property('parameter_name', 'Wet'); w.set_editor_property('default_value', .42); MPC.set_editor_property('scalar_parameters', [w]); assets.save_loaded_asset(MPC)
if 'Lamps' not in [str(w.get_editor_property('parameter_name')) for w in MPC.get_editor_property('scalar_parameters')]:  # how much brighter signs and tubes are than on a dull day
    w = unreal.CollectionScalarParameter(); w.set_editor_property('parameter_name', 'Lamps'); w.set_editor_property('default_value', 1.); MPC.set_editor_property('scalar_parameters', [*MPC.get_editor_property('scalar_parameters'), w]); assets.save_loaded_asset(MPC)

LIES = ' Color = S.Lying(Color, Snow, Up.z, 0.5, Macro, Normal, Rough, Spec, Shade);'
class Mat:
    """One material: a few pictures, one block of sums, and what comes out of it."""
    def __init__(self, name, world_normal=False, **props):
        path = f'{MATS}/{name}'; self.name = name; self.row = 0
        if assets.does_asset_exist(path): 
            self.m = unreal.load_asset(path)
            for _ in range(40):  # one call leaves some behind, and water may have only one set of its own
                if not lib.get_num_material_expressions(self.m): break
                lib.delete_all_material_expressions(self.m)
            else: raise RuntimeError(f'{name}: old parts will not go away')
        else: self.m = tools.create_asset(name, MATS, unreal.Material, unreal.MaterialFactoryNew())
        for k, v in sorted({**dict(used_with_nanite=True, used_with_voxels=props.get('used_with_nanite', True), used_with_instanced_static_meshes=True, tangent_space_normal=not world_normal), **props}.items(), key=lambda p: p[0] != 'blend_mode'): self.m.set_editor_property(k, v)  # the blend first: a decal or a cloud that is still opaque does not compile
        self.ins = []
    def node(self, kind, **props):
        e = lib.create_material_expression(self.m, getattr(unreal, 'MaterialExpression' + kind), -1400, self.row * 130); self.row += 1
        for k, v in props.items(): e.set_editor_property(k, v)
        return e
    def link(self, a, b, into='', out=''):
        if not lib.connect_material_expressions(a, out, b, into): raise RuntimeError(f'{self.name}: cannot connect {a.get_name()}.{out} to {b.get_name()}.{into}')
    def uv(self, across, along=None, pair=0): return self.node('TextureCoordinate', coordinate_index=pair, u_tiling=1 / across, v_tiling=1 / (along or across))
    def world(self, axes, metres, flip=False):
        """The place in the world, two of its axes, as a picture's place; metres: how much it covers, or a pair, across and along. flip: the second one upside down, for walls."""
        wide, high = metres if isinstance(metres, tuple) else (metres, metres)
        if not hasattr(self, 'pos'): self.pos = self.node('WorldPosition')
        k = self.node('ComponentMask', **{c: c in axes for c in 'rgba'}); self.link(self.pos, k); s = self.node('Constant2Vector', r=.01 / wide, g=(-.01 if flip else .01) / high); m = self.node('Multiply'); self.link(k, m, 'A'); self.link(s, m, 'B'); return m
    def give(self, name, e, out=''): self.ins.append((name, e, out))
    def picture(self, name, tex, at):
        color = tex.endswith('_C'); e = self.node('TextureSample', texture=T[tex], sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_COLOR if color else unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR, sampler_source=unreal.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS); self.link(at, e); self.give(name, e, 'RGBA')
    def number(self, name, value): self.give(name, self.node('ScalarParameter', parameter_name=name, default_value=value))
    def colour(self, name, value): self.give(name, self.node('VectorParameter', parameter_name=name, default_value=unreal.LinearColor(*value)), 'RGB')
    def map(self, name, default, at=None):
        """A picture that each instance may have its own of."""
        first = unreal.load_asset(default); e = self.node('TextureSampleParameter2D', parameter_name=name, texture=first, sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_COLOR if default.endswith('_C') or default.startswith('/Engine/') and first.get_editor_property('srgb') else unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR); self.give(name, e, 'RGBA')
        if at: self.link(at, e)
    def away(self):
        """Away: 0 seen straight on, 1 at a glancing angle. From the mesh's own normal, because the finished one comes out of the same sums."""
        f = self.node('Fresnel', exponent=1., base_reflect_fraction=0.); out = self.node('Multiply'); self.link(self.node('VertexNormalWS'), out, 'A'); self.link(self.node('TwoSidedSign'), out, 'B'); self.link(out, f, 'Normal'); self.give('Away', f)  # turned round when seen from behind, or a windshield is a black mirror from the seat
    def wet(self): self.give('Wet', self.node('CollectionParameter', collection=MPC, parameter_name='Wet'))
    def snowy(self): self.give('Snow', self.node('CollectionParameter', collection=MPC, parameter_name='Snow')); self.give('Up', self.node('VertexNormalWS'))  # snow lies on whatever faces up: see LIES
    def sums(self, code, more=(), to=None, done=True):
        """code sets Color, Normal, Rough, Spec, Shade and Metal, and whatever else is in more: {name: kind}. to says where outputs go that are not the usual ones."""
        c = self.node('Custom', description=self.name, output_type=F3, code='#define OUT(T) out T\n#define INOUT(T) inout T\nstruct FRideSurface\n{\n' + SUMS + '\n};\n#undef OUT\n#undef INOUT\nFRideSurface S; float3 Color; Normal = float3(0, 0, 1); Rough = 1; Spec = 0.5; Shade = 1; Metal = 0; float Spare;\n' + code + '\nreturn Color;'); ins = []; more = dict(more); goes = {**dict(Color=P.MP_BASE_COLOR, Normal=P.MP_NORMAL, Rough=P.MP_ROUGHNESS, Spec=P.MP_SPECULAR, Shade=P.MP_AMBIENT_OCCLUSION, Metal=P.MP_METALLIC), **(to or {})}
        for n, _, _ in self.ins: i = unreal.CustomInput(); i.set_editor_property('input_name', n); ins.append(i)
        c.set_editor_property('inputs', ins); outs = []
        for n, k in (('Normal', F3), ('Rough', F1), ('Spec', F1), ('Shade', F1), ('Metal', F1), *more.items()): o = unreal.CustomOutput(); o.set_editor_property('output_name', n); o.set_editor_property('output_type', k); outs.append(o)
        c.set_editor_property('additional_outputs', outs)
        for n, e, out in self.ins: self.link(e, c, n, out)
        for out, place in goes.items():
            if place is None: continue
            if not lib.connect_material_property(c, 'return' if out == 'Color' else out, place) and not (out == 'Color' and lib.connect_material_property(c, '', place)): raise RuntimeError(f'{self.name}: {out} has no place')
        self.block = c
        if done: self.done()
    def both(self, one, other, share, given):
        """Two materials in one: `one` and `other` give this one their pictures and say their sums; share is a sum, 0 to 1, of what `given` gives, that says how much of the other shows."""
        blocks = []
        for make in (one, other): self.ins = []; code = make(self); self.sums(code, to=dict.fromkeys(('Color', 'Normal', 'Rough', 'Spec', 'Shade', 'Metal')), done=False); blocks.append(self.block)
        self.ins = []; given(self); s = self.node('Custom', description='Share', output_type=F1, code=f'return {share};'); ins = []
        for n, _, _ in self.ins: i = unreal.CustomInput(); i.set_editor_property('input_name', n); ins.append(i)
        s.set_editor_property('inputs', ins); [self.link(e, s, n, out) for n, e, out in self.ins]
        for out, place in dict(Color=P.MP_BASE_COLOR, Normal=P.MP_NORMAL, Rough=P.MP_ROUGHNESS, Spec=P.MP_SPECULAR, Shade=P.MP_AMBIENT_OCCLUSION, Metal=P.MP_METALLIC).items():
            mix = self.node('LinearInterpolate'); self.link(s, mix, 'Alpha')
            for b, into in zip(blocks, 'AB'):
                if not lib.connect_material_expressions(b, 'return' if out == 'Color' else out, mix, into) and not (out == 'Color' and lib.connect_material_expressions(b, '', mix, into)): raise RuntimeError(f'{self.name}: {out} cannot be mixed')
            if not lib.connect_material_property(mix, '', place): raise RuntimeError(f'{self.name}: {out} has no place')
        self.done()
    def done(self): lib.recompile_material(self.m); assets.save_loaded_asset(self.m); unreal.log('made ' + self.name)
