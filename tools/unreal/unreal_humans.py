"""Inside Unreal 5.8: builds the people of the game out of Epic's ready-made MetaHumans: the clerk, the dealer, and the six guys and six girls of the menu's page You with their hair, beards and clothes. Not part of unreal_all.py: it asks Epic's servers for textures and rigs, takes minutes for each person, and needs somebody signed in to an Epic account.
In the Output Log (Cmd), with the plugins "MetaHuman Character" and "Hair Strands" on:
    py "<this repository>/tools/unreal/unreal_humans.py" look            lists everything there is to choose from and saves a picture of every ready-made person to unreal/Saved/People
    py "<this repository>/tools/unreal/unreal_humans.py" build Clerk     builds one of them, or several, or all without a name
    py "<this repository>/tools/unreal/unreal_humans.py" note            only writes unreal/Data/people.txt again
Written from Epic's description of the Python interface (dev.epicgames.com, "MetaHuman Creator Python Scripting") and NEVER RUN. If a name is not known, Epic's own examples in Engine/Plugins/MetaHuman/MetaHumanCharacter/Content/Python/examples say what it is called now."""
import json, os, re, sys, traceback
import unreal
ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..')); INTO, SOURCE, LOOKS = '/Game/MetaHumans', '/Game/MetaHumans/Source', '/Game/MetaHumans/Looks'; CHOSEN = os.path.join(ROOT, 'tools', 'unreal', 'humans.json')
sub = unreal.get_editor_subsystem(unreal.MetaHumanCharacterEditorSubsystem); reg = unreal.AssetRegistryHelpers.get_asset_registry(); lib = unreal.EditorAssetLibrary; say = lambda *a: unreal.log('people: ' + ' '.join(map(str, a))); warn = lambda *a: unreal.log_warning('people: ' + ' '.join(map(str, a)))

def assets(kind):  # every asset of a class, wherever it lies, the plugins' own among them
    f = unreal.ARFilter(class_paths=[c for c in kind], recursive_paths=True, recursive_classes=True, package_paths=['/']); return [a for a in reg.get_assets(f)]
PATHS = dict(person=[unreal.TopLevelAssetPath('/Script/MetaHumanCharacter', 'MetaHumanCharacter')], item=[unreal.TopLevelAssetPath('/Script/MetaHumanCharacterPalette', 'MetaHumanWardrobeItem')], groom=[unreal.TopLevelAssetPath('/Script/HairStrandsCore', 'GroomAsset')])
presets = {str(a.asset_name): a for a in assets(PATHS['person']) if not str(a.package_name).startswith(SOURCE)}; items = {str(a.asset_name): a for a in assets(PATHS['item'])}
CFG = json.load(open(CHOSEN, encoding='utf-8'))

def find(words, among, what):  # the first whose name has one of these words, the better ones first
    for w in words:
        hit = sorted((n for n in among if re.search(w, n, re.I)), key=len)
        if hit: return hit[0]
    warn('nothing like', words, 'for', what); return None

def look():
    out = os.path.join(ROOT, 'unreal', 'Saved', 'People'); os.makedirs(out, exist_ok=True); say(len(presets), 'ready-made people:', ', '.join(sorted(presets))); say(len(items), 'things to wear:', ', '.join(sorted(items)))
    for n, a in presets.items():
        try:
            t = unreal.AssetExportTask(); t.object = a.get_asset(); t.filename = os.path.join(out, n + '.png'); t.automated = True; t.replace_identical = True; t.exporter = unreal.ThumbnailExporterPNG() if hasattr(unreal, 'ThumbnailExporterPNG') else None
            if t.exporter: unreal.Exporter.run_asset_export_task(t)
        except Exception as e: warn(n, 'has no picture:', e)
    json.dump(dict(people=sorted(presets), items=sorted(items)), open(os.path.join(out, 'list.json'), 'w'), indent=1); say('list and pictures are in', out, '- without pictures, open the Presets of any MetaHuman Character and look there. Then write the names into tools/unreal/humans.json')

