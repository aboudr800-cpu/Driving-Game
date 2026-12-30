"""Inside Unreal 5.8: builds the people of the game out of Epic's ready-made MetaHumans: the clerk, the dealer, and the six guys and six girls of the menu's page You with their hair, beards and clothes. Not part of unreal_all.py: it asks Epic's servers for textures and rigs, takes minutes for each person, and needs somebody signed in to an Epic account.
In the Output Log (Cmd), with the plugins "MetaHuman Character" and "Hair Strands" on:
    py "<this repository>/tools/unreal/unreal_humans.py" look            lists everything there is to choose from (python tools/unreal/people_pictures.py, outside Unreal, makes one picture of all of them)
    py "<this repository>/tools/unreal/unreal_humans.py" build Clerk     builds one of them, or several, or all without a name
    py "<this repository>/tools/unreal/unreal_humans.py" finish [Clerk]  only hair, beard, their colours and those of the clothes, as humans.json has them; a moment, and without Epic's servers
    py "<this repository>/tools/unreal/unreal_humans.py" note            only writes unreal/Data/people.txt again
Run on Unreal 5.8.4: the clerk and the dealer came out of it. If a name is not known, Epic's own examples in Engine/Plugins/MetaHuman/MetaHumanCharacter/Content/Python/examples say what it is called now."""
import json, os, re, sys, traceback
import unreal
ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..')); INTO, SOURCE, LOOKS = '/Game/MetaHumans', '/Game/MetaHumans/Source', '/Game/MetaHumans/Looks'; CHOSEN = os.path.join(ROOT, 'tools', 'unreal', 'humans.json')
sub = unreal.get_editor_subsystem(unreal.MetaHumanCharacterEditorSubsystem); reg = unreal.AssetRegistryHelpers.get_asset_registry(); lib = unreal.EditorAssetLibrary; say = lambda *a: unreal.log('people: ' + ' '.join(map(str, a))); warn = lambda *a: unreal.log_warning('people: ' + ' '.join(map(str, a)))

def assets(kind):  # every asset of a class, wherever it lies, the plugins' own among them
    f = unreal.ARFilter(class_paths=[c for c in kind], recursive_classes=True); return [a for a in reg.get_assets(f) or []]
reg.wait_for_completion() # the editor may just have been opened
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
    json.dump(dict(people=sorted(presets), items=sorted(items)), open(os.path.join(out, 'list.json'), 'w'), indent=1); say('the list is in', out, '- people_pictures.py makes a sheet of all their pictures. Then write the names into tools/unreal/humans.json')

def put_on(c, slot, name):
    item = items[name].get_asset(); key = c.internal_collection.try_add_item_from_wardrobe_item(slot, item); key = key[-1] if isinstance(key, tuple) else key; c.internal_collection.default_instance.set_single_slot_selection(slot, key); return key  # in place of what Epic's person has there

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
        # the rig first: only that signs in to Epic, the textures do not
        r = unreal.MetaHumanCharacterAutoRiggingRequestParams(); r.blocking, r.report_progress, r.rig_type = True, False, unreal.MetaHumanRigType.JOINTS_ONLY; sub.request_auto_rigging(c, r); r = unreal.MetaHumanCharacterTextureRequestParams(); r.blocking, r.report_progress = True, False; sub.request_texture_sources(c, r); lib.save_loaded_asset(c)
        b = unreal.MetaHumanCharacterEditorBuildParameters(); b.pipeline_type, b.pipeline_quality = unreal.MetaHumanDefaultPipelineType.OPTIMIZED, unreal.MetaHumanQualityLevel.HIGH; b.absolute_build_path = f'{INTO}/{to}'; b.common_folder_path = f'{INTO}/Common'; b.enable_wardrobe_item_validation = False
        try: sub.build_meta_human(c, b)
        except RuntimeError as e: warn(to, 'grumbles of Epic\'s own rigs while they are copied, whether it worked is seen below:', str(e)[:160])
    finally: sub.remove_object_to_edit(c)
    lib.save_directory(f'{INTO}/{to}', False, True); lib.save_directory(f'{INTO}/Common', False, True); ok = bp(to) is not None; finish(to, p); say(to, 'from', str(src.asset_name), 'is there' if ok else 'was built, but there is no BP_' + to); return ok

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

def finish(name, p):
    """What the build leaves as it was: a finished person keeps the hair they were first built with, and the colours of hair and clothes only take on the finished materials."""
    path = bp(name)
    if not path: return
    at = f'{INTO}/{name}/{name}'; L = unreal.MaterialEditingLibrary; n = 0; own = [a.split('.')[0] for a in lib.list_assets(at, True, False)]
    for slot, words in p.get('hair', {}).items():
        want = next((w for w in words if f'{at}/Grooms/{w}' in own), None)
        if not want: continue
        groom, tied = unreal.load_asset(f'{at}/Grooms/{want}'), unreal.load_asset(f'{at}/Grooms/{want}_Binding'); inks = [unreal.load_asset(f"{at}/Grooms/MI_WI_{want}_{str(m.get_editor_property('slot_name'))[3:]}") for m in groom.get_editor_property('hair_groups_materials')]
        for o in (o for k, o in parts(name) if k == slot and isinstance(o, unreal.GroomComponent)): [o.set_editor_property(q, v, unreal.PropertyAccessChangeNotifyMode.NEVER) for q, v in (('binding_asset', None), ('groom_asset', groom), ('override_materials', inks), ('binding_asset', tied))]; n += 1  # without a word to the component in between: a groom with another one's binding brings the editor down
    for a in own:
        k = a.split('/')[-1]; to = dict(p.get('tint', {})) if '/Grooms/MI_WI_' in a and 'Eyelash' not in k else {}
        if 'Eyebrows' in k and 'WhiteAmount' in to: to['WhiteAmount'] *= .4
        cloth = next((v for w, v in p.get('cloth', {}).items() if '/Clothing/MI_' in a and k.endswith(w)), None)
        if not to and not cloth: continue
        m = unreal.load_asset(a); [L.set_material_instance_scalar_parameter_value(m, q, float(v)) for q, v in to.items()]; [L.set_material_instance_vector_parameter_value(m, q, unreal.LinearColor(*cloth, 1)) for q in ('diffuse_color_1', 'diffuse_color_2') if cloth]; L.update_material_instance(m); lib.save_loaded_asset(m); n += 1
    b = unreal.load_asset(path); unreal.BlueprintEditorLibrary.compile_blueprint(b); lib.save_loaded_asset(b, False); say(name, 'finished,', n, 'changes')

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
    jobs = {n: (p, None) for n, p in CFG['people'].items()}; [jobs.__setitem__(f'Wears{s}{i}', (dict(CFG['people'][s + '1']), CFG['wear'][w])) for s in ('Guy', 'Girl') for i, w in enumerate(CFG['clothes']) if find(CFG['wear'][w]['Outfits'][:1] if i else CFG['wear'][w]['Outfits'], items, w)]  # clothes that are not there need nobody to wear them
    for n, (p, worn) in jobs.items():
        if names_ and n not in names_: continue
        if not names_ and bp(n): say(n, 'is there already'); continue
        try: build(n, p, worn)
        except Exception: warn(n, traceback.format_exc())
if what == 'finish': [finish(n, p) for n, p in CFG['people'].items() if not names_ or n in names_]
if what in ('build', 'note'):
    try: note()
    except Exception: warn(traceback.format_exc())
