# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Writes planar_head.obj (the View Figure's planar head): modelled by hand for SculptForge, no outside mesh or reference.
# Hand-modelled planar head, v1. Every vertex placed by hand (half head, x >= 0, mirrored). Frame: y up, +z face,
# units of the current head A (crown 1.1, chin -0.92). Rows are horizontal loops, columns run front midline (c0) to
# back midline (c8). A cell given as a string reuses another row's vertex (merging rows where the form is one plane).
import sys, math

R = {}
B = 'r5c6', 'r5c7', 'r5c8'   # the occiput's base: rows below share it at the back
R[0] = [(0, 1.12, 0.30), 'r0c2', (0.27, 1.13, 0.12), 'r0c4', (0.33, 1.14, -0.18), 'r0c4', (0.28, 1.12, -0.48), 'r0c8', (0, 1.10, -0.62)]
APEX = (0, 1.175, -0.18)
# cranium shoulder: forehead top turning into the top
R[1] = [(0, 0.97, 0.60), None, (0.37, 0.97, 0.44), (0.48, 0.98, 0.20), (0.53, 0.99, -0.08),
        (0.53, 0.98, -0.36), (0.48, 0.96, -0.62), None, (0, 0.93, -0.86)]
# upper forehead / widest cranium
R[2] = [(0, 0.66, 0.80), (0.22, 0.66, 0.77), (0.42, 0.64, 0.64), (0.60, 0.62, 0.38), (0.69, 0.60, 0.08),
        (0.71, 0.58, -0.28), (0.68, 0.56, -0.64), (0.48, 0.55, -0.94), (0, 0.54, -1.02)]
# brow shelf; ear top at the side; occiput at the back
R[3] = [(0, 0.29, 0.855), (0.16, 0.31, 0.835), (0.31, 0.31, 0.78), (0.46, 0.27, 0.66), (0.61, 0.26, 0.36),
        (0.69, 0.22, -0.04), (0.69, 0.20, -0.46), (0.50, 0.17, -0.94), (0, 0.15, -1.03)]
# eye line
R[4] = [(0, 0.15, 0.83), (0.13, 0.13, 0.73), (0.28, 0.14, 0.725), (0.44, 0.12, 0.65), (0.62, 0.08, 0.32),
        (0.69, 0.02, -0.06), (0.69, 0.00, -0.46), 'r5c7', 'r5c8']
# under the eye, cheekbone peak; the back drops to the occiput's base
R[5] = [(0, -0.04, 0.90), (0.09, -0.04, 0.81), (0.27, -0.05, 0.75), (0.46, -0.07, 0.65), (0.63, -0.08, 0.30),
        (0.67, -0.16, -0.06), (0.61, -0.32, -0.52), (0.41, -0.40, -0.72), (0, -0.44, -0.78)]
# nose tip
R[6] = [(0, -0.27, 1.00), (0.12, -0.30, 0.84), (0.20, -0.27, 0.79), (0.44, -0.31, 0.61), (0.59, -0.36, 0.28),
        (0.62, -0.36, -0.06), *B]
# under the nose
R[7] = [(0, -0.37, 0.86), (0.10, -0.37, 0.83), (0.22, -0.41, 0.77), (0.40, -0.45, 0.59), 'r6c4', 'r6c5', *B]
# the mouth: a line set back between the lips
R[8] = [(0, -0.50, 0.815), (0.11, -0.50, 0.805), (0.22, -0.53, 0.735), (0.35, -0.58, 0.57), (0.49, -0.58, 0.25),
        (0.53, -0.64, -0.08), *B]
# lower lip
R[9] = [(0, -0.58, 0.835), (0.12, -0.58, 0.82), 'r8c2', 'r8c3', 'r8c4', 'r8c5', *B]
# chin front; the jaw line runs down to it
R[10] = [(0, -0.77, 0.82), (0.11, -0.775, 0.785), (0.19, -0.76, 0.69), (0.30, -0.74, 0.53), (0.41, -0.70, 0.26),
         'r8c5', *B]
# under the jaw
R[11] = [(0, -0.895, 0.69), (0.10, -0.89, 0.655), (0.17, -0.87, 0.56), (0.25, -0.85, 0.42), (0.35, -0.79, 0.20),
         'r8c5', *B]
