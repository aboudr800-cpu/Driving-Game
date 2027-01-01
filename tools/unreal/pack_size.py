"""Inside Unreal: what makes the pack for friends big, and what in it the game never uses. In the Output Log (Cmd):
    py "<this repository>/tools/unreal/pack_size.py"            looks only; writes tools/unreal/pack_size.txt
    ... --world     counts forest, canyon, highway and race park, which are all in the big map, as not used
Used is: every map of ours, whatever the C++ code or a file in unreal/Data names (a pattern such as /Game/Cars/%s/%s counts for all it could mean), and everything those need.
Then outside Unreal, with the editor shut:
    python tools/unreal/pack_size.py --move      takes the files of what the last look found unused out of unreal/Content, to unreal/Saved/NotPacked. Nothing is deleted
    python tools/unreal/pack_size.py --back      puts them all back where they were"""
import json, os, re, sys
OLD = ('Forest', 'Canyon', 'Highway', 'Racepark')
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(os.path.dirname(HERE)); AWAY = '/Game/NotPacked'; CONTENT, ASIDE, SPARE = (os.path.join(ROOT, 'unreal', p) for p in ('Content', 'Saved/NotPacked', 'Saved/spare.json'))
def told(data):  # the game reads some names from files: who wears what is in people.txt
    return '\n'.join(open(os.path.join(top, f), encoding='utf-8', errors='replace').read() for top, _, files in os.walk(data) for f in files if f.endswith(('.txt', '.json', '.csv')))
def shift(back=False):  # the files themselves, on the same disk: a moment, and no model is written anew
    a, b = (ASIDE, CONTENT) if back else (CONTENT, ASIDE); ends = ('.uasset', '.umap', '.uexp', '.ubulk', '_BuiltData.uasset'); done = 0
    found = [os.path.relpath(os.path.join(t, f), ASIDE) for t, _, fs in os.walk(ASIDE) for f in fs] if back else [n[6:] + e for n in json.load(open(SPARE, encoding='utf-8')) for e in ends if os.path.exists(os.path.join(CONTENT, n[6:] + e))]
    clash = [f for f in found if os.path.exists(os.path.join(b, f))]
    if clash: sys.exit(f'{len(clash)} are in both places, such as {clash[0]}. Nothing was moved.')
    for f in dict.fromkeys(found): os.makedirs(os.path.dirname(os.path.join(b, f)), exist_ok=True); os.rename(os.path.join(a, f), os.path.join(b, f)); done += 1
    print(f'{done} files {"back in their places" if back else "moved to " + ASIDE}')
def patterns(source, config=''):  # what the code can ask for, as expressions for package names
    out = set()
    for top, _, files in os.walk(source):
        for f in files:
            if f.endswith(('.cpp', '.h')):
                for s in re.findall(r'"(/Game[^"]*)"', open(os.path.join(top, f), encoding='utf-8', errors='replace').read()): out.add(s)
    out |= set(re.findall(r'(/Game/[\w/]+)', config)); made = []
    for s in out:
        if s.startswith('/Game/Maps'): continue  # maps count by themselves
        head, last = s.rsplit('/', 1); s = f"{head}/{last.split('.')[0]}"  # /Game/A/B.B is the package /Game/A/B
        x = ''.join(('.+' if p[-1] == 's' else r'-?\d+') if p.startswith('%') and len(p) > 1 else re.escape(p) for p in re.split(r'(%[-0-9.]*l*[a-z])', s))
        made.append((s, re.compile(x + ('.*' if s not in ('/Game', '/Game/') else '$'))))
    return made
def reach(starts, needs):  # everything that hangs on these
    seen, todo = set(starts), list(starts)
    while todo:
        for n in needs(todo.pop()):
            if n not in seen: seen.add(n); todo.append(n)
    return seen
