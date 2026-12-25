#!/usr/bin/env python3
"""Generates every photo-detail texture of the game into game/assets/tex (nothing is downloaded; all original work).
usage: build_textures.py <player.gltf> <out dir>"""
import sys, os, json, math, subprocess, tempfile, numpy as np, cv2
from scipy.spatial import cKDTree
PL, OUT = sys.argv[1], sys.argv[2]; HERE = os.path.dirname(os.path.abspath(__file__)); rng = np.random.default_rng(7)
def save(n, a):
    a = np.clip(a, 0, 255).astype(np.uint8); a = cv2.cvtColor(a, cv2.COLOR_RGBA2BGRA if a.shape[2] == 4 else cv2.COLOR_RGB2BGR); cv2.imwrite(f'{OUT}/{n}.png', a, [cv2.IMWRITE_PNG_COMPRESSION, 6]); print(n, a.shape)
def fnoise(n, lo, hi, p=1.0, seed=0, ax=1.0, ay=1.0):
    """seamless band-limited noise, normalised to 0..1"""
    r = np.random.default_rng(seed); f = np.fft.rfft2(r.normal(size=(n, n)).astype(np.float32)); y = np.fft.fftfreq(n)[:, None] * n * ay; x = np.fft.rfftfreq(n)[None] * n * ax
    k = np.hypot(x, y); m = np.where((k >= lo) & (k <= hi), 1 / np.maximum(k, 1) ** p, 0); a = np.fft.irfft2(f * m, (n, n)); a -= a.mean(); return np.clip(a / (a.std() * 5) + .5, 0, 1).astype(np.float32)