# neck top (throat in front, nape at the back)
R[12] = [(0, -0.97, 0.31), 'r12c2', (0.25, -0.93, 0.21), 'r12c4', (0.33, -0.84, -0.08), 'r12c4', (0.30, -0.68, -0.40),
         'r12c8', (0, -0.60, -0.50)]
# neck base: a bust cut, higher at the back; the neck widens a little into it
R[13] = [(0, -1.12, 0.33), 'r13c2', (0.28, -1.12, 0.21), 'r13c4', (0.36, -1.10, -0.08), 'r13c4', (0.31, -1.06, -0.36),
         'r13c8', (0, -1.04, -0.44)]

# The ear: an outline (y, z) seen from the side, x out from the head; a concha point set in; a base inside the head.
EAR = [((0.25, -0.11), 0.70), ((0.24, -0.30), 0.81), ((0.02, -0.40), 0.85), ((-0.32, -0.27), 0.77),
       ((-0.20, -0.08), 0.70)]
CONCHA = ((-0.04, -0.17), 0.68)
EAR_HIDDEN = {4}   # wall edges buried in the head

# Designed planes: cells (band r -> r+1, column c -> c+1) that must lie in one plane. 'M' = one plane across the midline.
PLANES = [
    ('M', (1, 0), (1, 1)),            # forehead, upper
    ('M', (2, 0), (2, 1)),            # forehead front
    ('S', (3, 1), (3, 2)),            # under the brow (upper socket)
    ('S', (4, 1), (4, 2)),            # lower lid / under the eye
    ('S', (4, 0), (5, 0)),            # side of the nose
    ('S', (5, 2), (6, 2), (7, 2)),    # cheek front
    ('S', (5, 3), (6, 3), (7, 3)),    # cheek side
    ('S', (1, 3), (1, 4)),            # cranium, upper side
    ('S', (2, 4), (2, 5)),            # cranium side
    ('M', (2, 7)),                    # back
    ('M', (3, 7)),                    # occiput
    ('M', (9, 0)),                    # chin front
    ('M', (0, 0), (0, 1)),            # top, front
    ('S', (0, 2), (0, 3), (0, 4), (0, 5)),  # top, side
    ('M', (0, 6), (0, 7)),            # top, back
    ('S', (9, 3), (9, 4)),            # jaw side
    ('S', (10, 2), (10, 3)),          # under the jaw
    ('M', (10, 0), (10, 1)),          # under the chin
]

PINNED = ['r4c1', 'r4c2', 'r4c3', 'r3c1', 'r3c2', 'r6c0', 'r6c1', 'r5c0', 'r8c0', 'r8c1', 'r8c2', 'r9c0', 'r10c0', 'r11c0']

def resolve():
    names = {}
    pos = {}
    for r, row in R.items():
        for c, v in enumerate(row):
            if v is not None and not isinstance(v, str): pos[f'r{r}c{c}'] = v
    def res(n):
        while True:
            r, c = n[1:].split('c'); v = R[int(r)][int(c)]
            if isinstance(v, str): n = v
            else: return n
    for r, row in R.items():
        for c in range(9):
            names[(r, c)] = None if row[c] is None else res(f'r{r}c{c}')
    return names, pos

CELL = {}

def build(diag=None):
    names, pos = resolve()
    faces = []
    nr = len(R)
    def line(r):
        out = []
        for c in range(9):
            n = names[(r, c)]
            if n is None: continue
            if out and out[-1][1] == n: continue
            out.append((c, n))
        return out
    for r in range(nr - 1):
        T, Bm = line(r), line(r + 1)
        i = j = 0
        while i < len(T) - 1 or j < len(Bm) - 1:
            if i < len(T) - 1 and j < len(Bm) - 1 and T[i + 1][0] == Bm[j + 1][0]:
                q = [T[i][1], T[i + 1][1], Bm[j + 1][1], Bm[j][1]]; key = (r, T[i][0]); i += 1; j += 1
            elif j == len(Bm) - 1 or (i < len(T) - 1 and T[i + 1][0] < Bm[j + 1][0]):
                q = [T[i][1], T[i + 1][1], Bm[j][1]]; key = (r, T[i][0]); i += 1
            else:
                q = [T[i][1], Bm[j + 1][1], Bm[j][1]]; key = (r, Bm[j][0]); j += 1
            u = []
            for n in q:
                if n not in u: u.append(n)
            if len(u) >= 3:
                faces.append(u); CELL.setdefault(key, []).append(u)
    top = [n for c, n in line(0)]
    bot = [n for c, n in line(nr - 1)]
    return pos, faces, top, bot

