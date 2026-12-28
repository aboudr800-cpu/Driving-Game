"""Makes the car's own painted panels fair. The game's model has facets of up to nine centimetres on its doors, and reflections run over them in jagged steps, which one sees
at once beside new panels. Here the panels' triangles are split small, their creases and edges are drawn as true curves, and the way each spot faces, which is all a reflection knows about a surface, becomes the
smoothest field that agrees with the model's own directions. Creases stay creases, and nothing moves by more than a millimetre or two, where a facet was."""
import numpy as np
from scipy.sparse import coo_matrix, diags
from scipy.sparse.csgraph import connected_components
unit = lambda v: v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-12)


def weld(P, grain=2.5e-4):
    _, first, w = np.unique(np.round(P / grain).astype(np.int64), axis=0, return_index=True, return_inverse=True); return w.ravel(), first


def smooth_groups(w, N, deg=16):
    """One number for all points that lie on the same spot and face nearly the same way: where they do not, the surface has a crease."""
    o = np.argsort(w, kind='stable'); a, b = [], []; s = np.r_[0, np.flatnonzero(np.diff(w[o])) + 1, len(o)]; lim = np.cos(np.radians(deg))
    for i, j in zip(s[:-1], s[1:]):
        k = o[i:j]
        if len(k) > 1:
            c = N[k] @ N[k].T; u, v = np.nonzero(np.triu(c > lim, 1)); a += list(k[u]); b += list(k[v])
    n = len(w); return connected_components(coo_matrix((np.ones(len(a)), (a, b)), (n, n)), False)[1]


def edges(T):
    e = np.concatenate([T[:, [0, 1]], T[:, [1, 2]], T[:, [2, 0]]]); s = np.sort(e, 1); u, inv = np.unique(s, axis=0, return_inverse=True); return u, inv.reshape(3, -1).T # the edge opposite corner 2, 0, 1


