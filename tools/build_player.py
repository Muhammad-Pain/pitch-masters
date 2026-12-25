#!/usr/bin/env python3
"""Builds game/assets/characters/player.gltf+bin: a realistic footballer on the Quaternius (CC0) animation rig.
Body: MakeHuman base mesh, targets and weights (CC0). Kit, hair, cap and eyes are generated from its helper geometry.
usage: build_player.py <makehuman/data dir> <AnimationLibrary_Godot_Standard.gltf> <out dir>"""
import json, sys, os, numpy as np
from collections import defaultdict
D, SRC, OUT = sys.argv[1] + '/', sys.argv[2], sys.argv[3]
R = dict(shirt=0, shorts=1, socks=2, boots=3, skin=4, hair=5, head=6, hands=7, eye=8, cap=9, inner=10, sole=11)

# ---------------------------------------------------------------- source mesh
V, VT, F, FT, G = [], [], [], [], []
g = None
for l in open(D + '3dobjs/base.obj'):
    if l.startswith('v '): V.append([float(x) for x in l.split()[1:4]])
    elif l.startswith('vt '): VT.append([float(x) for x in l.split()[1:3]])
    elif l.startswith('g '): g = l.split()[1]
    elif l.startswith('f ') and not g.startswith('joint'):
        p = [q.split('/') for q in l.split()[1:]]
        if len(p) == 3: p.append(p[2])
        F.append([int(q[0]) - 1 for q in p]); FT.append([int(q[1]) - 1 for q in p]); G.append(g)
V = np.array(V); VT = np.array(VT); F = np.array(F); FT = np.array(FT); G = np.array(G)
def tgt(p, w):
    for l in open(D + 'targets/macrodetails/' + p + '.target'):
        if l[0] == '#' or not l.strip(): continue
        a = l.split(); V[int(a[0])] += w * np.array([float(x) for x in a[1:4]])
tgt('caucasian-male-young', .82); tgt('asian-male-young', .18)
tgt('universal-male-young-averagemuscle-averageweight', .5); tgt('universal-male-young-maxmuscle-averageweight', .5)
y0 = V[:13380, 1].min(); s = 1.80 / (V[:13380, 1].max() - y0)
V = (V - [0, y0, 0]) * s
S = json.load(open(D + 'rigs/default.mhskel')); J = {k: V[v].mean(0) for k, v in S['joints'].items()}
head = lambda b: J[S['bones'][b]['head']]
W = json.load(open(D + 'rigs/default_weights.mhw'))['weights']

# ---------------------------------------------------------------- target rig
gl = json.load(open(SRC)); bin0 = open(os.path.join(os.path.dirname(SRC), gl['buffers'][0]['uri']), 'rb').read()
sk = gl['skins'][0]; ac = gl['accessors'][sk['inverseBindMatrices']]; bv = gl['bufferViews'][ac['bufferView']]
ibm = np.frombuffer(bin0, np.float32, ac['count'] * 16, bv.get('byteOffset', 0) + ac.get('byteOffset', 0)).reshape(-1, 4, 4).transpose(0, 2, 1)
names = [gl['nodes'][j]['name'] for j in sk['joints']]; idx = {n: i for i, n in enumerate(names)}
T = {n: np.linalg.inv(m)[:3, 3] for n, m in zip(names, ibm)}

def dest(b):
    if b[-2:] in ('.L', '.R'): n, sd = b[:-2], b[-2:]
    else: n, sd = b, ''
    if n.startswith('pelvis') or n == 'root': return 'DEF-hips'
    if n in ('spine05', 'spine04'): return 'DEF-spine.001'
    if n == 'spine03': return 'DEF-spine.002'
    if n in ('spine02', 'spine01', 'breast'): return 'DEF-spine.003'
    if n.startswith('neck'): return 'DEF-neck'
    if n in ('clavicle', 'shoulder01'): return 'DEF-shoulder' + sd
    if n.startswith('upperarm'): return 'DEF-upper_arm' + sd
    if n.startswith('lowerarm'): return 'DEF-forearm' + sd
    if n == 'wrist' or n.startswith('metacarpal'): return 'DEF-hand' + sd
    if n.startswith('finger'):
        f, k = n[6:].split('-'); return 'DEF-' + {'1': 'thumb', '2': 'f_index', '3': 'f_middle', '4': 'f_ring', '5': 'f_pinky'}[f] + '.0' + k + sd
    if n.startswith('upperleg'): return 'DEF-thigh' + sd
    if n.startswith('lowerleg'): return 'DEF-shin' + sd
    if n == 'foot': return 'DEF-foot' + sd
    if n.startswith('toe'): return 'DEF-toe' + sd
    return 'DEF-head'
