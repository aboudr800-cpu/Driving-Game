"""Inside Unreal: brings in the pictures the menu draws with, from tools/unreal/pictures (and pictures/home, the page House: made by houses/samples.py) to /Game/UI. Part of unreal_all.py."""
import glob, os
import unreal
HERE = os.path.dirname(os.path.abspath(__file__)); INTO = '/Game/UI'; assets = unreal.EditorAssetLibrary; files = {os.path.basename(f)[:-4]: f for f in sorted(glob.glob(os.path.join(HERE, 'pictures', 'T_*.png')) + glob.glob(os.path.join(HERE, 'pictures', 'home', 'T_*.jpg')))}; names = list(files); tasks = []
for n in names:
    t = unreal.AssetImportTask()
    for k, v in dict(filename=files[n], destination_path=INTO, destination_name=n, automated=True, replace_existing=True, save=True).items(): t.set_editor_property(k, v)
    tasks.append(t)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
for n in names:
    t = unreal.load_asset(f'{INTO}/{n}')
    for k, v in dict(srgb=True, compression_settings=unreal.TextureCompressionSettings.TC_BC7, lod_group=unreal.TextureGroup.TEXTUREGROUP_UI, mip_gen_settings=unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS, never_stream=True, address_x=unreal.TextureAddress.TA_CLAMP, address_y=unreal.TextureAddress.TA_CLAMP).items(): t.set_editor_property(k, v)
    assets.save_loaded_asset(t)
unreal.log(f'made {len(names)} pictures for the menu')