class Net:
    """Points X; triangles as corners T into X and S into the smooth points, so that a crease is an edge whose two sides use different smooth points."""
    fold = np.cos(np.radians(9)) # how much two triangles have to turn against each other for the edge between them to be part of a rounded edge
    def __init__(self, X, T, S, NS): self.X, self.T, self.S, self.NS, self.eid = X, T, S, NS, None
    def rows(self, sure=5.):
        """The model's own edges, as the curves they were drawn as. Its long rows of points follow the body's lines with up to nine centimetres from one to the next, while across them the surface may bend within one or two:
        the way the car faces along such a row is therefore a cubic through four of its points, and what lies between two rows is filled in from those. sure: an edge along which the surface turns by more degrees than this says less."""
        a, b = self.S.ravel(), np.roll(self.S, -1, 1).ravel(); at = np.zeros((len(self.NS), 3)); at[self.S.ravel()] = self.X[self.T.ravel()]; E = np.unique(np.sort(np.stack([a, b], 1), 1), axis=0); D = at[E[:, 1]] - at[E[:, 0]]; L = np.maximum(np.linalg.norm(D, axis=1), 1e-9); D /= L[:, None]; N = self.NS
        out, first = np.argsort(np.r_[E[:, 0], E[:, 1]], kind='stable'), None; ends = np.r_[E[:, 0], E[:, 1]][out]; first = np.searchsorted(ends, np.arange(len(N) + 1)); m = len(E); slope = np.zeros((m, 2, 3)); good = np.zeros((m, 2)); chord = (N[E[:, 1]] - N[E[:, 0]]) / L[:, None]
        for e in range(m):
            for q in (0, 1): # at each end: the edge that carries this one on most nearly straight
                k = out[first[E[e, q]]:first[E[e, q] + 1]]; i, far = k % m, k >= m; ok = i != e; i, far = i[ok], far[ok]
                if len(i) == 0: continue
                way = np.where(far[:, None], D[i], -D[i]) if q == 0 else np.where(far[:, None], -D[i], D[i]); c = way @ D[e]; j = int(np.argmax(c)) # (both seen along this edge)
                if c[j] > .90: l = L[i[j]]; g = chord[i[j]] * (1 if (far[j] if q == 0 else not far[j]) else -1); slope[e, q] = (chord[e] * l + g * L[e]) / (l + L[e]); good[e, q] = np.clip((c[j] - .90) / .08, 0, 1) * min(1, 4 * min(l, L[e]) / max(l, L[e]))
        for q in (0, 1): s = good[:, q, None]; slope[:, q] = slope[:, q] * s + (1.5 * chord - .5 * np.where(good[:, 1 - q, None] > 0, slope[:, 1 - q], chord)) * (1 - s)
        turn = np.degrees(np.arccos(np.clip((N[E[:, 0]] * N[E[:, 1]]).sum(1), -1, 1))); big = 2.5 * np.linalg.norm(chord, axis=1) + .009 / L; slope *= np.minimum(1, big[:, None] / np.maximum(np.linalg.norm(slope, axis=2), 1e-9))[..., None]; slope = chord[:, None] + (slope - chord[:, None]) / (1 + (turn / 9) ** 4)[:, None, None]; self.E, self.slope, self.len = E, slope, L; self.sure = good.max(1) * (.3 + .7 * good.min(1)) / (1 + (turn / sure) ** 2); self.n0 = len(N); self.eid, self.t = np.full(len(N), -1), np.zeros(len(N)); self.pair = {(int(x), int(y)): i for i, (x, y) in enumerate(E)}
    def curve(self, a, b, mean):
        """New smooth points half way between smooth points a and b: on one of the model's own edges they face the way its curve says."""
        ea, eb = self.eid[a], self.eid[b]; k = np.where((ea >= 0) & (ea == eb), ea, -1); va, vb = ea < 0, eb < 0; both = np.flatnonzero(va & vb & (a < self.n0) & (b < self.n0)); k[both] = [self.pair.get((min(x, y), max(x, y)), -1) for x, y in zip(a[both].tolist(), b[both].tolist())]
        for v, w, ew, e_ in ((a, b, eb, va), (b, a, ea, vb)): i = np.flatnonzero(e_ & (ew >= 0) & (v < self.n0)); on = (self.E[ew[i]] == v[i][:, None]).any(1); k[i[on]] = ew[i[on]]
        t = np.zeros(len(a)); i = np.flatnonzero(k >= 0); e = k[i]; T = [np.where(self.eid[v[i]] >= 0, self.t[v[i]], (self.E[e, 1] == v[i]) * 1.) for v in (a, b)]; t[i] = u = (T[0] + T[1]) / 2; u = u[:, None]; N, E, L = self.NS, self.E[e], self.len[e][:, None]
        mean = mean.copy(); mean[i] = (1 + 2 * u) * (1 - u) ** 2 * N[E[:, 0]] + u * (1 - u) ** 2 * L * self.slope[e, 0] + u * u * (3 - 2 * u) * N[E[:, 1]] + u * u * (u - 1) * L * self.slope[e, 1]; self.eid, self.t = np.r_[self.eid, k], np.r_[self.t, t]; return unit(mean)
    def hard(self):
        """Edges that are creases or borders: for every edge its points, whether it is hard, the two triangles beside it (or -1)."""
        u, inv = edges(self.T); m = len(u); cnt = np.bincount(inv.ravel(), minlength=m); order = np.argsort(inv.ravel(), kind='stable'); tri, side = np.divmod(order, 3); start = np.r_[0, np.cumsum(cnt)[:-1]]; t0, s0 = tri[start], side[start]; two = cnt == 2; k = np.where(two, start + 1, start); t1, s1 = tri[k], side[k]
        a = self.S[t0, s0], self.S[t0, (s0 + 1) % 3]; b = self.S[t1, s1], self.S[t1, (s1 + 1) % 3]; same = (np.minimum(*a) == np.minimum(*b)) & (np.maximum(*a) == np.maximum(*b)); return u, inv, ~(two & same), t0, s0, np.where(two, t1, -1), s1
    def split(self, size):
        """Halves every edge longer than `size`. New points on hard edges follow a curve through their neighbours, new points inside follow the normals."""
        X, T, S = self.X, self.T, self.S; u, inv, hard, *_ = self.hard(); L = np.linalg.norm(X[u[:, 0]] - X[u[:, 1]], axis=1); long = L > (size(X[u].mean(1)) if callable(size) else size)
        if not long.any(): return False
        mid = X[u].mean(1); nxt = {}
        for a, b in u[hard]: nxt.setdefault(int(a), []).append(int(b)); nxt.setdefault(int(b), []).append(int(a))
        def tang(a, b): # the direction in which a curve leaves a towards b
            d = unit(X[b] - X[a]); o = [c for c in nxt[a] if c != b]
            if len(o) != 1: return d
            e = unit(X[a] - X[o[0]])
            if d @ e < .82: return d
            la, lb = np.linalg.norm(X[a] - X[o[0]]), np.linalg.norm(X[b] - X[a]); return unit(e * lb + d * la)
        for i in np.flatnonzero(hard & long): a, b = map(int, u[i]); mid[i] = (X[a] + X[b]) / 2 + L[i] / 8 * (tang(a, b) + tang(b, a)) # the middle of a cubic with those ends (the second leaves b towards a)
        soft = long & ~hard; tri, side = np.divmod(np.arange(inv.size), 3); f = inv.ravel(); first = np.full(len(u), -1); first[f[::-1]] = np.arange(inv.size)[::-1]; tt, ss = tri[first], side[first]; na, nb = self.NS[S[tt, ss]], self.NS[S[tt, (ss + 1) % 3]]; pa, pb = X[T[tt, ss]], X[T[tt, (ss + 1) % 3]]; m = (pa + pb) / 2; q = m - (((m - pa) * na).sum(1, keepdims=True) * na + ((m - pb) * nb).sum(1, keepdims=True) * nb) / 2; mid[soft] = q[soft]
        # The rows of points along a rounded edge draw its line: where such a row bends, as around the corners of the intakes, it bends in a curve too, and not in straight pieces.
        fn = unit(np.cross(X[T[:, 1]] - X[T[:, 0]], X[T[:, 2]] - X[T[:, 0]])); t1 = np.full(len(u), -1); o = np.argsort(f, kind='stable'); last = np.r_[f[o][1:] != f[o][:-1], True]; t1[f[o][last]] = tri[o[last]]; row = ~hard & (t1 != tri[first]) & ((fn[tri[first]] * fn[t1]).sum(1) < self.fold); near = {}
        for i in np.flatnonzero(row): a, b = map(int, u[i]); near.setdefault(a, []).append(b); near.setdefault(b, []).append(a)
        def on(a, b): # the way the row through b and a goes on, at a, seen towards b
            d = unit(X[b] - X[a]); c = [c for c in near.get(a, ()) if c != b]
            if not c: return d
            e = unit(X[a] - X[c]); k = int(np.argmax(e @ d)); e = e[k]
            if d @ e < .80 or d @ e > .9994: return d
            la, lb = np.linalg.norm(X[a] - X[c[k]]), np.linalg.norm(X[b] - X[a]); return d if max(la, lb) > 4 * min(la, lb) else unit(e * lb + d * la)
        for i in np.flatnonzero(row & long): a, b = map(int, u[i]); mid[i] = (X[a] + X[b]) / 2 + L[i] / 8 * (on(a, b) + on(b, a))
        new = np.full(len(u), -1); new[long] = len(X) + np.arange(long.sum()); self.X = np.concatenate([X, mid[long]])
        a, b = S[tri, side], S[tri, (side + 1) % 3]; key = np.stack([f, np.minimum(a, b), np.maximum(a, b)], 1)[long[f]]; ku, ki = np.unique(key, axis=0, return_inverse=True); snew = np.full(inv.size, -1); snew[long[f]] = len(self.NS) + ki.ravel(); m = unit(self.NS[ku[:, 1]] + self.NS[ku[:, 2]]); self.NS = np.concatenate([self.NS, m if self.eid is None else self.curve(ku[:, 1], ku[:, 2], m)]); snew = snew.reshape(-1, 3); k = new[inv]; c = (k >= 0).sum(1); outT, outS = [T[c == 0]], [S[c == 0]]
        for Q, R, out in ((T, k, outT), (S, snew, outS)):
            q, r = Q[c == 3], R[c == 3]; out += [np.stack([q[:, 0], r[:, 0], r[:, 2]], 1), np.stack([r[:, 0], q[:, 1], r[:, 1]], 1), np.stack([r[:, 2], r[:, 1], q[:, 2]], 1), r]
            for j in range(3):
                s = (c == 1) & (k[:, j] >= 0); x, y, z, m_ = Q[s, j], Q[s, (j + 1) % 3], Q[s, (j + 2) % 3], R[s, j]; out += [np.stack([x, m_, z], 1), np.stack([m_, y, z], 1)]
                s = (c == 2) & (k[:, j] < 0); x, y, z, r1, r2 = Q[s, j], Q[s, (j + 1) % 3], Q[s, (j + 2) % 3], R[s, (j + 1) % 3], R[s, (j + 2) % 3]; out += [np.stack([z, r2, r1], 1), np.stack([x, y, r1], 1), np.stack([x, r1, r2], 1)]
        self.T, self.S = np.concatenate(outT), np.concatenate(outS); return True
    def flip(self, rounds=12, flat=.985, level=.992, tight=30.):
        """Turns the edge between two triangles wherever that makes them rounder, on smooth ground only."""
        for _ in range(rounds):
            X, T, S = self.X, self.T, self.S; u, inv, hard, t0, s0, t1, s1 = self.hard(); e = np.flatnonzero(~hard); a, b = T[t0[e], s0[e]], T[t0[e], (s0[e] + 1) % 3]; c, d = T[t0[e], (s0[e] + 2) % 3], T[t1[e], (s1[e] + 2) % 3]
            ang = lambda p, q, r: np.arccos(np.clip((unit(X[p] - X[q]) * unit(X[r] - X[q])).sum(1), -1, 1)); bad = ang(a, c, b) + ang(a, d, b) > np.pi + .02; n0 = unit(np.cross(X[b] - X[a], X[c] - X[a])); n1 = unit(np.cross(X[a] - X[b], X[d] - X[b])); m0 = unit(np.cross(X[d] - X[a], X[c] - X[a])); m1 = unit(np.cross(X[c] - X[b], X[d] - X[b])); ok = bad & ((n0 * n1).sum(1) > flat) & ((m0 * m1).sum(1) > flat) & ((m0 * n0).sum(1) > flat)
            h = [self.NS[q] for q in (S[t0[e], s0[e]], S[t0[e], (s0[e] + 1) % 3], S[t0[e], (s0[e] + 2) % 3], S[t1[e], (s1[e] + 2) % 3])]; ok &= np.min([(h[a_] * h[b_]).sum(1) for a_, b_ in ((0, 1), (0, 2), (0, 3), (1, 2), (1, 3), (2, 3))], 0) > level # never across a fillet: its rows of points draw its lines
            for a_, b_, p, q in ((0, 1, a, b), (0, 2, a, c), (0, 3, a, d), (1, 2, b, c), (1, 3, b, d), (2, 3, c, d)): g = np.arccos(np.clip((h[a_] * h[b_]).sum(1), -1, 1)); ok &= (g < .008) | (g / np.maximum(np.linalg.norm(X[p] - X[q], axis=1), 1e-6) < tight) # nor where splitting has made its steps small
            ok &= (T[t0[e], s0[e]] == T[t1[e], (s1[e] + 1) % 3]) # both wound the same way
            i = np.flatnonzero(ok)
            if len(i) == 0: break
            lead = np.full(len(T), len(e)); np.minimum.at(lead, t0[e[i]], i); np.minimum.at(lead, t1[e[i]], i); i = i[(lead[t0[e[i]]] == i) & (lead[t1[e[i]]] == i)]; k = e[i]; ha, hb, hc = S[t0[k], s0[k]], S[t0[k], (s0[k] + 1) % 3], S[t0[k], (s0[k] + 2) % 3]; hd = S[t1[k], (s1[k] + 2) % 3]
            T, S = T.copy(), S.copy(); A, B, C, D = a[i], b[i], c[i], d[i]; T[t0[k]] = np.stack([A, D, C], 1); T[t1[k]] = np.stack([D, B, C], 1); S[t0[k]] = np.stack([ha, hd, hc], 1); S[t1[k]] = np.stack([hd, hb, hc], 1); self.T, self.S = T, S
    def normals(self):
        X, T, S = self.X, self.T, self.S; N = np.zeros((len(self.NS), 3)); f = unit(np.cross(X[T[:, 1]] - X[T[:, 0]], X[T[:, 2]] - X[T[:, 0]]))
        for j in range(3): p, q, r = X[T[:, j]], X[T[:, (j + 1) % 3]], X[T[:, (j + 2) % 3]]; w = np.arccos(np.clip((unit(q - p) * unit(r - p)).sum(1), -1, 1)); np.add.at(N, S[:, j], f * w[:, None])
        return unit(N)


