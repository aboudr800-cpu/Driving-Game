"""Builds a level to drive in: road, land, plants, car, sky, light, mist and the camera's look, at the place on the forest map that looks most like the target pictures. After unreal_materials.py and unreal_cars.py, in the Output Log (Cmd):
    py "<this repository>/tools/unreal/unreal_scene.py" [mood] [map] [road point] [car]        for example: damp forest 20290 gt2rs
Moods: damp (the target pictures), evening, rain; the player can also change them in the game's menu. Run again with another mood, it only changes the light and the weather of the level that is open, when that level is this one.
Models for the plants are taken from /Game/World/Models/Old, Tree, Young, Fern and Rock (see MODELS.md)."""
import importlib, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ride_editor; importlib.reload(ride_editor)
from ride_editor import *
mood, where, point, car = [*sys.argv[1:], *('damp', 'forest', '781' if 'world' in sys.argv[2:3] else '20290', 'gt2rs')[len(sys.argv) - 1:]][:4]; LEVEL = f'/Game/Maps/{where.capitalize()}'
# The moods are in unreal/Config/Moods.json, which the game reads too. Light as it is measured outdoors: sky (level) in cd/m2, sun in lux, so that lamps of real strength look right against it. ev is what the camera is set to. Fog thickens by its first number; the second is how quickly it thins with height.
MOODS = json.load(open(os.path.join(ROOT, 'unreal', 'Config', 'Moods.json'))); mood = mood.capitalize()
M = MOODS[mood]; LIGHT = M['level']; M['level'] /= json.load(open(os.path.join(PICTURES, 'surfaces.json')))[M['sky']]['mean']; actors, levels, editor = (unreal.get_editor_subsystem(getattr(unreal, k)) for k in ('EditorActorSubsystem', 'LevelEditorSubsystem', 'UnrealEditorSubsystem'))
fresh = editor.get_editor_world().get_path_name().split('.')[0] != LEVEL
if fresh and not (assets.does_asset_exist(LEVEL) and levels.load_level(LEVEL)): levels.new_level(LEVEL)
have = {a.get_actor_label(): a for a in actors.get_all_level_actors()}
def actor(label, kind, at=(0, 0, 0), **props):
    a = have.get(label) or actors.spawn_actor_from_class(kind, unreal.Vector(*at)); a.set_actor_label(label); put(a, **props); return a
def put(o, **props):
    for k, v in props.items(): o.set_editor_property(k, v)

# ---- the sky: a photograph of a real one, on a great ball and as the light it gives
def sky(name):
    path = f'{TEXS}/{name}'
    file, kept = os.path.join(PICTURES, name + '.hdr'), os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()), path.replace('/Game/', '') + '.uasset')
    if not assets.does_asset_exist(path) or os.path.exists(file) and os.path.exists(kept) and os.path.getmtime(file) > os.path.getmtime(kept):
        t = unreal.AssetImportTask(); put(t, filename=os.path.join(PICTURES, name + '.hdr'), destination_path=TEXS, destination_name=name, automated=True, replace_existing=True, save=True); tools.import_asset_tasks([t])
    return unreal.load_asset(path)
photo = sky(M['sky']); m = Mat('M_Sky', two_sided=True, shading_model=unreal.MaterialShadingModel.MSM_UNLIT, used_with_nanite=False); m.give('Way', m.node('CameraVectorWS')); m.number('Level', 1); m.number('Turn', 0); m.give('Tint', m.node('VectorParameter', parameter_name='Tint', default_value=unreal.LinearColor(1, 1, 1, 1)), 'RGB')
t = m.node('TextureSampleParameterCube', parameter_name='Photo', texture=photo, sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR); w = m.node('Custom', description='Way', output_type=F3, code='float A = radians(Turn); return float3(-Way.x * cos(A) + Way.y * sin(A), -Way.x * sin(A) - Way.y * cos(A), -Way.z);'); ins = []
for n in ('Way', 'Turn'): i = unreal.CustomInput(); i.set_editor_property('input_name', n); ins.append(i)
w.set_editor_property('inputs', ins); [m.link(e, w, n, o) for n, e, o in m.ins if n in ('Way', 'Turn')]; m.link(w, t); m.give('Photo', t, 'RGB'); m.ins = [k for k in m.ins if k[0] not in ('Way', 'Turn')]
m.sums('Color = 0; Glow = min(Photo, 40.0) * Level * Tint;', dict(Glow=F3), dict(Color=None, Normal=None, Rough=None, Spec=None, Shade=None, Metal=None, Glow=P.MP_EMISSIVE_COLOR)); INFO = json.load(open(os.path.join(PICTURES, 'surfaces.json'))); looks = {k: instance(f'MI_Sky_{k}', m.m, numbers=dict(Level=v['level'] / INFO[v['sky']]['mean'], Turn=v['turn']), maps=dict(Photo=sky(v['sky']))) for k, v in MOODS.items()}; look = looks[mood]
ball = actor('Sky', unreal.StaticMeshActor); put(ball.static_mesh_component, static_mesh=unreal.load_asset('/Engine/EngineSky/SM_SkySphere'), cast_shadow=False, affect_dynamic_indirect_lighting=False, visible_in_ray_tracing=False); ball.static_mesh_component.set_material(0, look); ball.set_actor_scale3d(unreal.Vector(*[1200 if where == 'world' else 400] * 3))  # the big map is 36 km wide: nobody may come near its edge
light = actor('SkyLight', unreal.SkyLight).get_component_by_class(unreal.SkyLightComponent); put(light, mobility=unreal.ComponentMobility.MOVABLE, source_type=unreal.SkyLightSourceType.SLS_SPECIFIED_CUBEMAP, cubemap=photo, source_cubemap_angle=M['turn'], cubemap_resolution=256, intensity=M['level'], lower_hemisphere_is_black=False, volumetric_scattering_intensity=1.)
sun = actor('Sun', unreal.DirectionalLight); sun.set_actor_rotation(unreal.Rotator(roll=0, pitch=-M['high'], yaw=200), False); put(sun.get_component_by_class(unreal.DirectionalLightComponent), mobility=unreal.ComponentMobility.MOVABLE, intensity=M['sun'], light_source_angle=M['soft'], use_temperature=True, temperature=M['warm'], cast_volumetric_shadow=True, volumetric_scattering_intensity=1.6, atmosphere_sun_light=False)