WM = np.zeros((len(V), len(names)))
for b, ws in W.items():
    c = idx[dest(b)]
    for i, w in ws:
        if i < len(V): WM[i, c] += w
sm = WM.sum(1); WM[sm == 0, idx['DEF-hips']] = 1; WM /= WM.sum(1, keepdims=True)

# ---------------------------------------------------------------- warp to the rig's T pose
def rot(a, b):
    a = a / np.linalg.norm(a); b = b / np.linalg.norm(b); v = np.cross(a, b); c = a @ b
    K = np.array([[0, -v[2], v[1]], [v[2], 0, -v[0]], [-v[1], v[0], 0]]); return np.eye(3) + K + K @ K / (1 + c)
X = {}
def seg(n, h0, t0, h1, t1, perp=1.0):
    d = (t0 - h0); L0 = np.linalg.norm(d); d /= L0; L1 = np.linalg.norm(t1 - h1)
    M = perp * (np.eye(3) - np.outer(d, d)) + (L1 / L0) * np.outer(d, d)
    A = rot(d, t1 - h1) @ M; X[n] = (A, h1 - A @ h0)
ident = lambda n, sh: X.__setitem__(n, (np.eye(3), np.array(sh)))
ident('DEF-hips', [0, -.012, .012]); ident('DEF-spine.001', [0, -.008, .004]); ident('DEF-spine.002', [0, -.004, -.006])
ident('DEF-spine.003', [0, 0, -.028]); ident('DEF-neck', [0, 0, -.034]); ident('DEF-head', [0, 0, -.036]); ident('root', [0, 0, 0])
for q in 'LR':
    e = '.' + q; h = lambda b: head(b + e); t = lambda b: T['DEF-' + b + e]
    ident('DEF-shoulder' + e, [0, .004, -.055])
    seg('DEF-upper_arm' + e, h('upperarm01'), h('lowerarm01'), t('upper_arm'), t('forearm'), 1.02)
    seg('DEF-forearm' + e, h('lowerarm01'), h('wrist'), t('forearm'), t('hand'), 1.02)
    seg('DEF-hand' + e, h('wrist'), h('finger3-1'), t('hand'), t('f_middle.01'))
    for k, f in enumerate(['thumb', 'f_index', 'f_middle', 'f_ring', 'f_pinky'], 1):
        for j in (1, 2, 3):
            a, b = h(f'finger{k}-{j}'), J[S['bones'][f'finger{k}-{j}{e}']['tail']]
            t0 = t(f'{f}.0{j}'); t1 = t(f'{f}.0{j+1}') if j < 3 else t0 + (t0 - t(f'{f}.02')) * .8
            seg(f'DEF-{f}.0{j}{e}', a, b, t0, t1)
    seg('DEF-thigh' + e, h('upperleg01'), h('lowerleg01'), t('thigh'), t('shin'), 1.0)
    seg('DEF-shin' + e, h('lowerleg01'), h('foot'), t('shin'), t('foot'), 1.0)
    A = np.eye(3); a = h('toe3-1') - h('foot'); yaw = np.arctan2(a[0], a[2]); c, z = np.cos(-yaw), np.sin(-yaw)
    A = np.array([[c, 0, z], [0, 1, 0], [-z, 0, c]]) * 1.0
    f0 = h('foot'); tr = np.array([t('foot')[0], f0[1], t('foot')[2]]) - A @ f0
    X['DEF-foot' + e] = (A, tr); X['DEF-toe' + e] = (A, tr)
def warp(P, w):
    o = np.zeros_like(P)
    for n, (A, tr) in X.items():
        c = w[:, idx[n]]; m = c > 0
        o[m] += c[m, None] * (P[m] @ A.T + tr)
    return o
P = warp(V, WM)

# ---------------------------------------------------------------- mesh helpers
class M:
    def __init__(s, P, F, W, uv=None): s.P, s.F, s.W = P, F, W; s.uv = uv if uv is not None else np.zeros((len(P), 2))