def along(net, N, hard, t0, s0, t1, s1, reach=.035, corner=.80, rounds=4):
    """Evens the directions along every crease and border, each side by itself: the model's own are stored coarsely and lean into the gaps by turns, which showed as a row of nicks beside each shut line.
    reach: how long a wave has to be, about, to be taken for meant. Lines end where they turn a corner."""
    from pypardiso import spsolve
    X, T, S = net.X, net.T, net.S; h = np.flatnonzero(hard); a, b, pa, pb = [], [], [], []
    for t, s in ((t0[h], s0[h]), (t1[h], s1[h])): ok = t >= 0; t, s = t[ok], s[ok]; e = (s + 1) % 3; a.append(S[t, s]); b.append(S[t, e]); pa.append(T[t, s]); pb.append(T[t, e])
    a, b, pa, pb = (np.concatenate(v) for v in (a, b, pa, pb)); k = a != b; a, b, pa, pb = a[k], b[k], pa[k], pb[k]; key = np.unique(np.stack([np.minimum(a, b), np.maximum(a, b)], 1), axis=0, return_index=True)[1]; a, b, pa, pb = a[key], b[key], pa[key], pb[key]
    n = len(N); deg = np.bincount(a, minlength=n) + np.bincount(b, minlength=n); src, dst = np.r_[a, b], np.r_[b, a]; ps, pd = np.r_[pa, pb], np.r_[pb, pa]; o = np.argsort(src, kind='stable'); src, dst, ps, pd = src[o], dst[o], ps[o], pd[o]; first = np.searchsorted(src, np.arange(n)); m = np.flatnonzero(deg == 2); i, j = first[m], first[m] + 1
    u, v = X[pd[i]] - X[ps[i]], X[pd[j]] - X[ps[j]]; lu, lv = np.linalg.norm(u, axis=1), np.linalg.norm(v, axis=1); ok = ((unit(u) * unit(v)).sum(1) < -corner) & ((N[dst[i]] * N[m]).sum(1) > .9) & ((N[dst[j]] * N[m]).sum(1) > .9) & (np.minimum(lu, lv) > 1e-6); m, i, j, lu, lv = m[ok], i[ok], j[ok], lu[ok], lv[ok]
    r = np.arange(len(m)); len_ = (lu + lv) / 2; D = coo_matrix((np.r_[1 / lu, 1 / lv, -1 / lu - 1 / lv], (np.r_[r, r, r], np.r_[dst[i], dst[j], m])), (len(m), n)).tocsr(); K = D.T @ diags(1 / len_) @ D * reach ** 4; w = np.full(n, 1e-3); w[m] = len_; out = N.copy(); near = np.unique(np.r_[m, dst[i], dst[j]]); trust = np.ones(n)
    for _ in range(rounds): # what stands far off its neighbours counts for less each time
        W = np.where(np.isin(np.arange(n), near), np.maximum(w, .002) * trust, 1.); x = spsolve((K + diags(W)).tocsr(), W[:, None] * N); out = unit(x); e = np.degrees(np.arccos(np.clip((out * N).sum(1), -1, 1))); trust = 1 / (1 + (e / 2.) ** 2)
    keep = np.clip((8 - e) / 4, 0, 1)[:, None]; out = unit(out * keep + N * (1 - keep)); print('    along the edges: %d points, moved %.1f degrees at the most, half of them less than %.2f' % (len(m), (e * (keep[:, 0] > 0)).max(), np.median(e[m]) if len(m) else 0)); return out