def _n(a, b, c):
    u = [b[i] - a[i] for i in range(3)]; v = [c[i] - a[i] for i in range(3)]
    n = (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
    l = math.sqrt(sum(x * x for x in n)) or 1
    return tuple(x / l for x in n)

def tri(V, F):
    out = []
    for f in F:
        if len(f) == 4:
            a, b, c, d = f
            # the diagonal with the gentler fold (calmer planes)
            d1 = sum(x * y for x, y in zip(_n(V[a], V[b], V[c]), _n(V[a], V[c], V[d])))
            d2 = sum(x * y for x, y in zip(_n(V[a], V[b], V[d]), _n(V[b], V[c], V[d])))
            out += [[a, b, c], [a, c, d]] if d1 >= d2 else [[a, b, d], [b, c, d]]
        else:
            out.append(f)
    return out

def _plane(P):
    c = [sum(p[i] for p in P) / len(P) for i in range(3)]
    # normal: Newell's method over the polygon ring (robust for near-planar quads)
    n = [0, 0, 0]
    for i in range(len(P)):
        a, b = P[i], P[(i + 1) % len(P)]
        n[0] += (a[1] - b[1]) * (a[2] + b[2]); n[1] += (a[2] - b[2]) * (a[0] + b[0]); n[2] += (a[0] - b[0]) * (a[1] + b[1])
    l = math.sqrt(sum(x * x for x in n)) or 1
    return c, [x / l for x in n]

GROUPS = []   # extra plane groups: lists of polygons (as vertex index lists) filled in by mirror_write

PIN = set()

def planarize(V, F, iters=200, keep=0.04):
    V0 = [list(p) for p in V]; V = [list(p) for p in V]
    polys = [[f] for f in F if len(f) >= 4] + GROUPS
    for _ in range(iters):
        acc = [[0.0, 0.0, 0.0, 0] for _ in V]
        for grp in polys:
            nn = [0.0, 0.0, 0.0]
            for f in grp:
                _, n1 = _plane([V[i] for i in f])
                for k in range(3): nn[k] += n1[k]
            l = math.sqrt(sum(x * x for x in nn)) or 1
            n = [x / l for x in nn]
            f = sorted(set(i for g in grp for i in g))
            c = [sum(V[i][k] for i in f) / len(f) for k in range(3)]
            for i in f:
                d = sum((V[i][k] - c[k]) * n[k] for k in range(3))
                for k in range(3): acc[i][k] += V[i][k] - d * n[k]
                acc[i][3] += 1
        for i, a in enumerate(acc):
            if a[3]:
                w = 0.5 if (round(abs(V0[i][0]), 5), round(V0[i][1], 5), round(V0[i][2], 5)) in PIN else keep
                for k in range(3): V[i][k] = (1 - w) * a[k] / a[3] + w * V0[i][k]
            if V0[i][0] == 0: V[i][0] = 0.0
    # exact symmetry: average each vertex with its mirror
    key = {}
    for i, p in enumerate(V0): key[(round(p[0], 6), round(p[1], 6), round(p[2], 6))] = i
    out = [tuple(p) for p in V]
    for i, p in enumerate(V0):
        j = key.get((round(-p[0], 6), round(p[1], 6), round(p[2], 6)))
        if j is not None:
            a, b = V[i], V[j]
            out[i] = ((a[0] - b[0]) / 2, (a[1] + b[1]) / 2, (a[2] + b[2]) / 2)
    err = 0
    for f in F:
        if len(f) >= 4:
            c, n = _plane([out[i] for i in f])
            err = max(err, max(abs(sum((out[i][k] - c[k]) * n[k] for k in range(3))) for i in f))
    print('max off-plane', round(err, 4), 'moved', round(max(math.dist(out[i], V0[i]) for i in range(len(V))), 3))
    return out

REACH = 1.20   # A's reach (bbox centre to farthest point): the head fills the compass like A

def roundcap(V):
    # round the back of the dome: points of the cranium further than REACH from the box centre come in radially
    c = [(min(p[i] for p in V) + max(p[i] for p in V)) / 2 for i in range(3)]
    out = []
    for p in V:
        d = math.dist(p, c)
        if p[1] > 0.3 and d > REACH:
            k = REACH / d
            p = tuple(c[i] + (p[i] - c[i]) * k for i in range(3))
        out.append(p)
    return out

def mirror_write(path):
    pos, faces, top, bot = build()
    # half -> full: midline (x == 0) shared
    idx = {}; V = []
    def vid(n, side):
        p = pos[n]
        key = (n, 0 if p[0] == 0 else side)
        if key not in idx:
            idx[key] = len(V)
            V.append((p[0] * side, p[1], p[2]))
        return idx[key]
    F = []
    for f in faces:
        # faces are wound for the +x side so that normals point out: (r,c)->(r,c+1)->(r+1,c+1): front->back along a row, top row first
        F.append([vid(n, 1) for n in reversed(f)])
        F.append([vid(n, -1) for n in f])
    for g in PLANES:
        cells = g[1:]; both = g[0] == 'M'
        sides = [(1,), (-1,)] if not both else [(1, -1)]
        for ss in sides:
            grp = []
            for side in ss:
                for rc in cells:
                    for f in CELL.get(rc, []):
                        grp.append([vid(n, side) for n in (reversed(f) if side > 0 else f)])
            if grp: GROUPS.append(grp)
    # ears: an outer rim (helix) sloping into a flat concha, walls behind
    for side in (1, -1):
        o = []; inn = []; bse = []
        cy, cz = CONCHA[0]
        for (y, z), x in EAR:
            o.append(len(V)); V.append((x * side, y, z))
        for (y, z), x in EAR:
            inn.append(len(V)); V.append(((CONCHA[1] + (x - CONCHA[1]) * 0.35) * side, cy + (y - cy) * 0.62, cz + (z - cz) * 0.62))
        for (y, z), x in EAR:
            bse.append(len(V)); V.append((0.60 * side, cy + (y - cy) * 0.75, cz + (z - cz) * 0.75))
        n = len(EAR)
        fl = list(reversed(inn)) if side > 0 else list(inn)
        F.append(fl)
        for i in range(n):
            j = (i + 1) % n
            r = [o[i], inn[i], inn[j], o[j]]
            w = [o[i], o[j], bse[j], bse[i]]
            if side < 0: r = r[::-1]; w = w[::-1]
            F.append(r)
            if i not in EAR_HIDDEN: F.append(w)
    # caps: full ring polygons
    ring = [vid(n, 1) for n in top] + [vid(n, -1) for n in reversed(top[1:-1])]
    ap = len(V); V.append(APEX)
    for i in range(len(ring)):
        F.append([ap, ring[i], ring[(i + 1) % len(ring)]])
    ringb = [vid(n, 1) for n in bot] + [vid(n, -1) for n in reversed(bot[1:-1])]
    F.append(list(reversed(ringb)))
    vol = 0
    for f in F:
        for i in range(1, len(f) - 1):
            a, b, c = V[f[0]], V[f[i]], V[f[i + 1]]
            vol += (a[0] * (b[1] * c[2] - b[2] * c[1]) - a[1] * (b[0] * c[2] - b[2] * c[0]) + a[2] * (b[0] * c[1] - b[1] * c[0])) / 6
    print('volume', round(vol, 3))
    for n in PINNED:
        p = pos[n]; PIN.add((round(p[0], 5), round(p[1], 5), round(p[2], 5)))
    V = roundcap(V)
    V = planarize(V, F)
    V = roundcap(V)
    F = tri(V, F)
    with open(path, 'w') as o:
        for p in V: o.write('v %.5f %.5f %.5f\n' % p)
        for f in F: o.write('f ' + ' '.join(str(i + 1) for i in f) + '\n')
    nt = sum(len(f) - 2 for f in F)
    print(path, len(V), 'verts', nt, 'tris')

if __name__ == '__main__':
    mirror_write(sys.argv[1])