def sort_out(names, sizes, needs, maps, pats, without=()):
    shut = re.compile(r'(?i)/Game/(Maps/(%s)(_|$)|World/(%s)/Land_)' % (('|'.join(without),) * 2)) if without else None; maps = [m for m in maps if m.rsplit('/', 1)[-1] not in without]; named = {n for n in names if any(x.match(n) for _, x in pats) and not (shut and shut.match(n))} - set(maps); owner = lambda n: re.sub(r'^/Game/__External\w+__', '/Game', n); of_map = {m: {m, *(n for n in names if n.startswith('/Game/__External') and owner(n).startswith(m + '/')), *(n for n in names if n.startswith(m + '_'))} for m in maps}
    have = set(names); near = lambda n: [d for d in needs(n) if d in have]; by_code = reach(named, near); each = {m: reach(of_map[m], near) for m in maps}; used = by_code.union(*each.values()); size = lambda s: sum(sizes[n] for n in s)
    alone = {m: size(each[m] - by_code - set().union(*(each[o] for o in maps if o != m))) for m in maps}
    return used, alone, sorted((n for n in names if n not in used and not n.startswith(('/Game/__External', AWAY + '/')) and '/__' not in n), key=lambda n: -sizes[n])
def main():
    import unreal
    reg = unreal.AssetRegistryHelpers.get_asset_registry(); reg.wait_for_completion(); content = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()); names, sizes, maps = [], {}, []
    for a in reg.get_assets_by_path('/Game', recursive=True, include_only_on_disk_assets=True):
        n = str(a.package_name)
        if n in sizes: continue
        f = os.path.join(content, n[6:]); m = os.path.exists(f + '.umap'); sizes[n] = os.path.getsize(f + ('.umap' if m else '.uasset')) if m or os.path.exists(f + '.uasset') else 0; names.append(n); m and n.startswith('/Game/Maps/') and maps.append(n)  # a bought pack's own demonstration is no map of ours
    options = unreal.AssetRegistryDependencyOptions(include_soft_package_references=True, include_hard_package_references=True, include_searchable_names=False, include_soft_management_references=False, include_hard_management_references=False); needs = lambda n: [str(d) for d in reg.get_dependencies(n, options) or []]
    world = '--world' in sys.argv
    if world and '/Game/Maps/World' not in maps: unreal.log_error('There is no big map yet: build it first (HOME.md)'); return
    used, alone, spare = sort_out(names, sizes, needs, maps, patterns(os.path.join(ROOT, 'unreal/Source'), open(os.path.join(ROOT, 'unreal/Config/DefaultGame.ini'), encoding='utf-8').read().split('[/Script/Engine.AssetManager')[0].replace('Path="/Game"', '').replace('DirectoriesToNeverCook=(Path="/Game', '') + open(os.path.join(ROOT, 'unreal/Config/DefaultEngine.ini'), encoding='utf-8').read() + told(os.path.join(ROOT, 'unreal/Data'))), OLD if world else ())
    MB = lambda b: f'{b / 1e6:9.1f} MB'; folders = {}; waste = {}
    for n in names: k = '/'.join(n.split('/')[:4]) if n.count('/') > 3 else '/'.join(n.split('/')[:3]); folders[k] = folders.get(k, 0) + sizes[n]
    for n in spare: k = n.rsplit('/', 1)[0]; c = waste.setdefault(k, [0, 0]); c[0] += sizes[n]; c[1] += 1
    said = ['Sizes on this PC, as the editor keeps them; packed they are smaller.', f'{MB(sum(sizes.values()))} in {len(names)} files altogether', f'{MB(sum(sizes[n] for n in spare))} in {len(spare)} files are used by no map and named by no code', '', 'Only for one map (gone with it if that map goes):', *(f'{MB(v)}  {k}' for k, v in sorted(alone.items(), key=lambda q: -q[1])), '', 'By folder:', *(f'{MB(v)}  {k}' for k, v in sorted(folders.items(), key=lambda q: -q[1])[:50]), '', 'Not used, by folder:', *(f'{MB(v[0])}  {v[1]:5d} files  {k}' for k, v in sorted(waste.items(), key=lambda q: -q[1][0])), '', 'Not used, the biggest:', *(f'{MB(sizes[n])}  {n}' for n in spare[:200])]
    open(os.path.join(HERE, 'pack_size.txt'), 'w', encoding='utf-8').write('\n'.join(said) + '\n'); [unreal.log(s) for s in said[:12]]
    json.dump(spare, open(SPARE, 'w', encoding='utf-8'), indent=0)
if __name__ == '__main__': shift('--back' in sys.argv) if {'--move', '--back'} & set(sys.argv) else main()