def put_on(c, slot, name):
    item = items[name].get_asset(); key = c.internal_collection.try_add_item_from_wardrobe_item(slot, item); key = key[-1] if isinstance(key, tuple) else key; pick = unreal.MetaHumanPipelineSlotSelection(); pick.set_editor_property('slot_name', slot); pick.set_editor_property('selected_item', key); c.internal_collection.default_instance.try_add_slot_selection(pick)

def body(c, want):  # centimetres and so on, by the names Unreal shows
    if not want: return
    all_ = list(sub.get_body_constraints(c)); by = {str(x.name).lower().replace(' ', '_'): x for x in all_}
    for k, v in want.items():
        if k in by: by[k].is_active = True; by[k].target_measurement = float(v)
        else: warn('a body has no', k, '- it has', ', '.join(by))
    sub.set_body_constraints(c, all_); sub.commit_body_state(c)

def build(name, p, worn=None, to=None):
    to = to or name; src = presets.get(p.get('from', '')); src = src or (presets.get(find(p['like'], presets, name) or '') if p.get('like') else None)
    if not src: warn(name, 'has no face yet: run this with look, choose somebody and write the name into from in tools/unreal/humans.json'); return False
    path = f'{SOURCE}/{to}'; lib.delete_asset(path) if lib.does_asset_exist(path) else None; c = lib.duplicate_asset(str(src.package_name), path)
    if not c or not sub.try_add_object_to_edit(c): warn(name, 'cannot be edited'); return False
    try:
        body(c, p.get('body')); wear = dict(CFG['wear'].get(p.get('wears', ''), {}), **(worn or {}))
        for slot, words in dict(p.get('hair', {}), **wear).items():
            n = find(words, items, f'{to}, {slot}') if words else None
            if n:
                try: put_on(c, slot, n)
                except Exception as e: warn(to, slot, n, e)
        r = unreal.MetaHumanCharacterTextureRequestParams(); r.blocking, r.report_progress = True, False; sub.request_texture_sources(c, r); r = unreal.MetaHumanCharacterAutoRiggingRequestParams(); r.blocking, r.report_progress, r.rig_type = True, False, unreal.MetaHumanRigType.JOINTS_ONLY; sub.request_auto_rigging(c, r); lib.save_loaded_asset(c)
        b = unreal.MetaHumanCharacterEditorBuildParameters(); b.pipeline_type, b.pipeline_quality = unreal.MetaHumanDefaultPipelineType.OPTIMIZED, unreal.MetaHumanQualityLevel.HIGH; b.absolute_build_path = f'{INTO}/{to}'; b.common_folder_path = f'{INTO}/Common'; sub.build_meta_human(c, b)
    finally: sub.remove_object_to_edit(c)
    lib.save_directory(f'{INTO}/{to}', False, True); lib.save_directory(f'{INTO}/Common', False, True); ok = bp(to) is not None; say(to, 'from', str(src.asset_name), 'is there' if ok else 'was built, but there is no BP_' + to); return ok

def bp(name):  # wherever the build has put it; the game looks for /Game/MetaHumans/<name>/BP_<name>
    want = f'{INTO}/{name}/BP_{name}'
    if lib.does_asset_exist(want): return want
    for a in lib.list_assets(f'{INTO}/{name}', True, False):
        a = a.split('.')[0]
        if a.endswith('/BP_' + name): lib.rename_asset(a, want); return want
    return None
def parts(name):  # the components of a person: what the game will find on them
    path = bp(name)
    if not path: return []
    actor = unreal.get_default_object(unreal.load_object(None, f'{path}.BP_{name}_C')); s = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem); b = unreal.load_asset(path); out = []
    for h in s.k2_gather_subobject_data_for_blueprint(b):
        o = unreal.SubobjectDataBlueprintFunctionLibrary.get_object(s.k2_find_subobject_data_from_handle(h))
        if isinstance(o, unreal.MeshComponent): out.append((o.get_name().replace('_GEN_VARIABLE', ''), o))
    return out