def take(fsel, src=P, w=WM):
    f = F[fsel]; u, inv = np.unique(f, return_inverse=True); return M(src[u].copy(), inv.reshape(f.shape), w[u].copy()), u
def subdiv(m):
    """Catmull-Clark, boundaries kept as curves"""
    P, F = m.P, m.F; nP = len(P); E = {}; ef = defaultdict(list)
    fp = P[F].mean(1); fw = m.W[F].mean(1)
    for fi, f in enumerate(F):
        for a, b in zip(f, np.roll(f, -1)):
            if a != b: ef[(min(a, b), max(a, b))].append(fi)
    eP, eW = [], []
    for k, (e, fs) in enumerate(ef.items()):
        E[e] = nP + len(F) + k; mid = (P[e[0]] + P[e[1]]) / 2
        eP.append((mid + fp[fs].mean(0)) / 2 if len(fs) == 2 else mid); eW.append((m.W[e[0]] + m.W[e[1]]) / 2)
    vf = np.zeros((nP, 3)); vn = np.zeros(nP); ve = np.zeros((nP, 3)); en = np.zeros(nP); bv = defaultdict(list)
    for fi, f in enumerate(F):
        for a in set(f): vf[a] += fp[fi]; vn[a] += 1
    for (a, b), fs in ef.items():
        mid = (P[a] + P[b]) / 2; ve[a] += mid; ve[b] += mid; en[a] += 1; en[b] += 1
        if len(fs) == 1: bv[a].append(b); bv[b].append(a)
    n = np.maximum(en, 1)[:, None]; Q = (vf / np.maximum(vn, 1)[:, None] + 2 * ve / n + (n - 3) * P) / n
    for a, nb in bv.items(): Q[a] = P[a] * .75 + P[nb[:2]].mean(0) * .25 if len(nb) >= 2 else P[a]
    nf = []
    for fi, f in enumerate(F):
        c = nP + fi
        for k in range(4):
            a, b, p = f[k], f[(k + 1) % 4], f[k - 1]
            if a == b: continue
            e1 = E[(min(a, b), max(a, b))]; p = p if p != a else f[k - 2]; e0 = E[(min(a, p), max(a, p))]
            nf.append([a, e1, c, e0])
    return M(np.vstack([Q, fp, np.array(eP)]), np.array(nf), np.vstack([m.W, fw, np.array(eW)]))
def normals(P, F):
    n = np.zeros_like(P); a = np.cross(P[F[:, 2]] - P[F[:, 0]], P[F[:, 3]] - P[F[:, 1]])
    for k in range(4): np.add.at(n, F[:, k], a)
    return n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)
def smooth(m, it, lam=.5, keep=None, what='P'):
    A = getattr(m, what); e = np.vstack([m.F[:, [k, (k + 1) % 4]] for k in range(4)]); e = np.vstack([e, e[:, ::-1]])
    cnt = np.bincount(e[:, 0], minlength=len(A))[:, None]
    for _ in range(it):
        q = np.zeros_like(A); np.add.at(q, e[:, 0], A[e[:, 1]]); q = A + lam * (q / np.maximum(cnt, 1) - A)
        if keep is not None: q[keep] = A[keep]
        A = q
    setattr(m, what, A)
def border(m):
    c = defaultdict(int)
    for f in m.F:
        for a, b in zip(f, np.roll(f, -1)):
            if a != b: c[(min(a, b), max(a, b))] += 1
    return np.array(sorted({v for e, n in c.items() if n == 1 for v in e}))
st = lambda a, b, x: (lambda t: t * t * (3 - 2 * t))(np.clip((x - a) / (b - a), 0, 1))

out = []  # (P, F(quads), W, region, extra, uv)
def add(m, region, extra=None, N=None):
    out.append((m.P, m.F, m.W, np.full(len(m.P), R[region]) if isinstance(region, str) else region, np.zeros(len(m.P)) if extra is None else extra, normals(m.P, m.F) if N is None else N))