def nrm(h, s):
    dx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * s; dy = (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * s; l = 1 / np.sqrt(dx * dx + dy * dy + 1); return np.dstack([-dx * l, -dy * l, l]) * 127.5 + 127.5

# ---- turf
with tempfile.TemporaryDirectory() as t:
    subprocess.check_call(['gcc', '-O3', '-ffast-math', HERE + '/grass.c', '-o', t + '/g', '-lm']); subprocess.check_call([t + '/g', '2048', '150000', t + '/r'])
    g = np.fromfile(t + '/r', np.uint8).reshape(2048, 2048, 6)
save('grass_color', cv2.GaussianBlur(g[:, :, :3].copy(), (3, 3), .55)); n = cv2.GaussianBlur(g[:, :, 3:].copy(), (3, 3), .7); save('grass_normal', n)
save('grass_macro', np.dstack([fnoise(1024, 2, 60, 1.1, 1), fnoise(1024, 20, 300, .8, 2), np.clip((fnoise(1024, 6, 120, 1.0, 3) - .45) * 3, 0, 1)]) * 255)

# ---- jersey knit: 24 x 24 stitches, rg normal, b = shading of the holes
N = 1024; y, x = np.mgrid[0:N, 0:N] / N * 24.0; u = x % 1; v = y % 1
def leg(cx, sl):
    d = u - (cx + sl * (v - .5)); d = (d + .5) % 1 - .5; return np.sqrt(np.clip(1 - (d / .22) ** 2, 0, 1)) * (.72 + .28 * np.sin((v + .25) * 2 * np.pi))
h = np.maximum(leg(.27, .30), leg(.73, -.30)); h += .05 * fnoise(N, 60, 400, .2, 5) * h; h = cv2.GaussianBlur(np.pad(h, 8, 'wrap').astype(np.float32), (0, 0), 1.4)[8:-8, 8:-8]
k = nrm(h, 5.0); k[:, :, 2] = (.45 + .55 * h / h.max()) * 255; save('fabric', k)

# ---- cloth creases: warped ridges that hang from the shoulders and gather at the waist
h = np.zeros((N, N), np.float32); yy, xx = np.mgrid[0:N, 0:N].astype(np.float32)
for i, (lo, hi, am, ax, ay) in enumerate([(2, 7, 1.0, 1.0, 1.9), (4, 11, .35, 1.7, 1.0)]):
    a = fnoise(N, lo, hi, .6, 20 + i, ax, ay); wx = (fnoise(N, 2, 6, 1, 30 + i) - .5) * 160; wy = (fnoise(N, 2, 6, 1, 40 + i) - .5) * 160
    a = cv2.remap(a, (xx + wx) % (N - 1), (yy + wy) % (N - 1), cv2.INTER_LINEAR); r = 1 - np.abs(a - .5) * 5; h += am * np.clip(r, 0, 1) ** 1.6
h = cv2.GaussianBlur(np.pad(h, 32, 'wrap'), (0, 0), 5)[32:-32, 32:-32]; k = nrm(h, 9.0); k[:, :, 2] = np.clip(.55 + .45 * h / h.max(), 0, 1) * 255; save('creases', k)

# ---- skin: pores and fine cells, b = mottling
p = rng.random((9000, 2)) * N; q = np.vstack([p + [a * N, b * N] for a in (-1, 0, 1) for b in (-1, 0, 1)]); d, _ = cKDTree(q).query(np.c_[xx.ravel(), yy.ravel()], 2, workers=-1); e = (d[:, 1] - d[:, 0]).reshape(N, N)
h = np.clip(e / 5, 0, 1) ** .6; pore = np.zeros((N, N), np.float32)
for a in rng.random((2600, 2)) * N: cv2.circle(pore, (int(a[0]), int(a[1])), 2, 1, -1, cv2.LINE_AA)
h = h.astype(np.float32) - .9 * cv2.GaussianBlur(pore, (0, 0), 1.2) + .5 * fnoise(N, 20, 90, .5, 9); k = nrm(cv2.GaussianBlur(h, (0, 0), .9), 1.6); k[:, :, 2] = (.5 * fnoise(N, 4, 60, .9, 11) + .5 * fnoise(N, 60, 380, .3, 12)) * 255; save('skin', k)

# ---- hair tile: combed strands. r = brightness, gb = normal
r = np.full((N, N), .30, np.float32); hh = np.zeros((N, N), np.float32)
for i in range(5200):
    x0, y0 = rng.random(2) * N; L = rng.uniform(260, 620); c = rng.uniform(-.10, .10); w = int(rng.integers(1, 4)); b = .35 + .65 * rng.random() ** 1.5; z = i / 5200; t = np.linspace(0, 1, 14)
    ph = rng.random() * 6; X = x0 + c * L * t + 7 * np.sin(t * 5 + ph); Y = y0 + L * t
    for ox in (-N, 0, N):
        for oy in (-N, 0):
            pts = np.c_[X + ox, Y + oy]
            if pts[:, 0].max() < 0 or pts[:, 0].min() > N or pts[:, 1].max() < 0: continue
            P = np.round(pts * 16).astype(np.int32)[None]; cv2.polylines(r, P, False, float(b), w, cv2.LINE_AA, 4); cv2.polylines(hh, P, False, float(z), w, cv2.LINE_AA, 4)
k = nrm(cv2.GaussianBlur(hh, (0, 0), .8), 1.6); save('hair', np.dstack([r * 255, k[:, :, 0], k[:, :, 1]]))

# ---- head map (cylindrical, 0.25 mm per texel): r = scalp stubble, g = beard hairs, b = brow and lash hairs
gl = json.load(open(PL)); bb = open(os.path.join(os.path.dirname(PL), gl['buffers'][0]['uri']), 'rb').read(); at = gl['meshes'][0]['primitives'][0]['attributes']
def acc(i, c): a = gl['accessors'][i]; b = gl['bufferViews'][a['bufferView']]; return np.frombuffer(bb, np.float32, a['count'] * c, b.get('byteOffset', 0)).reshape(-1, c)
P = acc(at['POSITION'], 3); reg = (acc(at['TEXCOORD_0'], 2)[:, 0] * 16).astype(int); H = P[reg == 6]; F = H[H[:, 2] > .045]; tz = cKDTree(F[:, :2]); W_, H_ = 2048, 1024
def uv(x, y, z): return (np.arctan2(x, z - .02) / (2 * np.pi) + .5) * W_, (1.85 - y) / .35 * H_
def front(x, y): d, i = tz.query([x, y], 4); w = 1 / (d + 1e-4); return float((F[i, 2] * w).sum() / w.sum())
ch = [np.zeros((H_, W_), np.float32) for _ in range(3)]
def stroke(c, pts, w, b): cv2.polylines(c, np.round(np.array(pts) * 16).astype(np.int32)[None], False, float(b), w, cv2.LINE_AA, 4)
for _ in range(60000):                                   # short scalp hairs falling away from the crown
    X, Y = rng.random() * W_, rng.random() * H_; L = rng.uniform(8, 24); a = math.pi / 2 + rng.normal(0, .35); stroke(ch[0], [(X, Y), (X + math.cos(a) * L, Y + math.sin(a) * L)], 1, rng.uniform(.35, 1))
for _ in range(52000):                                   # beard: down and slightly to the chin
    X, Y = rng.random() * W_, rng.uniform(.38, 1) * H_; s = -1 if X > W_ / 2 else 1; L = rng.uniform(5, 15); a = math.pi / 2 - s * .35 + rng.normal(0, .42); c = rng.normal(0, .3)
    stroke(ch[1], [(X, Y), (X + math.cos(a) * L * .5, Y + math.sin(a) * L * .5), (X + math.cos(a + c) * L, Y + math.sin(a + c) * L)], 1, rng.uniform(.4, 1))
for s in (-1, 1):
    for _ in range(620):                                 # brows, hair by hair
        t = rng.random() ** 1.15; ax = .0125 + .0420 * t; yc = 1.7062 + .0042 * math.sin(min(t / .72, 1) * math.pi / 2) - .0085 * max(t - .66, 0) / .34; hw = .0050 * (1 - t * .62) * min(1, .45 + t * 4)
        y0 = yc + rng.uniform(-1, 1) * hw; an = math.radians(68 - 62 * min(t * 1.5, 1)) + rng.normal(0, .16) - (y0 - yc) / hw * .35; L = rng.uniform(.005, .0095); p = []
        for k in range(4): X = ax + math.cos(an - .25 * k) * L * k / 3; Y = y0 + math.sin(an - .25 * k) * L * k / 3; p.append(uv(s * X, Y, front(s * X, Y)))
        stroke(ch[2], p, 2 if rng.random() < .35 else 1, rng.uniform(.6, 1))
save('head', np.dstack([cv2.GaussianBlur(c, (0, 0), .55) for c in ch]) * 255)

# ---- leather grain (ball, boots, gloves)
M = 512; yy, xx = np.mgrid[0:M, 0:M]; p = rng.random((1500, 2)) * M; q = np.vstack([p + [a * M, b * M] for a in (-1, 0, 1) for b in (-1, 0, 1)]); d, _ = cKDTree(q).query(np.c_[xx.ravel(), yy.ravel()], 2, workers=-1); e = np.clip((d[:, 1] - d[:, 0]).reshape(M, M) / 6, 0, 1).astype(np.float32)
k = nrm(cv2.GaussianBlur(e, (0, 0), 1.3), 2.4); k[:, :, 2] = (.6 + .4 * e) * 255; save('leather', k)

# ---- stadium concrete and roof panels
a = .52 + .20 * (fnoise(N, 2, 40, 1, 50) - .5) + .16 * (fnoise(N, 80, 480, .2, 51) - .5); streak = cv2.GaussianBlur(np.pad(np.repeat(fnoise(N, 6, 90, .4, 52)[:1], N, 0), 4, 'wrap'), (0, 0), 1)[4:-4, 4:-4]; a -= .10 * np.clip(streak - .55, 0, 1) * 3 * fnoise(N, 1, 8, 1, 53)
for k in range(4): a[k * 256:k * 256 + 5] *= .55; a[:, k * 256:k * 256 + 4] *= .72; [cv2.circle(a, (k * 256 + 40, j * 256 + 40), 5, float(.33), -1, cv2.LINE_AA) for j in range(4)]
save('concrete', np.dstack([a * .97, a, a * 1.04]) * 255)
a = .62 + .07 * (fnoise(N, 2, 60, .8, 60) - .5); x = np.arange(N) % 64; rib = np.where(x < 8, 1.22, np.where(x < 14, .55, 1.0)); a = a * rib[None]; a[::512] *= .4; a[1::512] *= .5
save('roof', np.dstack([a * .95, a, a * 1.06]) * 255)

# ---- night sky panorama with cloud lit by the city
W2, H2 = 2048, 1024; v = np.linspace(0, 1, H2)[:, None]; n = cv2.resize(fnoise(1024, 1, 200, 1.35, 70, 1, 2.2), (W2, H2)); cl = np.clip((n - .42) * 1.9, 0, 1) ** 1.5; el = np.clip(1 - v / .5, 0, 1)
sky = np.zeros((H2, W2, 3), np.float32); glow = np.exp(-el * 3.2)
for c, (tp, hz, cc) in enumerate(((4, 40, 78), (8, 48, 74), (22, 84, 92))): sky[:, :, c] = tp + (hz - tp) * glow + cl * cc * (.12 + .45 * glow)
for _ in range(1500): X, Y = rng.integers(0, W2), int(rng.random() * H2 * .42); sky[Y, X] += (1 - cl[Y, X]) * rng.uniform(40, 190)
save('sky', sky + rng.normal(0, .7, sky.shape))

# ---- floodlight flare: core, glow and thin rays
yy, xx = np.mgrid[-1:1:512j, -1:1:512j]; r = np.hypot(xx, yy); th = np.arctan2(yy, xx); a = np.exp(-r * 16) * 1.4 + .20 * np.exp(-r * 5) + .55 * np.exp(-r * 6) * (np.abs(np.cos(th * 3)) ** 60 + .5 * np.abs(np.sin(th * 4 + .4)) ** 90); a *= np.clip((1 - r) * 3, 0, 1); a = np.clip(a, 0, 1)
save('flare', np.dstack([np.full_like(a, 255), np.full_like(a, 250), np.full_like(a, 236), a * 255]))
