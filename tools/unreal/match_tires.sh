#!/bin/bash
# Are the tires of tools/unreal/tires.py those of Wheels/WheelShape.cpp? Needs g++ and the rims (prepare.mjs wheels).   bash tools/unreal/match_tires.sh
cd "$(dirname "$0")/../.." && T=$(mktemp -d) && g++ -std=c++20 -O2 -Iunreal/Source/ForARide unreal/Tests/Tires.cpp unreal/Source/ForARide/{Wheels,Driving}/*.cpp -o "$T/x" && "$T/x" unreal/Data/Rims/atlas.rim > "$T/is" && python3 - "$T/is" <<'P'
import sys, numpy as np; sys.path.insert(0, 'tools/unreal'); import tires
K = list(tires.kinds().values()); bad = n = 0; rows = iter(open(sys.argv[1]).read().split('\n'))
for l in rows:
    if not l: continue
    w = l.split(); t = tires.tire(K[int(w[1])], *map(float, w[2:6]))
    for part in ('side', 'tread', 'back'):
        q = next(rows).split(); p, m, u, i = t[part]; i = i.ravel(); sums = (np.c_[p, m, u].astype('f4').astype('f8') ** 2).sum(0); same = int(q[1]) == len(p) and int(q[2]) == len(i) and float(q[3]) == (i * (np.arange(len(i)) % 7)).sum() and np.allclose(sums, np.array(q[4:], 'f8'), rtol=2e-6, atol=1e-6); n += 1; bad += not same
        if not same: print(w[:2], part, q[1:4], len(p), len(i), (i * (np.arange(len(i)) % 7)).sum(), (sums / np.array(q[4:], 'f8')).round(7))
print(n, 'parts,', bad, 'different'); sys.exit(bad > 0)
P