fc = P[F].mean(1); fw = WM[F].mean(1); dom = np.array(names)[fw.argmax(1)]
body = G == 'body'; tights = G == 'helper-tights'
arm = np.char.find(dom, 'arm') >= 0; hand = (np.char.find(dom, 'hand') >= 0) | (np.char.find(dom, '.0') >= 0) & (np.char.find(dom, 'spine') < 0)
headf = np.isin(dom, ['DEF-head', 'DEF-neck'])
leg = (np.char.find(dom, 'thigh') >= 0) | (np.char.find(dom, 'shin') >= 0); foot = (np.char.find(dom, 'foot') >= 0) | (np.char.find(dom, 'toe') >= 0)
ax = np.abs(fc[:, 0])

def loops(m):
    c = defaultdict(int); d = {}
    for f in m.F:
        for a, b in zip(f, np.roll(f, -1)):
            if a != b: c[(min(a, b), max(a, b))] += 1
    for f in m.F:
        for a, b in zip(f, np.roll(f, -1)):
            if a != b and c[(min(a, b), max(a, b))] == 1: d[a] = b
    r = []
    while d:
        a = next(iter(d)); l = []
        while a in d: l.append(a); a = d.pop(a)
        r.append(np.array(l))
    return r
def relax_loop(m, l, it=6):
    q = m.P[l]
    for _ in range(it): q = .5 * q + .25 * (np.roll(q, 1, 0) + np.roll(q, -1, 0))
    m.P[l] = q
def extrude(m, l, rings, ws=None):
    """rings: list of positions arrays along loop l; winding continues the surface"""
    prev = l
    for k, q in enumerate(rings):
        o = len(m.P); m.P = np.vstack([m.P, q]); m.W = np.vstack([m.W, m.W[l] if ws is None else ws[k]]); cur = np.arange(o, o + len(l)); pn, cn = np.roll(prev, -1), np.roll(cur, -1)
        m.F = np.vstack([m.F, np.c_[pn, prev, cur, cn]]); prev = cur
    return prev

# ---- shirt: torso + sleeves from the tights helper; hem, cuffs and collar are extruded from clean loops
SLEEVE = .40; HEM = .895
fy = P[F][:, :, 1]; fx = np.abs(P[F][:, :, 0]); fz = P[F][:, :, 2]
neckline = 1.487 - .30 * (fc[:, 2] + .035)           # higher at the nape than at the throat
m, u = take(tights & (~hand) & (~foot) & (fy.min(1) > 1.0) & (fx.max(1) < .345) & ((fc[:, 1] < neckline) | (ax > .10)))
smooth(m, 5, .5, border(m)); L = sorted(loops(m), key=lambda l: -len(l)); print('shirt loops', [(len(l), m.P[l].mean(0).round(2)) for l in L])
wl = [l for l in L if m.P[l, 1].mean() < 1.15][0]; nl = [l for l in L if abs(m.P[l, 0].mean()) < .05 and m.P[l, 1].mean() > 1.3][0]; sls = [l for l in L if abs(m.P[l, 0].mean()) > .2]
m.P[wl, 1] = m.P[wl, 1].mean(); relax_loop(m, wl, 3); relax_loop(m, nl, 8)
for l in sls: m.P[l, 0] = m.P[l, 0].mean(); relax_loop(m, l, 2)
q0 = m.P[wl]; c = q0.mean(0); ang = np.arctan2(q0[:, 0], q0[:, 2] - c[2]); w0 = m.W[wl]; rg, ww = [], []
hipw = np.zeros(len(names)); hipw[idx['DEF-hips']] = 1
for k in range(1, 5):
    t = k / 4; r = q0.copy(); r[:, 0] = c[0] + (q0[:, 0] - c[0]) * (1 + .10 * t); r[:, 2] = c[2] + (q0[:, 2] - c[2]) * (1 + .17 * t) - .008 * t; r[:, 1] = q0[:, 1] + (HEM - q0[:, 1]) * t; rg.append(r)
    w = w0 * (1 - t * .75) + hipw * t * .75; sw = .22 * t * t; lf = st(-.05, .05, r[:, 0])[:, None]
    w *= 1 - sw; w[:, idx['DEF-thigh.L']] += sw * lf[:, 0]; w[:, idx['DEF-thigh.R']] += sw * (1 - lf[:, 0]); ww.append(w)
extrude(m, wl, rg, ww)
for l in sls:
    q0 = m.P[l]; c = q0.mean(0); sd = np.sign(c[0]); rg = []
    for t in (.5, 1.):
        r = c + (q0 - c) * (1 + .05 * t); r[:, 0] = q0[:, 0] + sd * (SLEEVE - abs(c[0])) * t; rg.append(r)
    extrude(m, l, rg)