# ---- the mist: thin everywhere, and light hangs in it
fog = actor('Mist', unreal.ExponentialHeightFog).get_component_by_class(unreal.ExponentialHeightFogComponent); tint = unreal.LinearColor(*(v * LIGHT * .55 for v in M['tint']), 1.)
put(fog, fog_density=M['fog'][0], fog_height_falloff=M['fog'][1], fog_inscattering_luminance=tint, fog_max_opacity=1., enable_volumetric_fog=True, volumetric_fog_scattering_distribution=.55, volumetric_fog_distance=12000., volumetric_fog_extinction_scale=1., volumetric_fog_albedo=unreal.Color(r=232, g=236, b=240, a=255))

# ---- the camera: exposed for the road, colours held back, a little bloom; no film grain and no motion blur: it should look like real life, not like a film
v = actor('Look', unreal.PostProcessVolume, unbound=True); s = v.get_editor_property('settings'); grade = lambda x, all_=1.: unreal.Vector4(x, x, x, all_)
for k, x in dict(auto_exposure_method=unreal.AutoExposureMethod.AEM_HISTOGRAM, auto_exposure_min_brightness=M['ev'][0], auto_exposure_max_brightness=M['ev'][1], auto_exposure_bias=-.6, auto_exposure_speed_up=2.5, auto_exposure_speed_down=1.2, bloom_intensity=.45, vignette_intensity=.38, film_grain_intensity=0., sharpen=.1, scene_fringe_intensity=0.,
                 motion_blur_amount=0., motion_blur_max=0., motion_blur_target_fps=0, color_saturation=grade(M['saturation']), color_contrast=grade(M['contrast']), color_gain_shadows=unreal.Vector4(.95, .99, 1.05, 1.), lumen_front_layer_translucency_reflections=True, lumen_max_roughness_to_trace_reflections=.45, lumen_reflection_quality=1., lumen_final_gather_quality=1.).items(): s.set_editor_property('override_' + k, True); s.set_editor_property(k, x)
v.set_editor_property('settings', s)
now = MPC.get_editor_property('scalar_parameters')
for w in now:
    if str(w.get_editor_property('parameter_name')) == 'Wet': w.set_editor_property('default_value', M['wet'])
MPC.set_editor_property('scalar_parameters', now); assets.save_loaded_asset(MPC)

# ---- what stands in it, the first time only
if 'Land' not in have:
    land = actor('Land', unreal.RideWorld, map_name=where, around_point=int(point), reach=400.); land.bake()
    trees = actor('Forest', unreal.RideForest, map_name=where); trees.make_litter()
    actor('Car', unreal.RideCar, car_id=car, map_name=where, start_point=int(point))
# ---- the forest's models, every time, so that newly fetched ones appear in a level that is there already
for trees in [a for a in actors.get_all_level_actors() if isinstance(a, unreal.RideForest)]:
    for kind in ('Old', 'Tree', 'Young', 'Fern', 'Rock', 'Log', 'Stump', 'Grass', 'Shrub'):
        of = lambda *places: [a for at in [next((p for p in places if assets.does_directory_exist(p)), None)] if at for a in map(unreal.load_asset, assets.list_assets(at, recursive=True)) if isinstance(a, unreal.StaticMesh)]; found = of(f'/Game/World/Models/{where}/{kind}', f'/Game/World/Models/{kind}');  # a map's own models before those of the forest
        r = unreal.RideModels(); r.set_editor_property('meshes', found); r.set_editor_property('dry', of(f'/Game/World/Models/canyon/{kind}') if where == 'world' else []); trees.set_editor_property(kind.lower(), r)
        if not found: unreal.log_warning(f'no models in /Game/World/Models/{kind} yet')
levels.save_current_level(); unreal.log(f'{LEVEL} is ready, mood {mood}. Press Play; W A S D to drive, L for the lights.')
