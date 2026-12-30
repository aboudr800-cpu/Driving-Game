"""Outside Unreal: brings the clothes from the Epic launcher's Fab library into the project, to where they expect to be (/Game/Outfits). Epic's own free pieces; which ones, says "fab" in humans.json. They are added to one's own library in the launcher (Develop, Fab: Add to My Library, Download only); they are not in the repository, their licence does not allow it.
    python tools/unreal/outfits.py          links them (no second copy on the disk) and says what is still missing"""
import json, os, shutil
HERE = os.path.dirname(os.path.abspath(__file__)); CONTENT = os.path.join(HERE, '..', '..', 'unreal', 'Content'); FAB = os.path.join(os.environ.get('LOCALAPPDATA', ''), 'com.epicgames.eglv2', 'FabLibrary')

new, lost, there = 0, [], set()
for at, _, files in os.walk(FAB):
    if 'Manifest.json' not in files or not any(f.startswith('WI_') for f in files): continue  # a pack of several has one in each of its folders
    about = json.load(open(os.path.join(at, 'Manifest.json'), encoding='utf-8')); to = os.path.join(CONTENT, *os.path.dirname(about['assetData']['objectPath']).split('/')[2:]); there.add(os.path.relpath(at, FAB).split(os.sep)[0].rsplit('-', 1)[0])
    for a, _, fs in os.walk(at):
        for f in fs:
            if f.endswith('.json'): continue
            into = os.path.join(to, os.path.relpath(os.path.join(a, f), at)); os.makedirs(os.path.dirname(into), exist_ok=True)
            if os.path.exists(into): continue
            try: os.link(os.path.join(a, f), into)
            except OSError: shutil.copy2(os.path.join(a, f), into)  # the library lies on another disk
            new += 1
    lost += [p for p in about['dependentPackages'] if p.startswith('/Game/') and not os.path.exists(os.path.join(CONTENT, *p.split('/')[2:]) + '.uasset')]
want = json.load(open(os.path.join(HERE, 'humans.json'), encoding='utf-8')).get('fab', []); gone = [w for w in want if w not in there]
print(f'{new} files brought in from {len(there)} things in the library' + (f'; {len(lost)} files they need are not there, such as {lost[0]}' if lost else '')); gone and print('not in the library yet:', ', '.join(gone))