m = subdiv(m); N = normals(m.P, m.F); y = m.P[:, 1]; axv = np.abs(m.P[:, 0])
sleeve = st(.19, .27, axv) * (y > 1.3); torso = 1 - sleeve
loose = .011 + torso * (.017 * st(1.38, 1.15, y) + .004 * st(1.1, .92, y)) + sleeve * (.008 + .012 * st(.24, .39, axv))
loose *= 1 - .8 * st(1.42, 1.49, y) * (axv < .15)
m.P = m.P + N * loose[:, None] * np.array([1, .6, 1]); smooth(m, 8, .5, border(m)); 
N = normals(m.P, m.F); x, y, z = m.P.T; axv = np.abs(x); th = np.arctan2(x, z)
fold = .0050 * st(1.22, .95, y) * np.sin(th * 7 + 6 * y + 1.6 * np.sin(5 * y)) + .0036 * st(1.32, 1.10, y) * st(.90, 1.0, y) * np.sin(34 * y + 3 * np.sin(2 * th + 1) + 6 * axv) * np.abs(np.sin(th * 1.5 + .5))
fold += .0040 * sleeve * np.sin(62 * (axv - .2) + 3 * np.sin(np.arctan2(z + .06, y - 1.44) * 2)) * st(.2, .28, axv) * st(.40, .34, axv) + .0045 * np.exp(-((axv - .17) / .05) ** 2) * np.sin(55 * (y - 1.2 + axv)) * (y < 1.42) * (y > 1.15)
m.P += N * fold[:, None]
nl = [l for l in loops(m) if abs(m.P[l, 0].mean()) < .05 and m.P[l, 1].mean() > 1.3][0]; relax_loop(m, nl, 6)
q0 = m.P[nl]; c = q0.mean(0); NN = normals(m.P, m.F)[nl]; extrude(m, nl, [q0 + NN * .003 + [0, .003, 0], c + (q0 - c) * .93 + [0, .014, 0], c + (q0 - c) * .82 + [0, .030, 0], c + (q0 - c) * .79 + [0, .026, 0]])
ex = np.zeros(len(m.P)); ex[-4 * len(nl):] = 1; smooth(m, 3, .5, what='W'); add(m, 'shirt', ex)

# ---- shorts
m, u = take(tights & ((leg & (fy.min(1) > .66)) | ((~leg) & (~arm) & (~hand) & (~foot) & (fy.max(1) < 1.04))))
smooth(m, 5, .5, border(m)); L = loops(m); print('shorts loops', [(len(l), m.P[l].mean(0).round(2)) for l in L])
for l in L:
    c = m.P[l].mean(0); m.P[l, 1] = c[1]; relax_loop(m, l, 3)
    if c[1] < .8:
        q0 = m.P[l].copy(); rg = []
        for t in (.5, 1.): r = q0.copy(); r[:, 1] = c[1] + (.585 - c[1]) * t; rg.append(r)
        extrude(m, l, rg)
m = subdiv(m); N = normals(m.P, m.F); y = m.P[:, 1]
m.P += N * (.007 + .036 * st(.90, .60, y))[:, None] * np.array([1, .1, 1]); smooth(m, 6, .5, border(m))
N = normals(m.P, m.F); y = m.P[:, 1]; sx = np.sign(m.P[:, 0]); th = np.arctan2(m.P[:, 0] - sx * .1, m.P[:, 2])
m.P += N * (.0080 * st(.86, .62, y) * np.sin(th * 5 + 6 * y + sx) + .003 * np.sin(34 * y + 2 * np.sin(2 * th)) * st(.98, .85, y))[:, None]
sx = np.where(m.W[:, idx['DEF-thigh.L']] >= m.W[:, idx['DEF-thigh.R']], 1, -1); low = (y < .84) & (m.P[:, 0] * sx < .004); m.P[low, 0] = sx[low] * .004
smooth(m, 3, .5, what='W'); add(m, 'shorts')

