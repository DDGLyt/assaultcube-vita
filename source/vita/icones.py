import os
import re
import struct
import sys
import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

root, out, fonts = sys.argv[1:4]
K = 4
RED, BLUE = ((236, 52, 30), (92, 8, 6)), ((40, 74, 244), (8, 24, 92))
rng = np.random.default_rng(7)


def noise(w, h, beta, lo=0):
    r = np.hypot((np.fft.fftfreq(w) * w)[None], (np.fft.fftfreq(h) * h)[:, None])
    a = np.where(r > lo, 1 / np.maximum(r, 1) ** beta, 0)
    a[0, 0] = 0
    n = np.fft.ifft2(np.fft.fft2(rng.standard_normal((h, w))) * a).real
    return n / n.std()


def step(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def font(size, name='DejaVuSans-Bold.ttf'):
    return ImageFont.truetype(os.path.join(fonts, name), size)


def new(w, h, c=(0, 0, 0, 0)):
    im = Image.new('RGBA', (w * K, h * K), c)
    return im, ImageDraw.Draw(im)


def save(im, name, mode='RGBA', scale=K):
    im = im.resize((im.width // scale, im.height // scale), Image.LANCZOS).convert(mode)
    p = os.path.join(out, 'misc', name)
    os.makedirs(os.path.dirname(p), exist_ok=True)
    im.save(p, **({'quality': 92} if p.endswith('jpg') else {'optimize': True}))


def arr(a, name, mode='RGB'):
    save(Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)), name, mode, 1)


def sc(p, x=0, y=0, k=1.0):
    return [((x + a * k) * K, (y + b * k) * K) for a, b in p]


def metal(mask, lo=60, hi=190):
    w, h = mask.size
    m = np.asarray(mask.filter(ImageFilter.GaussianBlur(K * .7)), float) / 255
    g = (np.roll(m, -K, 0) - np.roll(m, K, 0)) + (np.roll(m, -K, 1) - np.roll(m, K, 1)) * .7
    y = np.linspace(1, 0, h)[:, None]
    a = lo + (hi - lo) * (.35 + .3 * y) + g * 75 + noise(w, h, .7, 8) * 5
    im = Image.fromarray(np.clip(np.stack([a, a, a * 1.02], -1), 0, 255).astype(np.uint8)).convert('RGBA')
    im.putalpha(mask)
    return im


def plate(im, x, y, w, h, lo=34, hi=8, edge=(128, 130, 132)):
    d = ImageDraw.Draw(im)
    b = [x * K, y * K, (x + w) * K - 1, (y + h) * K - 1]
    d.rectangle(b, fill=(0, 0, 0, 255))
    q = K
    d.rectangle([b[0] + q, b[1] + q, b[2] - q, b[3] - q], fill=tuple(c // 2 for c in edge) + (255,))
    d.rectangle([b[0] + q, b[1] + q, b[2] - 2 * q, b[3] - 2 * q], fill=edge + (255,))
    d.rectangle([b[0] + 3 * q, b[1] + 3 * q, b[2] - 3 * q, b[3] - 3 * q], fill=(0, 0, 0, 255))
    y0, y1 = b[1] + 4 * q, b[3] - 4 * q
    for j in range(y0, y1 + 1):
        v = int(lo + (hi - lo) * (j - y0) / max(1, y1 - y0))
        d.line([b[0] + 4 * q, j, b[2] - 4 * q, j], fill=(v, v, v + 2, 255))


def label(im, x, y, text, size, anchor='rs', fill=(255, 255, 255), stroke=1.0):
    ImageDraw.Draw(im).text((x * K, y * K), text, font=font(int(size * K)), anchor=anchor, fill=fill, stroke_width=int(stroke * K), stroke_fill=(0, 0, 0))


def shape(im, polys, x, y, k=1.0, cut=()):
    m = Image.new('L', im.size, 0)
    d = ImageDraw.Draw(m)
    for p in polys:
        d.polygon(sc(p, x, y, k), fill=255)
    for p in cut:
        d.polygon(sc(p, x, y, k), fill=0)
    im.alpha_composite(metal(m))
    return m


def md2(name):
    d = open(os.path.join(root, 'packages', 'models', 'weapons', name, 'world', 'tris.md2'), 'rb').read()
    h = struct.unpack('<17i', d[:68])
    s = np.array(struct.unpack('<6f', d[h[14]:h[14] + 24]))
    v = np.array([struct.unpack('4B', d[h[14] + 40 + i * 4:h[14] + 44 + i * 4])[:3] for i in range(h[6])]) * s[:3] + s[3:]
    t = np.array([struct.unpack('<6H', d[h[13] + i * 12:h[13] + i * 12 + 12])[:3] for i in range(h[8])])
    return v, t


def weapon(im, name, x, y, w, h, turn=0.0):
    v, t = md2(name)
    p = v[:, [0, 2]] * (1, -1)
    a = np.radians(turn)
    p = p @ np.array([[np.cos(a), np.sin(a)], [-np.sin(a), np.cos(a)]])
    lo, hi = p.min(0), p.max(0)
    k = min(w / (hi[0] - lo[0]), h / (hi[1] - lo[1]))
    p = (p - (lo + hi) / 2) * k + (x + w / 2, y + h / 2)
    n = np.cross(v[t[:, 1]] - v[t[:, 0]], v[t[:, 2]] - v[t[:, 0]])
    n = n / np.maximum(np.linalg.norm(n, axis=1), 1e-9)[:, None]
    n *= np.where(n[:, 1:2] == 0, 1, -np.sign(n[:, 1:2]))
    lit = np.clip(np.abs(n[:, 1]) * .42 + n[:, 2] * .45 + .2, .08, 1)
    layer = Image.new('RGBA', im.size, (0, 0, 0, 0))
    d = ImageDraw.Draw(layer)
    for i in np.argsort(-v[t][:, :, 1].mean(1)):
        c = int(50 + 175 * lit[i])
        d.polygon([tuple(q * K) for q in p[t[i]]], fill=(c, c, c, 255))
    e = layer.getchannel('A').filter(ImageFilter.MaxFilter(2 * (K // 2) + 1))
    im.paste((0, 0, 0, 255), (0, 0), e)
    im.alpha_composite(layer)


VEST = [(-15, -20), (-8, -22), (-5, -15), (5, -15), (8, -22), (15, -20), (17, -9), (12, -2), (13, 20), (-13, 20), (-12, -2), (-17, -9)]
CROSS = [(-7, -20), (7, -20), (7, -7), (20, -7), (20, 7), (7, 7), (7, 20), (-7, 20), (-7, 7), (-20, 7), (-20, -7), (-7, -7)]
SHIELD = [(-10, -11), (0, -14), (10, -11), (10, 0), (7, 8), (0, 14), (-7, 8), (-10, 0)]
STAR = [(np.sin(i * np.pi / 5) * (14 if i % 2 == 0 else 5.8), -np.cos(i * np.pi / 5) * (14 if i % 2 == 0 else 5.8) + 1) for i in range(10)]
BANNER = [(-11, -17), (14, -13), (8, -6), (14, 1), (-11, 5)]
POLE = [(-14, -20), (-11, -20), (-11, 21), (-14, 21)]


def items():
    im, d = new(256, 256, (0, 0, 0, 255))
    names = [('knife', 'DR-88'), ('pistol', 'MK-77'), ('carbine', 'TMP-M&A'), ('shotgun', 'V-19'), ('subgun', 'A-ARD/10'), ('sniper', 'AD-81'), ('assault', 'MTP-57'), ('grenade', '')]
    for i, (n, t) in enumerate(names):
        x, y = i % 4 * 64, i // 4 * 64
        plate(im, x + 1, y + 1, 62, 62)
        if n == 'grenade':
            weapon(im, n, x + 16, y + 8, 32, 48)
        elif n == 'knife':
            weapon(im, n, x + 8, y + 7, 46, 44, 40)
        else:
            weapon(im, n, x + 6, y + 9, 52, 32)
        if t:
            label(im, x + 59, y + 57, t, 12.5 if len(t) < 7 else 10.5)
    for i in range(4):
        x, y = i * 64, 128
        plate(im, x + 1, y + 1, 62, 62)
        shape(im, [VEST], x + 32, y + 29)
        for j in range(i + 1):
            shape(im, [SHIELD], x + 53 - j * 14.5, y + 48, .62)
    plate(im, 129, 193, 62, 62)
    shape(im, [CROSS], 160, 224)
    plate(im, 193, 193, 62, 62)
    shape(im, [VEST], 224, 225)
    save(im, 'items.png', 'RGB')


def tinted(im, polys, x, y, k, c, outline=1.2):
    d = ImageDraw.Draw(im)
    for p in polys:
        q = sc(p, x, y, k)
        d.line(q + q[:2], fill=(0, 0, 0, 255), width=int(outline * 2 * K), joint='curve')
    for p in polys:
        d.polygon(sc(p, x, y, k), fill=c + (255,))


def panelc(im, x, y, w, c, dark, b):
    d = ImageDraw.Draw(im)
    q = [(x + 1) * K, (y + 1) * K, (x + w - 1) * K - 1, (y + w - 1) * K - 1]
    d.rectangle(q, fill=c + (255,))
    d.rectangle([q[0] + b * K, q[1] + b * K, q[2] - b * K, q[3] - b * K], fill=(0, 0, 0, 255))
    b += 1
    d.rectangle([q[0] + b * K, q[1] + b * K, q[2] - b * K, q[3] - b * K], fill=dark + (255,))


def light(c, k=.35):
    return tuple(int(v + (255 - v) * k) for v in c)


def flags(name, kind):
    im, d = new(256, 256, (0, 0, 0, 255))
    for t, (c, dark) in enumerate((RED, BLUE)):
        cloth = (236, 204, 34) if kind == 'ktf' else c
        mark = (0, 0, 0)

        def flag(x, y, k):
            tinted(im, [POLE, BANNER], x, y, k, cloth)
            if kind == 'htf':
                e = ImageDraw.Draw(im)
                e.ellipse(sc([(-6, -11), (4, -1)], x, y, k)[0] + sc([(4, -1)], x, y, k)[0], outline=mark + (255,), width=int(1.3 * k * K))
                e.line(sc([(-1, -13), (-1, 1)], x, y, k), fill=mark + (255,), width=int(1.1 * k * K))
                e.line(sc([(-8, -6), (6, -6)], x, y, k), fill=mark + (255,), width=int(1.1 * k * K))
            if kind == 'ktf':
                tinted(im, [[(-4, -12), (3, -11), (3, -9), (1, -9), (1, -3), (3, -3), (3, -1), (-4, -1), (-4, -3), (-2, -3), (-2, -9), (-4, -9)]], x, y, k, mark, 0)

        def runner(x, y, k):
            tinted(im, [[(-12, -4), (2, -4), (2, -11), (14, 0), (2, 11), (2, 4), (-12, 4)]], x, y, k, light(c, .45))
        panelc(im, t * 64, 0, 64, c, dark, 3)
        flag(t * 64 + 32, 32, .92)
        panelc(im, 128 + t * 64, 0, 64, c, dark, 3)
        e = ImageDraw.Draw(im)
        e.line(sc([(-12, -18), (-12, 19)], 160 + t * 64, 32, .92), fill=tuple(v // 3 for v in c) + (255,), width=int(2.5 * K))
        panelc(im, t * 64, 64, 64, c, dark, 3)
        runner(t * 64 + 32, 96, 1.35)
        panelc(im, t * 128, 128, 128, c, dark, 7)
        flag(t * 128 + 58, 194, 2.1)
        runner(t * 128 + 86, 214, 1.9)
    save(im, name, 'RGB')


def emblem(im, x, y, w, team):
    c, dark = (RED, BLUE)[team]
    panelc(im, x, y, w, c, dark, 2)
    tinted(im, [STAR if team == 0 else SHIELD], x + w / 2, y + w / 2, w / 44, light(c, .3), .8)


def tag(im, x, y, w, h, text, size):
    d = ImageDraw.Draw(im)
    for i, c in enumerate(((0, 0, 0), (150, 152, 154), (74, 76, 78))):
        d.rounded_rectangle([(x + i) * K, (y + i) * K, (x + w - i) * K, (y + h - i) * K], (5 - i) * K, fill=c + (255,))
    label(im, x + w / 2, y + h / 2, text, size, 'mm', stroke=.8)


def teams():
    im, d = new(128, 64)
    for t, n in enumerate(('CLA', 'RVSF')):
        d.rounded_rectangle([(t * 64 + 23) * K, 21 * K, (t * 64 + 62) * K, 60 * K], 3 * K, fill=(120, 122, 124, 255))
        emblem(im, t * 64 + 24, 22, 37, t)
        tag(im, t * 64 + 1, 2, 36, 25, n, 10.5)
    save(im, 'teamicons.png')


def symbols():
    im, d = new(256, 256)
    for r, c in enumerate(((255, 0, 0), (28, 28, 255), (52, 255, 0))):
        y = r * 64 + 32
        tinted(im, [[(0, -17), (12, 17), (-12, 17)]], 32, y, 1, c)
        q = [(-19, -13), (-13, -19), (0, -6), (13, -19), (19, -13), (6, 0), (19, 13), (13, 19), (0, 6), (-13, 19), (-19, 13), (-6, 0)]
        tinted(im, [q], 96, y, 1, c)
        tinted(im, [[(0, -23), (17, 22), (-17, 22)]], 160, y, 1, c)
        f = (255, 255, 40) if r == 2 else c
        tinted(im, [[(-26, -30), (-22, -30), (-22, 28), (-26, 28)], [(-22, -29), (8, -29), (8, -9), (-22, -9)]], 226, y, 1, f)
    for i, c in enumerate(((255, 0, 0), (0, 0, 255), (255, 255, 40))):
        d.ellipse([(i * 64 + 13) * K, 205 * K, (i * 64 + 51) * K, 243 * K], fill=c + (255,), outline=(0, 0, 0, 255), width=K)
    save(im, 'radaricons.png')


def votes():
    im, d = new(128, 128, (0, 0, 0, 255))
    d.rectangle([64 * K, 0, 128 * K, 64 * K], fill=(255, 255, 255, 255))
    for x, y in ((0, 0), (0, 64), (64, 64)):
        plate(im, x + 1, y + 1, 62, 62)
    label(im, 32, 52, '?', 52, 'ms', (170, 170, 172))
    tinted(im, [[(-19, 0), (-12, -7), (-5, 0), (13, -18), (20, -11), (-5, 14)]], 32, 88, 1, (120, 220, 90))
    tinted(im, [[(-17, -11), (-11, -17), (0, -6), (11, -17), (17, -11), (6, 0), (17, 11), (11, 17), (0, 6), (-11, 17), (-17, 11), (-6, 0)]], 96, 88, .85, (228, 70, 56))
    label(im, 32, 121, 'Passed', 12, 'ms')
    label(im, 96, 121, 'Failed', 12, 'ms')
    save(im, 'voteicons.png', 'RGB')


def ring(im, cx, cy, r, w, lo=70, hi=205):
    y, x = np.mgrid[0:im.height, 0:im.width] / K + .5 / K
    d = np.hypot(x - cx, y - cy)
    a = np.clip(.5 - (np.abs(d - r) - w / 2) * 1.2, 0, 1)
    s = (d - r) / (w / 2)
    v = lo + (hi - lo) * np.clip(.55 - s * .35 * (y - cy) / r - .35 * s ** 2 + .2 * np.sin(np.arctan2(y - cy, x - cx) * 3 + .6), 0, 1)
    o = np.stack([v, v, v * 1.01, a * 255], -1)
    im.alpha_composite(Image.fromarray(np.clip(o, 0, 255).astype(np.uint8)))


def compass():
    im, d = new(256, 256)
    ring(im, 128, 128, 109, 15)
    for a in range(4):
        q = [(0, -126), (9, -108), (-9, -108)]
        c, s = round(np.cos(a * np.pi / 2)), round(np.sin(a * np.pi / 2))
        tinted(im, [[(x * c - y * s, x * s + y * c) for x, y in q]], 128, 128, 1, (150, 152, 154), .7)
    save(im, 'compass-base.png')
    im = Image.new('RGBA', (1024, 1024), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    for i in range(72):
        if i % 18 in (0, 1, 17):
            continue
        a = i * np.pi / 36
        r = 414 if i % 6 == 0 else 430
        for c, w in (((0, 0, 0, 255), 12), ((226, 214, 120, 255), 6)):
            d.line([512 + np.sin(a) * r, 512 - np.cos(a) * r, 512 + np.sin(a) * 460, 512 - np.cos(a) * 460], fill=c, width=w)
    for i, n in enumerate('NESW'):
        g = Image.new('RGBA', (1024, 1024), (0, 0, 0, 0))
        ImageDraw.Draw(g).text((512, 74), n, font=font(100 if i == 0 else 80), anchor='mm', fill=(255, 240, 130) if i == 0 else (226, 214, 120), stroke_width=7, stroke_fill=(0, 0, 0))
        im.alpha_composite(g.rotate(-90 * i, Image.BICUBIC))
    save(im, 'compass-rose.png', scale=2)


def overlays():
    im, d = new(256, 256)
    for t, n in enumerate(('CLA', 'RVSF')):
        x = t * 128
        ring(im, x + 62, 62, 56, 8)
        d.rounded_rectangle([(x + 87) * K, 1 * K, (x + 124) * K, 38 * K], 3 * K, fill=(120, 122, 124, 255))
        emblem(im, x + 88, 2, 35, t)
        tag(im, x + 1, 96, 34, 24, n, 10)
    ring(im, 62, 190, 56, 8)
    save(im, 'radaroverlays.png')
    im, d = new(64, 32)
    emblem(im, 0, 0, 32, 1)
    emblem(im, 32, 0, 32, 0)
    save(im, 'markers.png')


def digits():
    pos = re.findall(r'^fontchar (\d+)\s+64\s+(\d+)', open(os.path.join(root, 'config', 'font.cfg')).read().split('font huddigits')[1].split('font serverquality')[0], re.M)
    im, d = new(500, 64)
    f = font(56 * K)
    for ch, (x, w) in zip('/0123456789', pos):
        x, w = int(x), int(w)
        g = Image.new('L', (w * K, 64 * K), 0)
        t = Image.new('L', (400, 400), 0)
        ImageDraw.Draw(t).text((100, 60), ch, font=f, fill=255)
        t = t.crop(t.getbbox())
        t = t.resize(((w - 10) * K, 46 * K), Image.LANCZOS)
        g.paste(t, (5 * K, 9 * K))
        edge = g.filter(ImageFilter.GaussianBlur(3)).filter(ImageFilter.MaxFilter(2 * int(2.6 * K) + 1)).point(lambda v: 255 if v > 60 else 0)
        ink = np.asarray(g, float)
        if ch != '/':
            c = np.abs(np.arange(w * K) - w * K / 2) < 1.5 * K
            ink = ink * ~c[None]
        ink = ink * (1 - step(1.5, 2.1, noise(w * K, 64 * K, 1.0, 5)) * .9)
        q = Image.merge('RGBA', [Image.fromarray(ink.astype(np.uint8))] * 3 + [edge])
        im.alpha_composite(q, (x * K, 0))
    save(im, 'huddigits.png')


def letters():
    cfg = open(os.path.join(root, 'config', 'font_default.cfg')).read()
    im, d = new(512, 512)
    f = font(int(48.5 * K))
    for n, (x, y, w, h) in enumerate(re.findall(r'^fontchar\s+(\d+)\s+(-?\d+)\s+(\d+)\s+(\d+)', cfg, re.M)):
        x, w = int(x), int(w)
        row = round(int(y) / 64) * 64
        ch = chr(33 + n)
        b = f.getbbox(ch, anchor='ls')
        d.text((x * K + (w * K - (b[2] - b[0])) / 2 - b[0], (row + 46) * K), ch, font=f, anchor='ls', fill=(255, 255, 255), stroke_width=3 * K, stroke_fill=(0, 0, 0))
    a = np.asarray(im.resize((512, 512), Image.LANCZOS))
    Image.merge('LA', [Image.fromarray(a[..., 0]), Image.fromarray(a[..., 3])]).save(os.path.join(out, 'misc', 'chars_default.png'), optimize=True)


def bars():
    im, d = new(384, 64)

    def box(x, y, w, c, b=1.5):
        d.rectangle([(x + 1) * K, (y + 1) * K, (x + w - 1) * K - 1, (y + w - 1) * K - 1], fill=(130, 130, 130, 255))
        d.rectangle([(x + 1 + b * 2) * K, (y + 1 + b * 2) * K, (x + w - 1 - b * 2) * K, (y + w - 1 - b * 2) * K], fill=c + (255,))
    k, r, g = (0, 0, 0), (255, 0, 0), (0, 255, 0)
    for i, (a, b) in enumerate(((k, k), (r, k), (k, g), (r, g))):
        box(i * 32, 0, 32, a)
        box(i * 32, 32, 32, b)
    for i, c in enumerate((k, g, (255, 255, 0), r)):
        box(128 + i * 64, 0, 64, c, 2)
    save(im, 'bargraphs.png')
    im, d = new(288, 64)
    y = (255, 255, 0)
    for i, c in enumerate((((130, 130, 130),) * 3, (r,) * 3, (y, r, r), (y,) * 3, (g, g, y), (g,) * 3)):
        for j in range(3):
            d.rectangle([(i * 48 + 2) * K, (j * 21 + 2) * K, (i * 48 + 42) * K, (j * 21 + 17) * K], fill=c[j] + (255,), outline=(0, 0, 0, 255), width=2 * K)
    save(im, 'serverquality.png')


def medals():
    im, d = new(256, 256, (255, 255, 255, 255))
    gem = [(-14, -18), (14, -18), (22, -7), (0, 18), (-22, -7)]
    star = [(a * 1.45, b * 1.45) for a, b in STAR]
    for r, c in enumerate(((255, 255, 0), (0, 255, 255), (255, 0, 0), (0, 255, 0))):
        for i, p in enumerate((gem, star, [(0, -22), (15, 0), (0, 22), (-15, 0)], [(np.cos(a) * 16, np.sin(a) * 16) for a in np.linspace(0, 6.1, 32)])):
            d.rectangle([i * 64 * K, r * 64 * K, (i * 64 + 64) * K, (r * 64 + 64) * K], outline=(0, 0, 0, 255), width=K)
            tinted(im, [p], i * 64 + 32, r * 64 + 32, 1, c, .8)
    save(im, 'nice_medals.png')


def small():
    im, d = new(32, 32)
    d.rounded_rectangle([12.5 * K, 2 * K, 19.5 * K, 20 * K], 2 * K, fill=(255, 255, 255, 255), outline=(0, 0, 0, 255), width=int(1.5 * K))
    d.rounded_rectangle([12.5 * K, 22 * K, 19.5 * K, 29 * K], 2 * K, fill=(255, 255, 255, 255), outline=(0, 0, 0, 255), width=int(1.5 * K))
    save(im, 'com.png')
    im, d = new(32, 30)
    t = np.linspace(0, 2 * np.pi, 60)
    p = np.stack([16 * np.sin(t) ** 3, -(13 * np.cos(t) - 5 * np.cos(2 * t) - 2 * np.cos(3 * t) - np.cos(4 * t))], 1) * .85
    tinted(im, [p.tolist()], 16, 13.5, 1, (224, 16, 16), .8)
    save(im, 'heart.png')
    im, d = new(32, 32)
    d.rounded_rectangle([1 * K, 1 * K, 31 * K, 31 * K], 7 * K, fill=(150, 16, 14, 255))
    for p, c in (([(16, 5), (26, 11), (16, 17), (6, 11)], 255), ([(6, 11), (16, 17), (16, 28), (6, 22)], 205), ([(26, 11), (16, 17), (16, 28), (26, 22)], 160)):
        d.polygon(sc(p), fill=(c, c, c, 255))
    save(im, 'icon.png')
    im, d = new(34, 34)
    d.rounded_rectangle([1 * K, 6 * K, 33 * K, 28 * K], 4 * K, fill=(34, 92, 214, 255), outline=(255, 255, 255, 255), width=int(1.6 * K))
    d.polygon(sc([(12, 11), (23, 17), (12, 23)]), fill=(255, 255, 255, 255))
    save(im, 'igraph/1.png')
    im, d = new(32, 32)
    for i in range(3):
        d.ellipse([(3 + i * 10) * K, 13 * K, (9 + i * 10) * K, 19 * K], fill=(255, 255, 255, 255), outline=(0, 0, 0, 255), width=K)
    save(im, 'igraph/3.png')
    for n, on in ((8, 0), (9, 1)):
        im, d = new(32, 32)
        d.ellipse([1 * K, 1 * K, 31 * K, 31 * K], fill=(0, 0, 0, 255), outline=(0, 0, 0, 255))
        d.ellipse([2 * K, 2 * K, 30 * K, 30 * K], fill=(0, 0, 0, 255), outline=(255, 255, 255, 255), width=2 * K)
        if on:
            d.ellipse([9 * K, 9 * K, 23 * K, 23 * K], fill=(255, 255, 255, 255))
        save(im, 'igraph/%d.png' % n)


def polar(n):
    y, x = (np.mgrid[0:n, 0:n] + .5) / n * 2 - 1
    return x, y, np.hypot(x, y), np.arctan2(y, x)


def around(t, r, beta, scale, seed):
    q = noise(512, 512, beta, 2)
    return q[((r * scale * 512) % 512).astype(int), ((t / (2 * np.pi) + .5) * 511).astype(int)]


def effects():
    x, y, r, t = polar(64)
    a = np.exp(-(r / .42) ** 2) * (1 + noise(64, 64, 1.0, 3) * .28) * step(1, .75, r)
    a = np.clip(a * 1.35, 0, 1) * 255
    arr(np.stack([a] * 3, -1), 'base.png')
    x, y, r, t = polar(32)
    a = np.exp(-(r / .5) ** 2) * (1 + noise(32, 32, 1.4, 1) * .3) * step(1, .7, r) * 52
    arr(np.stack([a] * 3, -1), 'smoke.png')
    o = np.zeros((256, 256))
    x, y, r, t = polar(128)
    for i in range(4):
        n = noise(128, 128, 1.5, 2) + noise(128, 128, .9, 8) * .5
        a = step(.35, 1.1, n * .75 + 1.5 - r * 2.4) * (.55 + .45 * step(-1, 1.5, noise(128, 128, 1.2, 4)))
        for _ in range(34):
            q, k = rng.uniform(0, 2 * np.pi), rng.uniform(.35, .85)
            a = np.maximum(a, step(1.3, .7, np.hypot(x - np.cos(q) * k, y - np.sin(q) * k) / rng.uniform(.015, .06)) * .8)
        o[i // 2 * 128:i // 2 * 128 + 128, i % 2 * 128:i % 2 * 128 + 128] = a * step(1, .88, r)
    arr(np.stack([o * 255] * 3, -1), 'blood.png')
    x, y, r, t = polar(256)
    rays = around(t, r, .8, .12, 0)
    a = np.clip(1.25 * np.exp(-(r / (.36 + .13 * rays)) ** 2) + noise(256, 256, 1.2, 5) * .07 * np.exp(-r * 2), 0, 1) * step(1, .8, r)
    v = 14 + 12 * np.clip(noise(256, 256, 1.0, 6), 0, 2)
    arr(np.stack([v, v, v, a * 235], -1), 'scorch.png', 'RGBA')
    e = np.maximum(np.abs(x), np.abs(y)) * .6 + r * .5
    a = step(.55, 1.12, e + noise(256, 256, 1.6, 1) * .07 + noise(256, 256, 1.0, 8) * .025)
    arr(np.stack([70 + 30 * a, 14 * a, 14 * a, a * 250], -1), 'damage.png', 'RGBA')
    x, y, r, t = polar(128)
    n = 1 + around(t, r, 1.0, .1, 0) * .22
    a = np.exp(-(r / .2) ** 2) * 1.2 + np.exp(-(np.abs(x) / (.055 * (1.05 - np.abs(y)))) ** 1.4) * step(1, .1, np.abs(y)) + np.exp(-(np.abs(y) / (.055 * (1.05 - np.abs(x)))) ** 1.4) * step(1, .1, np.abs(x)) + np.exp(-(r / (.33 * n)) ** 2) * .5
    a = a[..., None] * step(1, .85, r)[..., None]
    arr(255 * (1 - np.exp(-a * np.array((2.1, 1.35, .62)))), 'muzzleflash.jpg')
    n = noise(256, 256, 1.2, 2) * .1 + noise(256, 256, .5, 10) * .09
    im = Image.fromarray(np.clip((1 + n)[..., None] * np.array((64, 62, 58)), 0, 255).astype(np.uint8)).convert('RGBA')
    g = Image.new('RGBA', im.size, (0, 0, 0, 0))
    e = ImageDraw.Draw(g)
    for i in range(3):
        e.text((128, 48 + i * 80), 'NO TEXTURE', font=font(30), anchor='mm', fill=(0, 0, 0, 110))
    im.alpha_composite(g.rotate(30, Image.BICUBIC))
    save(im, 'notexture.jpg', 'RGB', 1)


def model(name, parts, skin, cfg):
    p = os.path.join(out, 'models', 'mapmodels', 'jcdpc', name)
    os.makedirs(p, exist_ok=True)
    v, cmds, tris, st = [], b'', [], []
    for quad, uv, mid in parts:
        n = np.cross(np.subtract(quad[1], quad[0]), np.subtract(quad[2], quad[0]))
        flip = np.dot(n, np.mean(quad, 0) - mid) > 0
        q, u = (quad[::-1], uv[::-1]) if flip else (quad, uv)
        b = len(v)
        v += [tuple(a) for a in q]
        st += [(int(a * 255), int(c * 255)) for a, c in u]
        cmds += struct.pack('<i', -len(q)) + b''.join(struct.pack('<ffi', a, c, b + i) for i, (a, c) in enumerate(u))
        tris += [(b, b + i, b + i + 1) * 2 for i in range(1, len(q) - 1)]
    cmds += struct.pack('<i', 0)
    v = np.array(v, float)
    lo, s = v.min(0), np.maximum(np.ptp(v, 0), .001) / 255
    frame = struct.pack('<6f16s', *s, *lo, b'frame') + b''.join(struct.pack('4B', *np.round((a - lo) / s).astype(int), 5) for a in v)
    o = [68]
    for n in (0, len(st) * 4, len(tris) * 12, len(frame), len(cmds)):
        o.append(o[-1] + n)
    head = struct.pack('<17i', 844121161, 8, 256, 256, len(frame), 0, len(v), len(st), len(tris), len(cmds) // 4, 1, o[0], o[1], o[2], o[3], o[4], o[5])
    with open(os.path.join(p, 'tris.md2'), 'wb') as f:
        f.write(head + b''.join(struct.pack('<2h', *a) for a in st) + b''.join(struct.pack('<6H', *a) for a in tris) + frame + cmds)
    skin.convert('RGB').save(os.path.join(p, 'skin.jpg'), quality=90)
    with open(os.path.join(p, 'md2.cfg'), 'w', newline='\n') as f:
        f.write(cfg)


def box(a, b, uv, face=None, lean=0.0):
    c = [(x, y + (lean if z else 0), (a[2], b[2])[z]) for z in (0, 1) for y in (a[1], b[1]) for x in (a[0], b[0])]
    mid = np.mean(c, 0)
    r = []
    for i, f in enumerate(((0, 1, 5, 4), (2, 3, 7, 6), (0, 2, 6, 4), (1, 3, 7, 5), (0, 1, 3, 2), (4, 5, 7, 6))):
        u = (face or {}).get(i, uv)
        r.append(([c[k] for k in f], [(u[0], u[3]), (u[2], u[3]), (u[2], u[1]), (u[0], u[1])], mid))
    return r


def lathe(prof, n, uv):
    r = []
    for (r0, z0, v0), (r1, z1, v1) in zip(prof, prof[1:]):
        for i in range(n):
            a, b = 2 * np.pi * i / n, 2 * np.pi * (i + 1) / n
            q = [(np.cos(a) * r0, np.sin(a) * r0, z0), (np.cos(b) * r0, np.sin(b) * r0, z0), (np.cos(b) * r1, np.sin(b) * r1, z1), (np.cos(a) * r1, np.sin(a) * r1, z1)]
            u = [(uv[0] + (uv[2] - uv[0]) * (i + d) / n, uv[1] + (uv[3] - uv[1]) * w) for d, w in ((0, v0), (1, v0), (1, v1), (0, v1))]
            if r0 < .01:
                q, u = [q[0], q[2], q[3]], [u[0], u[2], u[3]]
            elif r1 < .01:
                q, u = q[:3], u[:3]
            r.append((q, u, (0, 0, (z0 + z1) / 2 + (8 if z0 < 1 and z1 < 1 else 0))))
    return r


def props():
    def base(c):
        n = noise(256, 256, 1.2, 2) * .07 + noise(256, 256, .5, 10) * .05
        return Image.fromarray(np.clip((1 + n)[..., None] * np.array(c), 0, 255).astype(np.uint8))
    head = 'mdlattribute keywords "%s"\nmdlattribute desc "%s"\nmdlattribute author "PS Vita port"\nmdlattribute distribution official\n%s'
    s = base((82, 84, 84))
    p = box((-16, 6, 0), (16, 10, 2), (0, 0, 1, .1)) + box((-16, 6, 30), (16, 10, 32), (0, 0, 1, .1)) + box((-16, 6, 2), (-14, 10, 30), (0, 0, .1, 1)) + box((14, 6, 2), (16, 10, 30), (0, 0, .1, 1))
    p += [([(-14, 9.8, 2), (14, 9.8, 2), (14, 9.8, 30), (-14, 9.8, 30)], [(.8, .8)] * 4, (0, 12, 16)), ([(-14, 9.9, 2), (14, 9.9, 2), (14, 9.9, 30), (-14, 9.9, 30)], [(.8, .8)] * 4, (0, 8, 16))]
    for i in range(9):
        z = 3 + i * 3
        p += [([(-14, 6.6, z), (14, 6.6, z), (14, 9.6, z + 2.6), (-14, 9.6, z + 2.6)], [(.1, .5), (.7, .5), (.7, .3), (.1, .3)], (0, 11, z - 3))]
        p += [([(-14, 6.7, z), (14, 6.7, z), (14, 9.7, z + 2.6), (-14, 9.7, z + 2.6)], [(.1, .5), (.7, .5), (.7, .3), (.1, .3)], (0, 5, z + 6))]
    ImageDraw.Draw(s).rectangle([190, 190, 255, 255], fill=(10, 10, 11))
    ImageDraw.Draw(s).rectangle([20, 118, 185, 130], fill=(122, 124, 124))
    model('ventflap', p, s, head % ('office', 'Vent flap', 'mdlattribute defaults "0 2 0 0"\n'))
    s = base((58, 66, 60))
    d = ImageDraw.Draw(s)
    d.rectangle([0, 128, 255, 191], fill=(196, 194, 180))
    d.rectangle([0, 192, 127, 255], fill=(255, 250, 224))
    d.rectangle([128, 192, 255, 255], fill=(24, 24, 24))
    p = lathe([(16, 1, 1), (11, 5, .6), (4, 9, .3), (2.6, 13, .1), (0, 14, 0)], 14, (0, 0, 1, .48))
    p += [(q, [(u, .53 + v * .4) for u, v in uv], (0, 0, 40)) for q, uv, _ in lathe([(16, 1, .3), (11, 4.6, .15), (0, 7.5, 0)], 14, (0, 0, 1, .48))]
    p += lathe([(0, 0, 0), (4, 1.4, .4), (4.6, 4, .7), (2.4, 7, 1)], 10, (.05, .8, .45, .95)) + box((-.35, -.35, 13), (.35, .35, 46.8), (.6, .8, .9, .95))
    model('hanginglamp', p, s, head % ('lamps', 'Hanging lamp', 'mdlattribute defaults "0 0 4 0"\n\nmdlshadowdist 4\n'))
    s = base((66, 64, 60))
    d = ImageDraw.Draw(s)
    d.rectangle([6, 134, 250, 250], fill=(52, 50, 48))
    for r in range(5):
        for c in range(14):
            d.rounded_rectangle([14 + c * 16.4, 140 + r * 13, 27 + c * 16.4, 150 + r * 13], 2, fill=(28, 28, 30))
    d.rounded_rectangle([98, 212, 160, 244], 3, fill=(74, 72, 68))
    d.rectangle([132, 6, 250, 100], fill=(20, 20, 22))
    d.rectangle([138, 12, 244, 94], fill=(16, 40, 60))
    for i, w in enumerate((60, 84, 46, 92, 70, 30)):
        d.rectangle([144, 20 + i * 12, 144 + w, 24 + i * 12], fill=(96, 200, 150))
    plain = (.02, .02, .45, .4)
    p = box((-13, -12, 0), (13.9, 8, 2.1), plain, {5: (.02, .99, .98, .52)}) + box((-13, 7.2, 1.8), (13.9, 8, 18.5), plain, {0: (.515, .02, .98, .4)}, 8)
    model('laptop', p, s, head % ('computers', 'Laptop', ''))


items()
flags('ctficons.png', 'ctf')
flags('htficons.png', 'htf')
flags('ktficons.png', 'ktf')
for f in (teams, symbols, votes, compass, overlays, digits, letters, bars, medals, small, effects, props):
    f()
