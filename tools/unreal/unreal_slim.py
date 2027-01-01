"""Inside Unreal: makes the people's skin no finer than anybody can see. Every body has its bumps (T_Body_N) and its shine (T_Body_SRMF) in pictures far finer than its colors, and most of it is under clothes: 1.7 GB of the 13 in the pack.
    unreal_slim.py          half the width, never under 4096: the face keeps all it has
    unreal_slim.py look     only says how large they are
Run it again after unreal_humans.py has built people anew. Nothing is thrown away: it only sets "Maximum Texture Size"; 0 there undoes it."""
import sys
import unreal
LEAST = 4096
def main():
    reg = unreal.AssetRegistryHelpers.get_asset_registry(); reg.wait_for_completion(); did = 0
    for a in reg.get_assets_by_path('/Game/MetaHumans', recursive=True, include_only_on_disk_assets=True):
        n = str(a.package_name)
        if n.rsplit('/', 1)[-1] not in ('T_Body_N_VT', 'T_Body_SRMF_VT') or '/Source/' in n: continue
        t = a.get_asset(); size = str(a.get_tag_value('ImportedSize') or a.get_tag_value('Dimensions') or '0x0'); w = int(size.split('x')[0]); most = t.get_editor_property('max_texture_size'); unreal.log(f'slim: {n} {size}, at most {most}')  # the texture itself says 32 until it is made ready
        to = max(LEAST, w // 2)
        if 'look' in sys.argv or most or to >= w: continue
        t.modify(); t.set_editor_property('max_texture_size', to); did += unreal.EditorAssetLibrary.save_loaded_asset(t, False)
    unreal.log(f'slim: {did} made smaller')
if __name__ == '__main__': main()
