"""Finds here, without Unreal, what its compiler would refuse: two things of one name in the plain C++ headers, which Unreal puts into one file together, and names that are still used after their header has lost them.
    python tools/unreal/check_names.py [commit that last compiled, else bb1fe0f]          (needs g++ and git)"""
import glob, os, re, subprocess, sys, tempfile
os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..')); SRC = 'unreal/Source/ForARide'; OLD = sys.argv[1] if len(sys.argv) > 1 else 'bb1fe0f'; git = lambda *a: subprocess.run(['git', *a], capture_output=True, encoding='utf-8').stdout; bad = 0
read = lambda f: open(f, encoding='utf-8').read(); plain = lambda t: re.sub(r'//[^\n]*|/\*.*?\*/|"(\\.|[^"\\\n])*"', ' ', t, flags=re.S); words = lambda t: set(re.findall(r'\w+', plain(t))); heads = glob.glob(SRC + '/**/*.h', recursive=True)
free = [h for h in heads if not re.search(r'CoreMinimal|generated\.h|UCLASS|UObject|TArray|FString|FVector|\bF[A-Z][a-z]+ |TEXT\(', read(h))]
with tempfile.TemporaryDirectory() as d:
    open(d + '/all.cpp', 'w').write(''.join(f'#include "{os.path.relpath(h, SRC)}"\n' for h in sorted(free))); r = subprocess.run(['g++', '-std=c++20', '-fsyntax-only', '-Wshadow', '-I' + SRC, d + '/all.cpp'], capture_output=True, encoding='utf-8')
for l in r.stderr.split('\n'):
    if ' error: ' in l or ' warning: ' in l: bad += 1; print(l)
now = set().union(*(words(read(h)) for h in heads)); lost = set().union(*(words(git('show', f'{OLD}:{h}')) for h in git('diff', '--name-only', OLD, '--', SRC).split() if h.endswith('.h'))) - now
for f in glob.glob(SRC + '/**/*.cpp', recursive=True):
    for w in sorted(lost & words(read(f))): bad += 1; print(f'{f}: {w} is no longer in any header')
print(f'{len(free)} headers together, {len(lost)} names gone since {OLD}: {bad} wrong'); sys.exit(1 if bad else 0)