def even(net, n0, N0, own, pull=3., taut=1., bend=22., loose=(), rows=.1):
    """The way every point faces: as smooth over each panel as it can be and still agree with the model's own directions, which are good but far apart and stored coarsely.
    n0: how many smooth points the model itself had, N0 their directions, own: the length of the model's edges there, which says how much of what is there is meant. loose: places on the car's sides (along, up, half their size both ways) where the model's own directions are not to be trusted."""
    from pypardiso import spsolve # (pip install pypardiso; scipy's own solver takes minutes where this takes seconds)
    X, T, S = net.X, net.T, net.S; ns = len(net.NS); cot = []
    for j in range(3): p, q, r = X[T[:, j]], X[T[:, (j + 1) % 3]], X[T[:, (j + 2) % 3]]; a, b = q - p, r - p; cot.append(np.clip((a * b).sum(1) / np.maximum(np.linalg.norm(np.cross(a, b), axis=1), 1e-10), 0., 6) / 2)
    i, j, v = [], [], []
    for k in range(3): a, b = S[:, (k + 1) % 3], S[:, (k + 2) % 3]; i += [a, b, a, b]; j += [b, a, a, b]; v += [-cot[k], -cot[k], cot[k], cot[k]]
    L = coo_matrix((np.concatenate(v), (np.concatenate(i), np.concatenate(j))), (ns, ns)).tocsr(); ar = np.linalg.norm(np.cross(X[T[:, 1]] - X[T[:, 0]], X[T[:, 2]] - X[T[:, 0]]), axis=1) / 6; M = np.zeros(ns); [np.add.at(M, S[:, k], ar) for k in range(3)]; M = np.maximum(M, 1e-9)
    u, _, hard, t0, s0, t1, s1 = net.hard(); rim = np.zeros(ns, bool); h = np.flatnonzero(hard)
    for t, s in ((t0[h], s0[h]), (t1[h], s1[h])): ok = t >= 0; rim[S[t[ok], s[ok]]] = True; rim[S[t[ok], (s[ok] + 1) % 3]] = True
    turn = np.zeros(ns) # how fast the surface turns at each point, in radians a metre: folds and fillets are left as they are, so that they send no waves into the panels beside them
    for k in range(3): a, b = S[:, k], S[:, (k + 1) % 3]; g = np.arccos(np.clip((net.NS[a] * net.NS[b]).sum(1), -1, 1)) / np.maximum(np.linalg.norm(X[T[:, k]] - X[T[:, (k + 1) % 3]], axis=1), 1e-5); [np.maximum.at(turn, q, g) for q in (*S.T,)]
    calm = 1 / (1 + (turn / bend) ** 6); lead = along(net, along(net, net.NS, hard, t0, s0, t1, s1), hard, t0, s0, t1, s1); lead0 = np.where(rim[:n0, None], lead[:n0], N0); o = np.maximum(own, .004); w = np.zeros(ns); by_rows = net.eid is not None; live = np.clip((turn / 2.2) ** 2, .06, 1) if by_rows else np.ones(ns); w[:n0] = pull ** 4 / o ** 2 * np.maximum(live[:n0], .15); w[n0:] = np.maximum(rim, 1 - calm)[n0:] ** 2 * pull ** 4 / .02 ** 2
    if by_rows: k = np.flatnonzero(net.eid >= 0); w[k] = np.maximum(w[k], rows * live[k] * net.sure[net.eid[k]] * pull ** 4 / .016 ** 2)
    w *= 1 + 60 * (1 - calm) ** 2; at = np.zeros((ns, 3)); at[S.ravel()] = X[T.ravel()]; w = w * np.prod([np.ones(ns)] + [1 - .985 * np.exp(-(((at[:, 2] - z) / dz) ** 4 + ((at[:, 1] - y) / dy) ** 4)) * (abs(at[:, 0]) > .8) for z, y, dz, dy in loose], 0); K = (L.T @ diags(np.where(rim, 0, calm / M)) @ L + taut * 30. * L + diags(w + 1e-6 * M)).tocsr(); b = w[:, None] * lead; b[:n0] = w[:n0, None] * lead0; return unit(spsolve(K, b))


