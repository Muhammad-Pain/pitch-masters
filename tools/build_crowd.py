#!/usr/bin/env python3
"""Draws the 64-spectator atlas (R shirt, G skin, B hair/trousers shade, A coverage). usage: build_crowd.py out.png"""
import sys, math, random
from PIL import Image, ImageChops, ImageDraw, ImageFilter
CW, CH, Z = 128, 192, 8  # cell in texels; the figure is drawn on a 64 x 96 grid
random.seed(4); at = Image.new('RGBA', (CW * 16, CH * 4))
for i in range(64):
    L = {k: Image.new('L', (64 * Z, 96 * Z), 0) for k in 'rgb'}; D = {k: ImageDraw.Draw(v) for k, v in L.items()}
    cx = 32 + random.uniform(-2, 2); up = i % 4; w = random.uniform(11.5, 14); hy = 30 + random.uniform(-3, 3); s = lambda *p: [q * Z for q in p]
    def put(ch, fn):
        for k in 'rgb': fn(D[k], 255 if k == ch else 0)
    def limb(ch, pts, wd):
        def f(d, v):
            d.line([(x * Z, y * Z) for x, y in pts], fill=v, width=int(wd * Z), joint='curve')
            for x, y in pts: d.ellipse(s(x - wd / 2, y - wd / 2, x + wd / 2, y + wd / 2), fill=v)
        put(ch, f)
    put('b', lambda d, v: d.rounded_rectangle(s(cx - w * .85, 72, cx + w * .85, 100), 4 * Z, fill=v))
    put('r', lambda d, v: d.rounded_rectangle(s(cx - w, hy + 13, cx + w, 82), 7 * Z, fill=v))
    sh = hy + 18
    for sd in (-1, 1):
        a = cx + sd * (w - 2)
        if up == 1 or (up == 2 and sd == 1): e, h = (a + sd * 6, sh - 8), (a + sd * random.uniform(1, 6), sh - 27)
        elif up == 3: e, h = (a + sd * 3, sh + 14), (cx + sd * 3, sh + 6)
        else: e, h = (a + sd * 3, sh + 15), (a - sd * 2, sh + 29)
        limb('r', [(a, sh), ((a + e[0]) / 2, (sh + e[1]) / 2)], 7.5); limb('g', [((a + e[0]) / 2, (sh + e[1]) / 2), e, h], 5)
    limb('g', [(cx, hy + 6), (cx, hy + 14)], 7)
    put('b', lambda d, v: d.ellipse(s(cx - 8.3, hy - 11, cx + 8.3, hy + 8), fill=v)); put('g', lambda d, v: d.ellipse(s(cx - 7, hy - 6, cx + 7, hy + 10), fill=v))
    if i % 5 == 2: put('r', lambda d, v: d.pieslice(s(cx - 8.6, hy - 12, cx + 8.6, hy + 6), 180, 360, fill=v))
    if i % 3 == 0: limb('r', [(cx - 7, hy + 14), (cx, hy + 17), (cx + 7, hy + 14)], 4.5)
    # face, folds, hands and phones
    for sd in (-1, 1): D['g'].ellipse(s(cx + sd * 2.8 - 1, hy + 1, cx + sd * 2.8 + 1, hy + 2.6), fill=60)
    D['g'].line(s(cx - 2, hy + 6, cx + 2, hy + 6), fill=120, width=Z // 2)
    if i % 7 == 3: D['b'].chord(s(cx - 6, hy + 2, cx + 6, hy + 11), 10, 170, fill=235)
    for _ in range(9):
        X, Y = cx + random.uniform(-w, w) * .8, random.uniform(hy + 18, 80); D['r'].line(s(X, Y, X + random.uniform(-3, 3), Y + random.uniform(5, 14)), fill=random.choice((170, 200)), width=Z)
    D['r'].line(s(cx, hy + 15, cx, 82), fill=190, width=Z // 2)
    L['r'] = ImageChops.multiply(L['r'].filter(ImageFilter.GaussianBlur(Z * .5)), L['r'].point(lambda v: 255 if v else 0))
    ch = [L[k] for k in 'rgb']; al = Image.new('L', ch[0].size); 
    from PIL import ImageChops
    for c in ch: al = ImageChops.lighter(al, c)
    # side shading
    g = Image.linear_gradient('L').rotate(90).resize(al.size).point(lambda v: 130 + v * 125 // 255)
    ch = [ImageChops.multiply(c, g) for c in ch]
    at.paste(Image.merge('RGBA', ch + [al]).resize((CW, CH), Image.LANCZOS), ((i % 16) * CW, (i // 16) * CH))
at.save(sys.argv[1])
