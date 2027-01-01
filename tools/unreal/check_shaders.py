"""Inside Unreal: compiles every material of the project for the graphics card and says which do not work. Unreal itself only says so once a thing is seen, and shows a grey chequered pattern in its place.
    build.mjs runs scripts like this one; by hand, in the Output Log (Cmd): py "<this repository>/tools/unreal/check_shaders.py" [/Game/World]"""
import sys
import unreal
WHERE = sys.argv[1] if len(sys.argv) > 1 else '/Game'; lib = unreal.MaterialEditingLibrary
found = [a for a in unreal.AssetRegistryHelpers.get_asset_registry().get_assets_by_path(WHERE, True) if str(a.asset_class_path.asset_name) == 'Material']; bad = []
for a in found:
    m = a.get_asset(); s = lib.get_statistics(m) if m else None
    if s is None or s.num_pixel_shader_instructions <= 0: bad.append(str(a.package_name))
unreal.log(f'shaders: {len(found)} materials, {len(bad)} to look at'); [unreal.log_warning('shaders: ' + b) for b in bad]