def refined(P, N, I, size=.016, pull=1.1, deg=4, loose=(), rows=False):
    """P, N, I: a piece of the model. Returns a fine net of it, the directions its points face, and which of the points of the net each smooth point is."""
    used, I = np.unique(I, return_inverse=True); I = I.reshape(-1, 3); P, N = P[used], N[used]; w, first = weld(P); g = smooth_groups(w, N, deg); T, S = w[I], g[I]; ok = (T[:, 0] != T[:, 1]) & (T[:, 1] != T[:, 2]) & (T[:, 2] != T[:, 0]); T, S = T[ok], S[ok]
    _, uq = np.unique(np.sort(T, 1), axis=0, return_index=True); T, S = T[uq], S[uq]; NS = np.zeros((g.max() + 1, 3)); np.add.at(NS, g, N); X = P[first]; X = np.zeros_like(X); np.add.at(X, w, P); X /= np.bincount(w)[:, None]
    f = np.cross(X[T[:, 1]] - X[T[:, 0]], X[T[:, 2]] - X[T[:, 0]]); bad = (f * NS[S].sum(1)).sum(1) < 0; T[bad], S[bad] = T[bad][:, ::-1], S[bad][:, ::-1]
    net = Net(X, T, S, unit(NS)); n0, N0 = len(NS), unit(NS); own = np.zeros(n0); c = np.zeros(n0)
    for k in range(3): a, b = S[:, k], S[:, (k + 1) % 3]; l = np.linalg.norm(X[T[:, k]] - X[T[:, (k + 1) % 3]], axis=1); [(np.add.at(own, q, l), np.add.at(c, q, 1)) for q in (a, b)]
    own /= np.maximum(c, 1); net.rows() if rows else net.flip()
    for _ in range(5):
        if not net.split(size): break
        rows or net.flip()
    net.NS = even(net, n0, N0, own, pull, loose=loose); return net


