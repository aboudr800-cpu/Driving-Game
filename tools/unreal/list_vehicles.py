"""Inside Unreal: writes down what a pack of vehicles holds, for fitting it to the traffic: every mesh with its size, triangles, skeleton and materials. In the Output Log (Cmd):
    py "<this repository>/tools/unreal/list_vehicles.py" /Game/<folder of the pack>
Writes tools/unreal/vehicles.txt. Only names and numbers, nothing of the pack itself."""
import os, sys, unreal
folder = sys.argv[1] if len(sys.argv) > 1 else '/Game/Vehicle'; out = []; seen = {}
for path in sorted(unreal.EditorAssetLibrary.list_assets(folder, recursive=True, include_folder=False)):
    kind = str(unreal.EditorAssetLibrary.find_asset_data(path).asset_class_path.asset_name); seen[kind] = seen.get(kind, 0) + 1
    if kind not in ('StaticMesh', 'SkeletalMesh'): continue
    m = unreal.load_asset(path); b = m.get_bounds(); o, e = b.origin, b.box_extent; still = kind == 'StaticMesh'
    slots = [f"{s.material_slot_name}={s.material_interface.get_name() if s.material_interface else '-'}" for s in (m.static_materials if still else m.materials)]
    out.append(f"{path.split('.')[0]} | {kind} | {m.get_num_triangles(0) if still else '-'} triangles | middle {o.x:.0f} {o.y:.0f} {o.z:.0f} | size {e.x * 2:.0f} {e.y * 2:.0f} {e.z * 2:.0f} cm | {', '.join(slots)}")
to = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'vehicles.txt'); open(to, 'w', encoding='utf-8').write(f"{folder}: {seen}\n" + '\n'.join(out) + '\n'); unreal.log(f'{len(out)} meshes written to {to}')