# ---- socks and boots
m, u = take(tights & ((np.char.find(dom, 'shin') >= 0) | foot) & (fy.max(1) < .47))
smooth(m, 2, .5, border(m))
for l in loops(m): m.P[l, 1] = .455; relax_loop(m, l, 3)
m = subdiv(m); N = normals(m.P, m.F); m.P += N * .0045; y = m.P[:, 1]; m.P += N * (.0035 * st(.415, .43, y))[:, None]
low = m.P[:, 1] < .022; m.P[low, 1] = .012 + (m.P[low, 1] - .012) * .15; NN = normals(m.P, m.F); add(M(m.P.copy(), m.F, m.W), 'socks', None, NN)
cy = m.P[m.F][:, :, 1].mean(1); cz = m.P[m.F][:, :, 2].mean(1); isb = cy < .088 + .030 * st(-.02, -.07, cz)
uu, inv = np.unique(m.F[isb], return_inverse=True); q = M(m.P[uu] + NN[uu] * .0065, inv.reshape(-1, 4), m.W[uu])
for l in loops(q): relax_loop(q, l, 10); rn = normals(q.P, q.F)[l]; q0 = q.P[l].copy(); extrude(q, l, [q0 - rn * .007 - [0, .004, 0]])
q.P[:, 1] = np.maximum(q.P[:, 1], .010); add(q, 'boots')
# studs
sp, sf, sw = [], [], []
for sd in (1, -1):
    for (a, c) in ((.035, .15), (-.035, .15), (.03, .09), (-.035, .09), (.025, -.06), (-.028, -.06)):
        cx = sd * .089 + a; o = len(sp)
        for yy, r0 in ((.016, .0075), (-.002, .005)):
            for k in range(4): sp.append([cx + r0 * np.cos(k * np.pi / 2), yy, c + r0 * np.sin(k * np.pi / 2)])
        for k in range(4): sf.append([o + k, o + (k + 1) % 4, o + 4 + (k + 1) % 4, o + 4 + k])
        sf.append([o + 4, o + 5, o + 6, o + 7])
        w = np.zeros(len(names)); w[idx['DEF-foot.' + ('L' if sd > 0 else 'R')]] = 1; sw += [w] * 8
add(M(np.array(sp), np.array(sf), np.array(sw)), 'sole')

# ---- visible skin: head+neck, arms, knees
skinf = body & ~arm & ~hand & ~leg & ~foot & (fc[:, 1] > neckline - .045) & (fc[:, 1] > 1.42) & (ax < .12)
Nb = normals(P, F[body])
m, u = take(skinf); under = st(.012, -.012, m.P[:, 1] - (1.487 - .30 * (m.P[:, 2] + .035))); m.P -= Nb[u] * (.016 * under)[:, None]; add(m, 'head', None, Nb[u])
hm, hu = m, u
m, u = take(body & arm & (ax > .355)); add(m, 'skin', None, Nb[u])
m, u = take(body & hand); add(m, 'hands', None, Nb[u])
m, u = take(body & leg & (fc[:, 1] < .645) & (fc[:, 1] > .40)); add(m, 'skin', None, Nb[u])
# eyes
for q in ('helper-l-eye', 'helper-r-eye'):
    m, u = take(G == q); c = (m.P.max(0) + m.P.min(0)) / 2; N = m.P - c; N /= np.linalg.norm(N, axis=1, keepdims=True)
    fwd = N[:, 2]; add(m, 'eye', fwd, N); print(q, c, np.ptp(m.P, axis=0))
# eyelashes
m, u = take(np.isin(G, ['helper-l-eyelashes-2', 'helper-r-eyelashes-2'])); add(m, 'inner', None)

# ---- hair shell (extra = thickness factor) and cap from the scalp
c0 = np.array([0, 1.70, .02])
def scalp(P): # signed "inside the hair" field: >0 hair
    x, y, z = np.abs(P[:, 0]), P[:, 1], P[:, 2]
    front = 1.757 - .035 * st(.045, .075, x)       # hairline over the forehead, receding to the temple
    side = 1.700 + 0 * x                             # above the ear, sideburn
    back = 1.612
    line = np.where(z > .055, front, np.where(z > -.0, side + (front - side) * st(.03, .055, z), back + (side - back) * st(-.045, .0, z)))
    return y - line