def panels(P, N, I, L, big=9, cell=.02, fine=(), loose=(), rows=False, pull=1.1, calm=.024):
    """All painted panels of the car: the big ones made fair, the small pieces as they were. L: which piece each triangle belongs to. cell: how small the triangles get; fine: boxes (low corner, high corner, cell) where they get
    smaller, as around intakes and where something is cut out later; |x| counts. rows: the model was drawn in long rows of points along the body's lines (Net.rows): their curves are followed; wants a pull of about 2.2. calm: how far eased() reaches, 0 for not at all. Returns points, directions, triangles, piece."""
    def size(m):
        q, c = m * [1, 1, 1], np.full(len(m), cell); q[:, 0] = abs(q[:, 0])
        for lo, hi, h in fine: c = np.where(((q > lo) & (q < hi)).all(1), np.minimum(c, h), c)
        return c
    a = np.bincount(L, np.linalg.norm(np.cross(P[I[:, 1]] - P[I[:, 0]], P[I[:, 2]] - P[I[:, 0]]), axis=1)); order = np.argsort(-a, kind='stable'); out, n = [], 0
    for r, k in enumerate(order):
        t = I[L == k]
        if r < big: net = refined(P, N, t, size, pull, loose=loose, rows=rows); u, i = np.unique(np.stack([net.S.ravel(), net.T.ravel()], 1), axis=0, return_inverse=True); p, m, t = net.X[u[:, 1]], net.NS[u[:, 0]], i.reshape(-1, 3); m = eased(p, m, t, calm) if calm else m
        else: u, i = np.unique(t, return_inverse=True); p, m, t = P[u], N[u], i.reshape(-1, 3)
        out.append((p, m, t + n, np.full(len(t), r))); n += len(p)
    return tuple(np.concatenate([o[j] for o in out]) for j in range(4))


def eased(P, N, I, reach=.020, hold=(3., 7.)):
    """The last ripples taken out of a panel's directions, those a hand's breadth long that come from the model's own long facets: every direction moves to a low pass of its neighbourhood (waves shorter than about 4 x reach go, those of a panel's own shape stay). Where the panel really bends,
    tighter than hold (radians a metre: from, to), and at creases and borders it is left as it is. Only directions change, not places."""
    from pypardiso import spsolve; u, j = np.unique(I, return_inverse=True); T = j.reshape(-1, 3); X, n0, n = P[u], N[u], len(u); i_, j_, v_ = [], [], []; ar = np.linalg.norm(np.cross(X[T[:, 1]] - X[T[:, 0]], X[T[:, 2]] - X[T[:, 0]]), axis=1) / 6; M = np.bincount(T.ravel(), np.repeat(ar, 3), n) + 1e-12
    for k in range(3): o, a, b = T[:, k], T[:, (k + 1) % 3], T[:, (k + 2) % 3]; p, q = X[a] - X[o], X[b] - X[o]; c = np.clip((p * q).sum(1) / np.maximum(np.linalg.norm(np.cross(p, q), axis=1), 1e-10), -.5, 5) / 2; i_ += [a, b, a, b]; j_ += [b, a, a, b]; v_ += [-c, -c, c, c]
    K = coo_matrix((np.concatenate(v_), (np.concatenate(i_), np.concatenate(j_))), (n, n)).tocsr(); e = np.concatenate([T[:, [0, 1]], T[:, [1, 2]], T[:, [2, 0]]]); s = np.sort(e, 1); s, c = np.unique(s, axis=0, return_counts=True); L = np.linalg.norm(X[s[:, 0]] - X[s[:, 1]], axis=1); turn = np.linalg.norm(n0[s[:, 0]] - n0[s[:, 1]], axis=1) / np.maximum(L, .004); bend_ = np.zeros(n); [np.maximum.at(bend_, s[:, k], turn) for k in (0, 1)]
    bent = np.clip((bend_ - hold[0]) / (hold[1] - hold[0]), 0, 1); w = 1 + 60 * bent ** 2; rim = np.zeros(n, bool); rim[s[c == 1]] = True; free = (1 - bent) ** 2 * ~rim; A = diags(M * w) + reach ** 4 * (K.T @ diags(free / M) @ K); r = unit(spsolve(A.tocsr(), (M * w)[:, None] * n0)); d = np.degrees(np.arccos(np.clip((r * n0).sum(1), -1, 1))); far = np.clip(4. / np.maximum(d, 1e-6), 0, 1)[:, None]; r = unit(n0 + (r - n0) * far)
    out = N.copy(); out[u] = r; print('    ripples: directions eased by %.2f degrees (half of them), %.1f (one in a hundred)' % (np.median(d), np.percentile(d, 99))); return out