def binding(groom, face, name):  # a groom sits on one face only through a binding made for it
    path = f'{LOOKS}/{name}'
    if not lib.does_asset_exist(path): b = unreal.GroomLibrary.create_new_groom_binding_asset_with_path(path, groom, face, 100, None, 0) if hasattr(unreal.GroomLibrary, 'create_new_groom_binding_asset_with_path') else None; b and lib.save_loaded_asset(b)
    return path if lib.does_asset_exist(path) else None

def note():
    out, inks = {}, dict(hair=set(), top=set(), bottom=set(), shoes=set()); full = lambda p: f"{p}.{p.split('/')[-1]}"
    def names(o):  # which colours of its materials are for what, by their names
        for i in range(o.get_num_materials()):
            m = o.get_material(i)
            for n in map(str, unreal.MaterialEditingLibrary.get_vector_parameter_names(m)) if m else ():
                for k, w in dict(hair=r'(dye|hair).*colou?r|colou?r.*(dye|hair)', top=r'primary.*(shirt|top|hood|jacket|torso)', bottom=r'primary.*(pant|jean|bottom|trouser|short|leg)', shoes=r'primary.*(shoe|boot|sneaker|feet)').items():
                    if re.search(w, n, re.I): inks[k].add(n)
    for sex in ('Guy', 'Girl'):
        there = [n for n in (f'{sex}{i + 1}' for i in range(6)) if bp(n)]
        for n in there:
            out[f'person {n}'] = f'{bp(n)}.BP_{n}_C'; own = dict(parts(n)); [names(o) for o in own.values()]; face = own.get('Face'); mesh = face and face.get_editor_property('skeletal_mesh_asset')
            for word in ('hair', 'beard'):
                for i, like in enumerate(CFG['styles'][sex].get(word, [])):
                    item = find(like, items, f'{sex} {word} {i}') if like else None
                    if not item: continue
                    g = items[item].get_asset().get_editor_property('principal_asset'); g = g.load_synchronous() if hasattr(g, 'load_synchronous') else g
                    if not isinstance(g, unreal.GroomAsset) or not mesh: warn(item, 'is no groom'); continue
                    b = binding(g, mesh, f'{n}_{word}{i}'); 
                    if b: out[f'{word} {sex} {i}'] = g.get_path_name(); out[f'{word} on {n} {i}'] = full(b)
        for i in range(4):  # clothes: taken from somebody of the same build who wears them
            who = f'Wears{sex}{i}'
            for cn, o in parts(who):
                m = o.get_editor_property('skeletal_mesh_asset') if isinstance(o, unreal.SkeletalMeshComponent) else None
                if m and cn not in ('Face', 'Body'): out[f'clothes {sex} {i} {cn}'] = m.get_path_name(); names(o)
    for k, v in inks.items():
        if v: out['ink ' + k] = ','.join(sorted(v))
        else: warn('no material seems to have a colour for', k)
    f = os.path.join(ROOT, 'unreal', 'Data', 'people.txt'); open(f, 'w', encoding='utf-8').write('\n'.join(f'{k} = {v}' for k, v in out.items()) + '\n'); say(len(out), 'choices written to', f)

what, names_ = (sys.argv[1] if len(sys.argv) > 1 else 'look'), sys.argv[2:]
if what == 'look': look()
if what == 'build':
    jobs = {n: (p, None) for n, p in CFG['people'].items()}; [jobs.__setitem__(f'Wears{s}{i}', (dict(CFG['people'][s + '1']), CFG['wear'][w])) for s in ('Guy', 'Girl') for i, w in enumerate(CFG['clothes'])]
    for n, (p, worn) in jobs.items():
        if names_ and n not in names_: continue
        if not names_ and bp(n): say(n, 'is there already'); continue
        try: build(n, p, worn)
        except Exception: warn(n, traceback.format_exc())
if what in ('build', 'note'):
    try: note()
    except Exception: warn(traceback.format_exc())