hp = hm.P[hm.F].mean(1); ear = (np.abs(hp[:, 0]) > .073) & (hp[:, 1] < 1.725) & (hp[:, 2] < .045) & (hp[:, 2] > -.03)
sel = (scalp(hp) > -.014) & ~ear
uu, inv = np.unique(hm.F[sel], return_inverse=True); q = M(hm.P[uu].copy(), inv.reshape(-1, 4), hm.W[uu]); q = subdiv(q)
f = st(-.004, .030, scalp(q.P)); smooth(q, 4, .5, border(q)); NN = normals(q.P, q.F); d = q.P - c0; d /= np.linalg.norm(d, axis=1, keepdims=True); NN = NN * .5 + d * .5; NN /= np.linalg.norm(NN, axis=1, keepdims=True)
q.P += NN * (.0045 * f - .0012)[:, None]; add(q, 'hair', f, NN)
# cap (tubeteika): a low four-sided cap sitting on the crown
K, rows = 32, [(1.752, 1.0, 1.0), (1.768, 1.012, 1.0), (1.79, 1.0, .8), (1.808, .97, .4), (1.822, .86, .2), (1.832, .62, .5), (1.8385, .34, 1), (1.841, .001, 1)]
top = hm.P[(hm.P[:, 1] > 1.75)]; cx, cz = 0., (top[:, 2].max() + top[:, 2].min()) / 2; ra, rb = np.ptp(top[:, 0]) / 2 + .011, np.ptp(top[:, 2]) / 2 + .010; print('cap', ra, rb, cz)
cp = []
for (yy, r0, _) in rows:
    for k in range(K):
        a = 2 * np.pi * k / K; sq = 1 + .035 * np.cos(4 * a); cp.append([ra * r0 * sq * np.sin(a), yy + .006 * np.cos(a) , cz + rb * r0 * sq * np.cos(a)])
cf = [[i * K + k, i * K + (k + 1) % K, (i + 1) * K + (k + 1) % K, (i + 1) * K + k] for i in range(len(rows) - 1) for k in range(K)]
w = np.zeros((len(cp), len(names))); w[:, idx['DEF-head']] = 1
exc = np.repeat(np.linspace(0, 1, len(rows)), K); add(M(np.array(cp), np.array(cf), w), 'cap', exc)

# ---------------------------------------------------------------- merge, AO, write
Ps, Fs, Ws, Rs, Es, Ns = [], [], [], [], [], []; o = 0
for (p, f, w, r, e, n) in out:
    Ps.append(p); Fs.append(f + o); Ws.append(w); Rs.append(r); Es.append(e); Ns.append(n); o += len(p)
Pm, Fm, Wm, Rm, Em, Nm = [np.concatenate(a) for a in (Ps, Fs, Ws, Rs, Es, Ns)]
tri = np.vstack([Fm[:, [0, 1, 2]], Fm[:, [0, 2, 3]]]); a = Pm[tri]; ok = np.linalg.norm(np.cross(a[:, 1] - a[:, 0], a[:, 2] - a[:, 0]), axis=1) > 1e-10; tri = tri[ok]
import trimesh
occ = trimesh.Trimesh(Pm, tri[~np.isin(Rm[tri[:, 0]], [5, 9, 10])], process=False)
rng = np.random.default_rng(1); nr = 48; hit = np.zeros(len(Pm))
for k in range(nr):
    d = rng.normal(size=(len(Pm), 3)); d /= np.linalg.norm(d, axis=1, keepdims=True); d = d + Nm * 1.02; d /= np.linalg.norm(d, axis=1, keepdims=True)
    loc, ri, _ = occ.ray.intersects_location(Pm + Nm * .004, d, multiple_hits=False)
    dd = np.linalg.norm(loc - Pm[ri], axis=1); hit[ri] += np.clip(1 - dd / .25, 0, 1)
ao = 1 - hit / nr
for (r) in (5, 9, 8): ao[Rm == r] = np.maximum(ao[Rm == r], .8)