def settle(P, N, I, loose, held=None, apart=None):
    """Lets the directions of part of a surface settle as a soap film does: between what holds them at its borders they change as evenly as they can, so a highlight runs through without a ring or a cloud (a film has no highest or lowest spot of its own inside).
    loose: for every point from 0, which keeps its direction, to 1, which is free. held: points that keep theirs whatever lies around them. apart: points of rolled edges and the like, which are
    no part of the surface and must not pull at it. Creases stay creases."""
    from pypardiso import spsolve; free = np.clip(np.asarray(loose, float), 0, 1); t = I[(free[I] > 0).any(1) & (True if apart is None else ~apart[I].any(1))]; u, j = np.unique(t, return_inverse=True); T = j.reshape(-1, 3); X, f, n = P[u], free[u], len(u); i_, j_, v_ = [], [], []; ar = np.linalg.norm(np.cross(X[T[:, 1]] - X[T[:, 0]], X[T[:, 2]] - X[T[:, 0]]), axis=1) / 6; M = np.zeros(n); [np.add.at(M, T[:, k], ar) for k in range(3)]
    for k in range(3): o, a, b = T[:, k], T[:, (k + 1) % 3], T[:, (k + 2) % 3]; p, q = X[a] - X[o], X[b] - X[o]; c = np.clip((p * q).sum(1) / np.maximum(np.linalg.norm(np.cross(p, q), axis=1), 1e-10), 0, 6) / 2 + 1e-4; i_ += [a, b, a, b]; j_ += [b, a, a, b]; v_ += [-c, -c, c, c]
    w = M * (1e3 * (1 - f) ** 3) ** 2 + 1e-9; w[f <= 0] = 1e6
    if held is not None: w[held[u]] = 1e6
    K = coo_matrix((np.concatenate(v_), (np.concatenate(i_), np.concatenate(j_))), (n, n)).tocsr() + diags(w); out = N.copy(); r = unit(spsolve(K.tocsr(), w[:, None] * N[u])); print('    settled %d points, turned %.1f degrees at the most' % ((f > 0).sum(), np.degrees(np.arccos(np.clip((r * N[u]).sum(1), -1, 1))).max())); out[u] = r
    if apart is not None: # the points between the surface and a rolled edge had a little of both: they go with the surface
        from scipy.spatial import cKDTree; k = np.flatnonzero(apart & (free > 0)); s = u[f > .02]
        if len(k): d, o = cKDTree(P[s]).query(P[k]); ok = (d < .009) & ((N[k] * out[s[o]]).sum(1) > .93); out[k[ok]] = out[s[o[ok]]]
    return out


def lighter(P, A, I, share, bend=1., U=None):
    """The same surface with fewer triangles: points are taken out where that bends the reflections least. A: direction (x, y, z) and shade of every point; both are kept as they were at the points that
    stay, and creases stay creases. Points that lie on one spot are given exactly the same place first, or hairline cracks open along every rolled edge. bend: how much a change of direction weighs against a change of place. U: cloth coordinates, if any."""
    import ctypes as c; from meshoptimizer._loader import lib; V, Z = c.c_void_p, c.c_size_t; f = lib.meshopt_simplifyWithAttributes; f.restype = Z; f.argtypes = [V, V, Z, V, Z, Z, V, Z, V, Z, V, Z, c.c_float, c.c_uint, V] # (the package forgets to say what these are)
    P = joined(P); P32 = np.ascontiguousarray(P, np.float32); att = np.ascontiguousarray(A if U is None else np.concatenate([A, U], 1), np.float32); w = np.array([bend] * 3 + [bend * .2] + ([] if U is None else [4., 4.]), np.float32); idx = np.ascontiguousarray(I, np.uint32).ravel(); out = np.zeros(len(idx), np.uint32); n = f(out.ctypes.data, idx.ctypes.data, len(idx), P32.ctypes.data, len(P32), 12, att.ctypes.data, att.shape[1] * 4, w.ctypes.data, len(w), None, int(len(idx) * share) // 3 * 3, 1., 0, None); return out[:n].reshape(-1, 3).astype(int)


def joined(P, near=4e-5):
    """The same points, with all that lie closer together than `near` put on exactly one spot. (Rounding to a grid is not enough: two points a hair apart can fall into different cells, and the light comes through the crack as a row of dashes.)"""
    from scipy.spatial import cKDTree; P = np.array(P, float); q = cKDTree(P).query_pairs(near, output_type='ndarray'); n = len(P); lab = connected_components(coo_matrix((np.ones(len(q)), (q[:, 0], q[:, 1])), (n, n)), False)[1]; _, first = np.unique(lab, return_index=True); return P[first[lab]]


def calm(P, I, v, rounds=20, skip=None):
    """Evens out a value over a surface. skip: points whose own value is not to be trusted, as something lies on them; they take their neighbours'."""
    w, _ = weld(P, 1e-5); n = w.max() + 1; T = w[I]; e = np.concatenate([T[:, [0, 1]], T[:, [1, 2]], T[:, [2, 0]]]); e = np.concatenate([e, e[:, ::-1]]); G = coo_matrix((np.ones(len(e)), (e[:, 0], e[:, 1])), (n, n)).tocsr(); c = np.bincount(w, minlength=n); x = np.bincount(w, v, n) / c
    good = np.ones(n) if skip is None else (np.bincount(w, skip * 1., n) == 0) * 1.; m = good.copy(); x = x * good
    for _ in range(60 if skip is not None else 0): # first the untrusted ones are filled in from their edges
        s, k = G @ (x * (m > 0)), G @ ((m > 0) * 1.); new = (m == 0) & (k > 0)
        if not new.any(): break
        x[new] = s[new] / k[new]; m[new] = 1
    x[m == 0] = .5; d = np.maximum(G @ np.ones(n), 1)
    for _ in range(rounds): x = .4 * x + .6 * (G @ x) / d
    return x[w]


def clip(m, g, snap=.03):
    """Cuts a surface (points, directions, triangles) along the line where g, a value for every point, is nought, and keeps the part where it is above."""
    P, N, I = m; g = np.where(abs(g) < 1e-9, 1e-9, g); keep = g[I] > 0; n = keep.sum(1); full, one, two = I[n == 3], I[n == 1], I[n == 2]; k1, k2 = keep[n == 1].argmax(1), (~keep[n == 2]).argmax(1); r1, r2 = np.arange(len(one)), np.arange(len(two)); a, b, c = one[r1, k1], one[r1, (k1 + 1) % 3], one[r1, (k1 + 2) % 3]; d, e, f = two[r2, k2], two[r2, (k2 + 1) % 3], two[r2, (k2 + 2) % 3]
    pair = np.concatenate([np.stack([a, b], 1), np.stack([a, c], 1), np.stack([d, e], 1), np.stack([d, f], 1)]); u, inv = np.unique(np.sort(pair, 1), axis=0, return_inverse=True); inv = inv.ravel() + len(P); t = np.clip(g[u[:, 0]] / (g[u[:, 0]] - g[u[:, 1]]), snap, 1 - snap)[:, None]; q = len(one); w = len(two); ab, ac, de, df = inv[:q], inv[q:2 * q], inv[2 * q:2 * q + w], inv[2 * q + w:]
    return np.concatenate([P, P[u[:, 0]] * (1 - t) + P[u[:, 1]] * t]), np.concatenate([N, unit(N[u[:, 0]] * (1 - t) + N[u[:, 1]] * t)]), np.concatenate([full, np.stack([a, ab, ac], 1), np.stack([de, e, f], 1), np.stack([de, f, df], 1)])


def scene(meshes):
    """Many meshes (points, triangles) as one thing to shoot rays at, fast: scene.run(starts, directions, lengths) gives the triangle hit, or -1."""
    from embreex import rtcore_scene; from embreex.mesh_construction import TriangleMesh; s = rtcore_scene.EmbreeScene(); TriangleMesh(s, np.concatenate([np.asarray(P)[I] for P, I in meshes]).astype(np.float32)); return s


def ways(n, cut=0.):
    """n directions spread evenly over the sphere, from straight up down to the height `cut`."""
    y = 1 - (1 - cut) * (np.arange(n) + .5) / n; a = np.arange(n) * 2.399963; r = np.sqrt(np.maximum(0, 1 - y * y)); return np.stack([r * np.cos(a), y, r * np.sin(a)], 1)


def seen(s, P, I, eyes=(), n=140, low=-.12, rings=3):
    """Which triangles can be seen at all, from anywhere around the car above the road or from the given eyes; with their neighbours, so that no edge is lost."""
    c = P[I].mean(1); f = unit(np.cross(P[I[:, 1]] - P[I[:, 0]], P[I[:, 2]] - P[I[:, 0]])); out = np.zeros(len(I), bool)
    for d in ways(n, -abs(low)):
        for q in (c, (c + P[I[:, 0]]) / 2):
            k = np.flatnonzero(~out); side = np.sign(f[k] @ d)[:, None]; r = s.run((q[k] + f[k] * side * 4e-4 + d * 2e-4).astype(np.float32), np.tile(d, (len(k), 1)).astype(np.float32)); out[k[r < 0]] = True
    for e in eyes: k = np.flatnonzero(~out); d = np.array(e) - c[k]; l = np.linalg.norm(d, axis=1, keepdims=True); d /= l; r = s.run((c[k] + d * 5e-4).astype(np.float32), d.astype(np.float32), (l.ravel() - .01).astype(np.float32)); out[k[r < 0]] = True
    w, _ = weld(P, 1e-5); w = w[I]
    for _ in range(rings): v = np.zeros(w.max() + 1, bool); v[w[out]] = True; out = v[w].any(1)
    return out


def inner(s, P, N, I, n=140, low=-.12, rings=1):
    """Which triangles show their inside to somebody around the car, above the road."""
    c = P[I].mean(1); f = unit(np.cross(P[I[:, 1]] - P[I[:, 0]], P[I[:, 2]] - P[I[:, 0]])); f *= np.sign((f * N[I].mean(1)).sum(1))[:, None]; out = np.zeros(len(I), bool)
    for d in ways(n, -abs(low)): k = np.flatnonzero(~out & (f @ d < -.02)); r = s.run((c[k] - f[k] * 4e-4 + d * 2e-4).astype(np.float32), np.tile(d, (len(k), 1)).astype(np.float32)); out[k[r < 0]] = True
    w, _ = weld(P, 1e-5); w = w[I]
    for _ in range(rings): v = np.zeros(w.max() + 1, bool); v[w[out]] = True; out = v[w].any(1)
    return out


def light(s, P, N, rays=192, far=.6, floor=.035):
    """How much of the sky every point sees, from 0 to 1. The road counts as a dim part of it."""
    P, N = np.asarray(P), unit(np.asarray(N)); t = unit(np.cross(N, np.where(abs(N[:, 1:2]) < .9, [[0, 1., 0]], [[1., 0, 0]]))); b = np.cross(N, t); u = (np.arange(rays) + .5) / rays; g = np.arange(rays) * 2.399963; r = np.sqrt(u); L = np.stack([r * np.cos(g), r * np.sin(g), np.sqrt(1 - u)], 1); out = np.zeros(len(P)); o = (P + N * .0012).astype(np.float32)
    for x, y, z in L:
        d = t * x + b * y + N * z; h = s.run(o, d.astype(np.float32), np.full(len(o), far, np.float32), output=True); dist = np.minimum(h['tfar'], far); hit = h['primID'] >= 0; road = (d[:, 1] < -1e-3) & ((floor - o[:, 1]) / np.minimum(d[:, 1], -1e-3) < 1.2); free, q = np.where(road, .5, 1.), dist / far; out += np.where(hit, .55 * q ** 2 + np.maximum(free - .55, 0) * np.clip((q - .5) / .5, 0, 1) ** 2, free) # (something at the end of its reach takes nothing away, or a mirror leaves a step in the shade on the door)
    return out / rays