adj = np.vstack([tri[:, [0, 1]], tri[:, [1, 2]], tri[:, [2, 0]]]); adj = np.vstack([adj, adj[:, ::-1]]); cn = np.maximum(np.bincount(adj[:, 0], minlength=len(ao)), 1)
for _ in range(3): ao = .4 * ao + .6 * np.bincount(adj[:, 0], ao[adj[:, 1]], len(ao)) / cn
print('verts', len(Pm), 'tris', len(tri), {k: int((Rm[tri[:, 0]] == v).sum()) for k, v in R.items()}, 'ao', ao.min(), ao.mean())
if os.environ.get('PREVIEW'): np.savez('/tmp/player_mesh.npz', P=Pm, T=tri, R=Rm, E=Em, N=Nm, ao=ao)
top4 = np.argsort(-Wm, axis=1)[:, :4]; w4 = np.take_along_axis(Wm, top4, 1); w4[w4 < .01] = 0; w4 /= w4.sum(1, keepdims=True)
joints = np.where(w4 > 0, top4, 0).astype(np.uint8)
# drop the old mesh data: keep only accessors used by animations and the skin
used = {sk['inverseBindMatrices']}
KEEP = {'Idle_Loop', 'Walk_Loop', 'Jog_Fwd_Loop', 'Sprint_Loop', 'Jump_Loop', 'Jump_Start', 'Jump_Land', 'Dance_Loop', 'Sitting_Idle_Loop', 'Crouch_Idle_Loop', 'Crouch_Fwd_Loop', 'Hit_Chest', 'Hit_Head', 'A_TPose', 'Idle_Talking_Loop', 'Roll', 'Punch_Cross', 'Punch_Jab', 'Interact', 'PickUp_Table', 'Death01', 'Spell_Simple_Shoot', 'Sword_Attack', 'Push_Loop', 'Walk_Formal_Loop', 'Fixing_Kneeling', 'Spell_Simple_Idle_Loop'}
gl['animations'] = [a for a in gl['animations'] if a['name'] in KEEP]
for an in gl['animations']:
    for q in an['samplers']: used |= {q['input'], q['output']}
nb = bytearray(); nac, nbv, remap = [], [], {}
def push(data, extra, target=None):
    while len(nb) % 4: nb.append(0)
    v = {'buffer': 0, 'byteOffset': len(nb), 'byteLength': len(data)}
    if target: v['target'] = target
    nb.extend(data); nbv.append(v); nac.append({'bufferView': len(nbv) - 1, **extra}); return len(nac) - 1
CS = {5126: 4, 5123: 2, 5121: 1, 5125: 4, 5122: 2, 5120: 1}; TC = {'SCALAR': 1, 'VEC3': 3, 'VEC4': 4, 'MAT4': 16, 'VEC2': 2}
for i in sorted(used):
    q = gl['accessors'][i]; v = gl['bufferViews'][q['bufferView']]; st0 = v.get('byteOffset', 0) + q.get('byteOffset', 0); n = q['count'] * CS[q['componentType']] * TC[q['type']]
    remap[i] = push(bin0[st0:st0 + n], {k: z for k, z in q.items() if k not in ('bufferView', 'byteOffset')})
for an in gl['animations']:
    for q in an['samplers']: q['input'], q['output'] = remap[q['input']], remap[q['output']]
sk['inverseBindMatrices'] = remap[sk['inverseBindMatrices']]
f32 = lambda a: np.asarray(a, np.float32).tobytes()
n = len(Pm); pa = push(f32(Pm), dict(componentType=5126, count=n, type='VEC3', min=[float(x) for x in Pm.min(0)], max=[float(x) for x in Pm.max(0)]), 34962)
at = dict(POSITION=pa, NORMAL=push(f32(Nm), dict(componentType=5126, count=n, type='VEC3'), 34962),
    TEXCOORD_0=push(f32(np.c_[(Rm + .5) / 16, Em]), dict(componentType=5126, count=n, type='VEC2'), 34962),
    TEXCOORD_1=push(f32(np.c_[ao, Em]), dict(componentType=5126, count=n, type='VEC2'), 34962),
    JOINTS_0=push(joints.tobytes(), dict(componentType=5121, count=n, type='VEC4'), 34962), WEIGHTS_0=push(f32(w4), dict(componentType=5126, count=n, type='VEC4'), 34962))
ix = push(tri.astype(np.uint32).tobytes(), dict(componentType=5125, count=tri.size, type='SCALAR'), 34963)
gl['meshes'][0]['primitives'] = [{'attributes': at, 'indices': ix, 'material': 0}]; gl['materials'] = gl['materials'][:1]
gl['accessors'], gl['bufferViews'] = nac, nbv; gl['buffers'] = [{'uri': 'player.bin', 'byteLength': len(nb)}]
open(OUT + '/player.gltf', 'w').write(json.dumps(gl, separators=(',', ':'))); open(OUT + '/player.bin', 'wb').write(nb); print('bin', len(nb))
