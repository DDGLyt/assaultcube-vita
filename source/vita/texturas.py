import os
import sys
import numpy as np
from PIL import Image

S = 2
rng = None


def noise(w, h, beta=1.0, ax=1.0, ay=1.0, lo=0.0):
    fx, fy = np.fft.fftfreq(w) * w, np.fft.fftfreq(h) * h
    r = np.sqrt((fx[None] * ax) ** 2 + (fy[:, None] * ay) ** 2)
    a = np.where(r > lo, 1.0 / np.maximum(r, 1) ** beta, 0)
    a[0, 0] = 0
    n = np.fft.ifft2(np.fft.fft2(rng.standard_normal((h, w))) * a).real
    return n / (n.std() + 1e-9)


def step(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def grid(w, h):
    return np.meshgrid(np.arange(w) + .5, np.arange(h) + .5)


def blur(a, r):
    fx, fy = np.fft.fftfreq(a.shape[1]), np.fft.fftfreq(a.shape[0])
    return np.fft.ifft2(np.fft.fft2(a) * np.exp(-2 * (np.pi * r) ** 2 * (fx[None] ** 2 + fy[:, None] ** 2))).real


def light(z, k=1.0):
    gx, gy = (np.roll(z, -1, 1) - np.roll(z, 1, 1)) / 2, (np.roll(z, -1, 0) - np.roll(z, 1, 0)) / 2
    return np.clip(1 + k * (gx * .45 + gy), .25, 2.2)


def rgb(v, c):
    return v[..., None] * np.array(c, float)


def rects(w, h, items, edge, warp=0.0, rough=0.0, corner=2.0):
    x, y = grid(w, h)
    if warp:
        x, y = x + noise(w, h, 1.8, lo=3) * warp, y + noise(w, h, 1.8, lo=3) * warp
    best, who = np.full((h, w), -1e9), np.zeros((h, w), int)
    for i, (rx, ry, rw, rh) in enumerate(items):
        dx = np.abs((x - rx - rw / 2 + w / 2) % w - w / 2) - rw / 2 + corner
        dy = np.abs((y - ry - rh / 2 + h / 2) % h - h / 2) - rh / 2 + corner
        d = corner - np.hypot(np.maximum(dx, 0), np.maximum(dy, 0)) - np.minimum(np.maximum(dx, dy), 0)
        m = d > best
        best, who = np.where(m, d, best), np.where(m, i, who)
    if rough:
        best = best + noise(w, h, 1.2, lo=8) * rough
    return step(0, edge, best), who


def bricks(w, h, rows, cols, gap, jitter=0.0, vary=0.0):
    out, ch = [], h / rows
    for r in range(rows):
        cuts = (np.arange(cols) + (r % 2) * .5 + rng.uniform(-jitter, jitter, cols)) * w / cols
        for i in range(cols):
            a, b = cuts[i], cuts[(i + 1) % cols] + (w if i == cols - 1 else 0)
            v = rng.uniform(0, vary) * ch
            out.append((a + gap / 2, r * ch + gap / 2 + v / 2, b - a - gap, ch - gap - v))
    return out


def masonry(w, h, items, stone, mortar, edge, warp=1.5, rough=1.0, depth=5.0, grain=.1, spread=.12, tint=.04, corner=4.0, relief=1.2):
    m, who = rects(w, h, items, edge, warp, rough, corner)
    n = len(items)
    tone = (1 + rng.uniform(-spread, spread, n))[who]
    hue = rng.uniform(-tint, tint, (n, 3))[who]
    fine, mid = noise(w, h, .55, lo=6), noise(w, h, 1.3, lo=4)
    z = m * depth + m * mid * relief + fine * .35
    face = rgb(tone * (1 + mid * grain + fine * grain * .6), stone) * (1 + hue)
    base = rgb(1 + noise(w, h, .7) * .16, mortar)
    c = base * (1 - m[..., None]) + face * m[..., None]
    shade = .62 + .38 * step(0, 1, blur(m, 2.5))
    return c * (light(z, .32) * shade)[..., None]


def voronoi(w, h, nx, ny, jitter, warp):
    x, y = grid(w, h)
    x, y = x + noise(w, h, 1.7, lo=2) * warp, y + noise(w, h, 1.7, lo=2) * warp
    pts = [((i + .5 + rng.uniform(-jitter, jitter) + (j % 2) * .5) * w / nx, (j + .5 + rng.uniform(-jitter, jitter)) * h / ny) for j in range(ny) for i in range(nx)]
    d = np.stack([np.hypot((x - px + w / 2) % w - w / 2, (y - py + h / 2) % h - h / 2) for px, py in pts])
    o = np.argsort(d, 0)[:2]
    f = np.take_along_axis(d, o, 0)
    return f[1] - f[0], o[0]


def rock(w, h):
    big, mid, fine = noise(w, h, 1.3, lo=2), noise(w, h, 1.1, lo=5), noise(w, h, .4, lo=12)
    c = rgb(1 + big * .07 + mid * .07 + fine * .07, (64, 62, 58))
    c *= 1 + np.stack([big * .015, big * .003, -big * .02], -1)
    pits = step(1.7, 2.6, noise(w, h, .9, lo=14))
    return c * (light(mid * 1.1 + fine * .3 - pits * 2, .22) * (1 - pits * .25))[..., None]


def flagstone(w, h):
    e, who = voronoi(w, h, 3, 4, .3, 7)
    m = step(1.5, 9, e + noise(w, h, 1.1, lo=8) * 1.2)
    tone = rng.uniform(.88, 1.12, 12)[who]
    mid, fine = noise(w, h, 1.4, lo=3), noise(w, h, .5, lo=10)
    c = rgb((.45 + .55 * m) * tone * (1 + mid * .08 + fine * .06), (54, 54, 54))
    return c * light(m * 5 + mid * 1.5 + fine * .3, .25)[..., None]


def concrete(w, h, tone=(42, 42, 40), k=1.0):
    big, fine = noise(w, h, 1.5), noise(w, h, .45, lo=10)
    line = noise(w, h, 1.0, ax=1, ay=.35, lo=5)
    c = rgb(1 + k * (big * .035 + fine * .055 + line * .04), tone)
    holes = step(2.4, 3.2, noise(w, h, .8, lo=20))
    return c * (light(fine * .3 + line * .4 - holes * 2, .16) * (1 - holes * .3))[..., None]


def slate(w, h):
    big, mid, fine = noise(w, h, 1.4, lo=2), noise(w, h, 1.0, lo=5), noise(w, h, .45, lo=12)
    flakes = step(-.2, .35, big + mid * .5)
    return rgb(1 + big * .1 + fine * .07, (28, 28, 28)) * light(flakes * 2.5 + mid * .8 + fine * .3, .25)[..., None]


def asphalt(w, h):
    g, b = noise(w, h, .25, lo=20), noise(w, h, 1.5)
    s = step(.9, 2.0, blur(g, .8) / .5)
    return rgb((1 + b * .05 + g * .1) * (1 + s * .25), (55, 51, 51)) * light(g * .5, .28)[..., None]


def plaster(w, h):
    big, mid, fine = noise(w, h, 1.4, lo=1.5), noise(w, h, 1.0, lo=6), noise(w, h, .4, lo=14)
    t = step(-1.2, 1.4, big + mid * .35)[..., None]
    c = np.array((97, 83, 68.)) * t + np.array((82, 65, 46.)) * (1 - t)
    return c * ((1 + fine * .06) * light(mid * 1.6 + fine * .6, .3))[..., None]


def mud(w, h):
    e, _ = voronoi(w, h, 4, 5, .42, 11)
    e2, _ = voronoi(w, h, 9, 11, .45, 9)
    r = noise(w, h, 1.0, lo=8)
    m = step(0, 4.5, e + r * .7) * (1 - (1 - step(0, 2.5, e2 + r * .5)) * .55 * step(.2, 1.2, noise(w, h, 1.6) + .5))
    big, fine = noise(w, h, 1.5), noise(w, h, .5, lo=10)
    c = rgb((.32 + .68 * m) * (1 + big * .11 + fine * .07), (69, 56, 37))
    return c * light(m * 3 + big * .8 + fine * .35, .24)[..., None]


def packed(w, h, n, gap):
    used, out = np.zeros((n, n), bool), []
    u, v = w / n, h / n
    for j in range(n):
        for i in range(n):
            if used[j, i]:
                continue
            opts = [(2, 2), (3, 2), (2, 3), (1, 2), (2, 1), (1, 1)]
            rng.shuffle(opts)
            for a, b in opts + [(1, 1)]:
                if i + a <= n and j + b <= n and not used[j:j + b, i:i + a].any():
                    used[j:j + b, i:i + a] = True
                    p = rng.uniform(0, 3, 4)
                    out.append((i * u + gap / 2 + p[0], j * v + gap / 2 + p[1], a * u - gap - p[0] - p[2], b * v - gap - p[1] - p[3]))
                    break
    return out


def wood(w, h, vertical=False):
    if vertical:
        return wood(h, w).T
    g = noise(w, h, .8, ax=9, ay=1, lo=4)
    k = noise(w, h, 1.6, ax=3, ay=1)
    return 1 + g * .15 + np.sin(k * 5) * .05


def crate(w, h, slats, frame, vertical=False, rim=True, slack=0):
    if vertical:
        return crate(h, w, slats, frame, False, rim).transpose(1, 0, 2)
    x, y = grid(w, h)
    f = frame
    top = f if rim else 0
    col = np.zeros((h, w, 3))
    z = np.zeros((h, w))
    sh = (h - 2 * top) / slats
    tones, base = rng.uniform(.84, 1.14, slats), np.array((78, 70, 58.))
    for i in range(slats):
        a = top + i * sh
        q = (y >= a) & (y < a + sh)
        d = np.minimum(y - a, a + sh - y)
        m = step(0, 3.2 * S / 2, d + noise(w, h, 1.0, ax=4, lo=6) * .5)
        t = np.roll(wood(w, h), rng.integers(w), 1) * tones[i]
        col[q] = (rgb(t * (.18 + .82 * m), base))[q]
        z[q] = (m * 2.4 + t * 2)[q]
    inner = np.minimum(np.minimum(x - f, w - f - x), np.minimum(y - top, h - top - y) if rim else 1e9)
    col *= (.5 + .5 * step(0, 6 * S / 2, inner))[..., None]
    sides = (x < f) | (x >= w - f)
    t = wood(w, h, True) * 1.04
    d = np.minimum(np.minimum(x, f - x), 99) * (x < f) + np.minimum(x - w + f, w - x) * (x >= w - f)
    m = step(0, 3 * S / 2, d)
    col[sides], z[sides] = rgb(t * (.45 + .55 * m), base)[sides], (m * 4 + t * 2 + 3)[sides]
    if rim:
        bars = (y < f) | (y >= h - f)
        t = wood(w, h) * 1.02
        d = np.minimum(y, f - y) * (y < f) + np.minimum(y - h + f, h - y) * (y >= h - f)
        m = step(0, 3 * S / 2, d)
        col[bars], z[bars] = rgb(t * (.45 + .55 * m), base)[bars], (m * 4 + t * 2 + 3)[bars]
    c = col * light(z, .16)[..., None]
    r = max(1.6, f * .075)
    for px in (f * .5, w - f * .5):
        for py in ((f * .32, f * .7, h - f * .32, h - f * .7) if rim else [top + (i + .5) * sh for i in range(slats)]):
            c = rivet(c, x, y, px, py, r, .35, 0)
    return c


def rivet(c, x, y, px, py, r, dark=.6, shine=.5):
    d = np.hypot(x - px, y - py)
    m = 1 - step(r * .75, r * 1.2, d)
    ring = np.exp(-((d - r * 1.3) / (r * .5)) ** 2)
    top = np.clip(1 - np.hypot(x - px + r * .3, y - py + r * .35) / r, 0, 1)
    return c * (1 - ring * .35)[..., None] * (1 - m * (1 - dark) + top * shine)[..., None]


def rust(w, h, tone, k=1.0):
    big, fine, mid = noise(w, h, 1.6), noise(w, h, .5, lo=8), noise(w, h, 1.1, lo=5)
    c = rgb(1 + k * (big * .08 + fine * .05 + mid * .06), tone)
    return c * (1 + k * np.stack([big * .018, -big * .004, -big * .014], -1)) * light(mid * .7 + fine * .3, .18)[..., None]


def panel(c, x, y, a, b, sink, bw):
    d = np.minimum(np.minimum(x - a[0], b[0] - x), np.minimum(y - a[1], b[1] - y))
    z = step(-bw, bw, d) * bw * 1.4 * (-1 if sink else 1)
    gap = np.exp(-(d / (bw * .8)) ** 2)
    return c * (light(z, .5) * (1 - gap * .45))[..., None], d


def studs(c, w, h, m, n, r, dark=.7, shine=.45):
    x, y = grid(w, h)
    for i in range(n):
        t = m + (w - 2 * m) * i / (n - 1)
        u = m + (h - 2 * m) * i / (n - 1)
        for p in ((t, m), (t, h - m)) + (((m, u), (w - m, u)) if 0 < i < n - 1 else ()):
            c = rivet(c, x, y, p[0], p[1], r, dark, shine)
    return c


def vent(w, h):
    x, y = grid(w, h)
    c = studs(rust(w, h, (74, 63, 47)), w, h, w * .07, 5, w * .02)
    a, b = (w * .16, h * .16), (w * .84, h * .84)
    c, d = panel(c, x, y, a, b, True, w * .016)
    n = 11
    p = ((y - a[1]) / (b[1] - a[1]) * n) % 1
    s = np.clip(p * 1.35, 0, 1) ** 1.6 * (1 - step(.82, 1, p))
    q = step(w * .015, w * .03, d)[..., None]
    return c * (1 - q) + q * rgb(s * .95 + .08, (70, 58, 42)) * (1 + noise(w, h, .8, ax=5) * .09)[..., None]


def lamp(w, h, box, tone=(112, 84, 78), wrap=()):
    x, y = grid(w, h)
    c = rust(w, h, tone, .8)
    for bx, by, bw, bh in box:
        cx, cy = bx + bw / 2, by + bh / 2
        d = np.minimum(bw / 2 - np.abs(x - cx), bh / 2 - np.abs(y - cy))
        e = min(w, h) * .05
        c = c * (1 - .7 * np.exp(-(np.maximum(-d, 0) / (e * 1.4)) ** 2) * (d < e))[..., None]
        t = step(-e * .2, e * .5, d)[..., None]
        c = c * (1 - t) + t * np.array((150, 140, 108.))
        r = np.hypot((x - cx) / bw, (y - cy) / bh)
        g = np.clip(252 - 150 * np.clip(r - .22, 0, 1) ** 1.5, 0, 255)
        t = step(e * .7, e * 1.5, d)[..., None]
        c = c * (1 - t) + t * rgb(g, (1, 1, .985))
    return c


def bulkhead(w, h):
    x, y = grid(w, h)
    c = studs(rust(w, h, (74, 62, 58)), w, h, w * .07, 4, w * .019)
    c, _ = panel(c, x, y, (w * .15, h * .15), (w * .85, h * .85), False, w * .014)
    r = np.hypot(x - w / 2, y - h / 2) / w
    c = c * (1 - .6 * np.exp(-((r - .27) / .025) ** 2))[..., None]
    t = (1 - step(.255, .265, r))[..., None]
    g = np.clip(255 - 1500 * np.clip(r - .06, 0, 1) ** 1.75, 70, 255)
    bars = np.minimum(np.abs(x - w / 2), np.abs(y - h / 2))
    g = g * (1 - .75 * (1 - step(w * .008, w * .016, bars)))
    return c * (1 - t) + t * rgb(g, (1, 1, .97))


def hatch(w, h, tone, inner, ribs):
    x, y = grid(w, h)
    c = studs(rust(w, h, tone), w, h, w * .06, 4, w * .017)
    a, b = (w * .15, h * .15), (w * .85, h * .85)
    q = step(-1, 1, np.minimum(np.minimum(x - a[0], b[0] - x), np.minimum(y - a[1], b[1] - y)))[..., None]
    c = c * (1 - q) + rust(w, h, inner) * q
    if ribs:
        s = np.sin((y - a[1]) / (b[1] - a[1]) * np.pi * 2 * ribs)
        t = step(0, w * .04, np.minimum(x - a[0], b[0] - x) - w * .04) * step(0, h * .03, np.minimum(y - a[1], b[1] - y) - h * .03)
        c = c * (1 + s * t * .2)[..., None]
    c, _ = panel(c, x, y, a, b, False, w * .014)
    for py in (.3, .7):
        c, d = panel(c, x, y, (w * .82, h * (py - .055)), (w * .89, h * (py + .055)), False, w * .01)
        c = c * (1 - .4 * step(0, 2, d))[..., None]
    c, d = panel(c, x, y, (w * .2, h * .47), (w * .27, h * .56), False, w * .01)
    c, d = panel(c, x, y, (w * .22, h * .495), (w * .43, h * .53), False, w * .008)
    return c * (1 + .35 * step(0, 3, d))[..., None]


def doors(w, h, tone, worn):
    x, y = grid(w, h)
    c = rust(w, h, tone, .9)
    if worn:
        b = noise(w, h, 1.5, ax=1.6, ay=.7) + noise(w, h, .9, lo=6) * .35 + (1 - y / h) * .9 - .6
        m = step(.9, 1.5, b)[..., None]
        c = c * (1 - m) + rgb(1 + noise(w, h, .8) * .18, (92, 62, 44)) * m
        c = c * (1 - .3 * np.exp(-((b - 1.0) / .12) ** 2))[..., None]
        run = step(1.2, 2.6, noise(w, h, 1.0, ax=1, ay=9, lo=3))[..., None]
        c = c * (1 - run * .35) + rgb(np.ones((h, w)), (96, 66, 48)) * run * .35
    for a, b in ((0, .5), (.5, 1)):
        c, _ = panel(c, x, y, (w * a + 3, 3), (w * b - 3, h - 3), False, w * .007)
        c, _ = panel(c, x, y, (w * (a + .07), h * .07), (w * (b - .07), h * .4), True, w * .006)
        c, _ = panel(c, x, y, (w * (a + .07), h * .6), (w * (b - .07), h * .93), True, w * .006)
        for i in range(11):
            for px in (a + .022, b - .022):
                c = rivet(c, x, y, w * px, h * (.03 + .094 * i), w * .0065, .7, .4)
    for px in (.45, .55):
        c, d = panel(c, x, y, (w * (px - .012), h * .45), (w * (px + .012), h * .56), False, w * .007)
        c = c * (1 - .45 * step(0, 2, d))[..., None]
    return c


def louvre(w, h, n, tone, split, rim):
    x, y = grid(w, h)
    p = ((y - rim) / (h - 2 * rim) * n) % 1
    s = np.where(p < .5, .92 - p * .5, .1 + (p - .5) * .1)
    c = rgb(s * (1 + noise(w, h, .9, ax=6) * .07), tone)
    e = np.minimum(np.minimum(x, w - x), np.minimum(y, h - y) if rim else 1e9)
    if split:
        e = np.minimum(e, np.abs(x - w / 2) + rim * .5)
    m = step(rim * .85, rim * 1.0, e)[..., None] if rim else step(w * .06, w * .08, e)[..., None]
    f = rgb(1 + noise(w, h, 1.2) * .08, np.array(tone) * .8)
    return c * m + f * (1 - m)


def grate(w, h):
    x, y = grid(w, h)
    p = np.abs(((x / w * 13) % 1) - .5) * 2
    bar = np.clip(1 - (p / .62) ** 2, 0, 1) ** .5
    lit = 1 + np.interp((np.arange(w) // (w / 13)).astype(int) % 13, range(13), rng.uniform(-.3, .3, 13))[None]
    c = rgb(bar * lit * (1 + noise(w, h, 1.1, ay=3) * .22), (84, 71, 62)) + rgb(1 - bar, (4, 4, 6))
    c = c * (.55 + .45 * step(h * .1, h * .3, y) * step(h * .08, h * .22, h - y))[..., None]
    r = np.minimum(y, h - y)
    m = (1 - step(h * .12, h * .14, r))[..., None]
    z = np.sin(np.clip(r / (h * .13), 0, 1) * np.pi) * 5
    return c * (1 - m) + rgb(1 + noise(w, h, .8) * .1, (92, 95, 100)) * light(z, .22)[..., None] * m


def strips(w, h, n):
    x, y = grid(w, h)
    p = (y / h * n) % 1
    d = np.minimum(p, 1 - p)
    k = (y / h * n).astype(int)
    big, fine = noise(w, h, 1.4), noise(w, h, .5, lo=8)
    c = rgb(rng.uniform(.88, 1.12, n)[k] * (1 + big * .13 + fine * .06), (63, 63, 67)) * (.35 + .65 * step(0, .09, d))[..., None]
    c = c * light(step(0, .1, d) * 4, .22)[..., None]
    for i in range(n):
        for j in range(6):
            c = rivet(c, x, y, (j + .5 + (i % 2) * .5) * w / 6 % w, (i + .5) * h / n, S * 1.7, .75, .55)
    return c


def duct(w, h):
    x, y = grid(w, h)
    u, v = x / w - .5, y / h - .5
    f = np.where(np.abs(u) > np.abs(v), np.where(u < 0, .98, 1.02), np.where(v < 0, 1.1, .9))
    d = np.abs(np.abs(u) - np.abs(v))
    e = np.minimum(np.minimum(x, w - x), np.minimum(y, h - y))
    c = rgb(f * (1 + np.exp(-(d / .01) ** 2) * .1) * (1 + noise(w, h, 1.5) * .03 + noise(w, h, .5) * .015), (76, 76, 76))
    return c * (.55 + .45 * step(0, 5, e))[..., None]


def window(w, h, xs, ys, bar, shut=0):
    x, y = grid(w, h)
    dx = np.min([np.abs((x - a * w + w / 2) % w - w / 2) - t * bar for a, t in xs], 0)
    dy = np.min([np.abs((y - a * h + h / 2) % h - h / 2) - t * bar for a, t in ys], 0)
    d = np.minimum(dx, dy)
    c = rgb(1 + noise(w, h, 1.7) * .3 + ((x + y * .8) / w % .9 < .16) * .45, (24, 27, 27))
    if shut:
        p = (y / h * 42) % 1
        q = (y < shut * h)[..., None]
        c = np.where(q, rgb(.35 + p * .9, (40, 42, 42)), c)
    c = c * (.35 + .65 * step(0, 7, d))[..., None]
    m = (1 - step(-.8, .8, d))[..., None]
    g = np.where((dx < dy)[..., None], rgb(wood(w, h, True), (128, 130, 120)), rgb(wood(w, h), (128, 130, 120)))
    flake = step(1.0, 1.8, noise(w, h, 1.0, lo=8))[..., None]
    g = g * (1 - flake * .4)
    return c * (1 - m) + g * light(-np.clip(d, -4, 0) * 1.2, .2)[..., None] * m


def steps(w, h, n, lip, tread, riser, base=concrete):
    x, y = grid(w, h)
    p = (y / h * n) % 1
    m = (1 - step(lip - .02, lip + .02, p))[..., None]
    a = base(w, h, tread, 1.4)
    b = base(w, h, riser, 1.4)
    z = np.where(p < lip, np.sin(p / lip * np.pi) * 3.5, 0)
    s = 1 - .6 * np.exp(-np.clip(p - lip, 0, 1) / .1) * (p >= lip)
    return (a * m + b * (1 - m)) * (light(z, .16) * s)[..., None]


def trim(w, h, bands, tone, lift):
    x, y = grid(w, h)
    c = concrete(w, h, tone, 1.6)
    z, s = np.zeros((h, w)), np.ones((h, w))
    for a, b in bands:
        a, b = a * h, b * h
        i = (y >= a) & (y < b)
        z[i] = np.minimum(np.minimum(y - a, b - y) * .8, 4)[i]
        s[i] *= lift
        g = (y - b) / (h * .03)
        s *= np.where((g >= 0) & (g < 4), 1 - .6 * np.exp(-g * 1.2), 1)
    return c * (light(z, .3) * s)[..., None]


F = {
    'makke/rock': (256, 256, (64, 62, 59), rock),
    'makke/stein': (256, 256, (50, 50, 50), flagstone),
    'makke/concrete': (256, 256, (42, 42, 40), concrete),
    'makke/d_brick': (256, 256, (105, 88, 71), lambda w, h: masonry(w, h, bricks(w, h, 18, 8, .5, .14, .06), (118, 99, 80), (74, 58, 44), 5, 1.4, 1.0, 5, .13, .11, .02, 4, 1.8)),
    'makke/platten': (256, 256, (76, 73, 71), lambda w, h: masonry(w, h, packed(w, h, 14, 3.5), (84, 82, 81), (56, 50, 40), 5.5, 1.6, .9, 6, .13, .13, .015, 5, 1.8)),
    'makke/asph_01': (256, 256, (56, 52, 52), asphalt),
    'makke/brickwall': (256, 256, (83, 74, 68), lambda w, h: masonry(w, h, bricks(w, h, 9, 5, 2, .14, .08), (87, 76, 69), (68, 63, 58), 7, 2.4, 1.3, 4, .08, .09, .03, 8, 1.4)),
    'makke/stuck1': (256, 256, (90, 75, 59), plaster),
    'makke/tiles': (128, 128, (87, 87, 85), lambda w, h: masonry(w, h, [(i * w / 2 + 2, j * h / 2 + 2, w / 2 - 4, h / 2 - 4) for i in (0, 1) for j in (0, 1)], (95, 96, 96), (58, 55, 40), 6, .8, .7, 5, .11, .05, .01, 4, 1.6)),
    'makke/mauer1': (256, 256, (75, 73, 67), lambda w, h: masonry(w, h, bricks(w, h, 6, 3, 2.5, .03), (78, 76, 70), (50, 48, 40), 6, .8, .7, 4.5, .08, .06, .012, 4, 1.1)),
    'makke/bricky': (256, 256, (58, 51, 48), lambda w, h: masonry(w, h, bricks(w, h, 22, 7, .5, .15, .1), (61, 53, 50), (42, 38, 36), 5, 1.8, 1.4, 4, .1, .1, .02, 4, 1.4)),
    'makke/box_4': (128, 128, (75, 68, 58), lambda w, h: crate(w, h, 7, w * .13, rim=False)),
    'makke/box_2': (64, 64, (75, 68, 57), lambda w, h: crate(w, h, 6, w * .15, rim=False)),
    'makke/box_3': (96, 96, (75, 69, 58), lambda w, h: crate(w, h, 7, w * .14, rim=False)),
    'makke/cracked_mud': (256, 256, (66, 53, 35), mud),
    'makke/mauer2': (128, 128, (73, 67, 60), lambda w, h: masonry(w, h, bricks(w, h, 3, 2, 2, .04), (76, 70, 63), (48, 47, 40), 5, .8, .7, 4, .08, .05, .012, 4, 1.1)),
    'makke/concrete_trim': (256, 256, (43, 43, 41), lambda w, h: trim(w, h, ((0, .045), (.955, 1)), (43, 43, 41), 1.45)),
    'makke/concrete_trim_small': (128, 128, (44, 44, 43), lambda w, h: trim(w, h, ((0, .09), (.91, 1)), (44, 44, 43), 1.4)),
    'makke/rattrap/rb_concrete': (128, 128, (44, 44, 43), lambda w, h: trim(w, h, ((.25, .34), (.91, 1)), (44, 44, 43), 1.4)),
    'makke/rb_trim_02': (256, 64, (60, 59, 55), lambda w, h: trim(w, h, ((0, .22), (.78, 1)), (60, 59, 55), 1.35)),
    'makke/stairtrim': (128, 128, (46, 47, 45), lambda w, h: steps(w, h, 4, .3, (62, 63, 61), (40, 41, 39))),
    'makke/metalstair1': (128, 128, (46, 45, 41), lambda w, h: steps(w, h, 4, .26, (60, 60, 55), (43, 41, 36), rust)),
    'makke/metalstair2': (128, 128, (54, 46, 36), lambda w, h: steps(w, h, 4, .26, (58, 57, 52), (56, 43, 28), rust)),
    'makke/01-CMU': (256, 256, (92, 81, 77), lambda w, h: masonry(w, h, bricks(w, h, 6, 3, 6), (92, 80, 76), (128, 118, 114), 5, .6, .7, 4, .15, .05, .02, 3, 2.4)),
    'makke/black': (1, 1, (1, 1, 1), lambda w, h: np.ones((h, w, 3))),
    'makke/door_metal': (256, 256, (56, 52, 52), lambda w, h: doors(w, h, (58, 54, 54), False)),
    'makke/door_rust': (256, 256, (109, 112, 113), lambda w, h: doors(w, h, (122, 130, 133), True)),
    'makke/lampe': (128, 128, (72, 65, 59), bulkhead),
    'makke/lampe_tile': (64, 32, (134, 125, 118), lambda w, h: lamp(w, h, [(w * .1, h * .2, w * .8, h * .6)])),
    'makke/lampe_tile_a': (64, 32, (134, 125, 118), lambda w, h: lamp(w, h, [(-w * .4, h * .2, w * .8, h * .6), (w * .6, h * .2, w * .8, h * .6)])),
    'makke/lampe_tile2': (32, 64, (134, 125, 118), lambda w, h: lamp(w, h, [(w * .2, h * .1, w * .6, h * .8)])),
    'makke/lampe_tile2_a': (32, 64, (134, 125, 118), lambda w, h: lamp(w, h, [(w * .2, -h * .4, w * .6, h * .8), (w * .2, h * .6, w * .6, h * .8)])),
    'makke/aircon': (128, 128, (55, 46, 34), vent),
    'makke/aircon_sm': (64, 64, (55, 46, 35), vent),
    'makke/klappe': (128, 128, (71, 54, 50), lambda w, h: hatch(w, h, (80, 56, 52), (68, 54, 49), 0)),
    'makke/neuklappe': (128, 128, (81, 63, 57), lambda w, h: hatch(w, h, (86, 60, 56), (84, 68, 60), 9)),
    'makke/rattrap/rb_box_01': (64, 64, (74, 67, 55), lambda w, h: crate(w, h, 5, w * .15)),
    'makke/rattrap/rb_box_02': (96, 96, (76, 69, 58), lambda w, h: crate(w, h, 6, w * .14)),
    'makke/rattrap/rb_box_03': (128, 128, (76, 69, 57), lambda w, h: crate(w, h, 6, w * .13)),
    'makke/rattrap/rb_box_04': (64, 64, (75, 68, 57), lambda w, h: crate(w, h, 6, w * .15, True)),
    'makke/rattrap/rb_box_05': (96, 96, (75, 69, 58), lambda w, h: crate(w, h, 8, w * .14, True)),
    'makke/rattrap/rb_box_06': (128, 128, (75, 68, 58), lambda w, h: crate(w, h, 9, w * .13, True)),
    'makke/rb_window': (128, 256, (57, 58, 55), lambda w, h: window(w, h, ((0, 1.5), (.36, .6), (.64, .6)), ((0, 1.2), (.27, 1), (.51, .5), (.73, .5)), w * .05, .27)),
    'makke/rb_window2': (128, 192, (56, 58, 54), lambda w, h: window(w, h, ((.06, .5), (.38, .5), (.71, 1.7), (.97, .4)), ((.29, .45), (.65, 1.7), (0, .4)), w * .055)),
    '../misc/menu': (256, 256, (28, 28, 28), slate),
    'mitaman/various/rgrates0006': (128, 64, (50, 47, 47), grate),
    'mitaman/various/large_plate': (128, 256, (60, 55, 50), lambda w, h: louvre(w, h, 38, (124, 112, 98), True, w * .05)),
    'mitaman/various/metal_trim_4_v': (64, 256, (75, 75, 75), lambda w, h: louvre(w, h, 8, (140, 140, 140), False, 0)),
    'wotwot/urban/ventilation1': (128, 128, (75, 75, 75), duct),
    'wotwot/urban/metaltrim1_hor': (256, 128, (61, 61, 64), lambda w, h: strips(w, h, 7)),
    'wotwot/urban/metaltrim1_ver': (128, 256, (61, 61, 64), lambda w, h: strips(h, w, 7).transpose(1, 0, 2)),
}


def soft(c, amt, r=.6):
    return np.stack([blur(c[..., i], r) for i in range(3)], -1) * amt + c * (1 - amt)


def slabs(stone, grout, spread=.05):
    def f(w, h):
        g = w * .012
        c = masonry(w, h, [(i * w / 2 + g, j * h / 2 + g, w / 2 - 2 * g, h / 2 - 2 * g) for i in (0, 1) for j in (0, 1)], stone, grout, 4, .7, .5, 4, .1, spread, .015, 4, .8)
        return c * (1 + step(.8, 2.2, noise(w, h, .6, lo=16)) * .22 - step(1.2, 2.4, noise(w, h, .9, lo=10)) * .25)[..., None]
    return f


def wall(rows, cols, gap, jit, vary, *a):
    return lambda w, h: masonry(w, h, bricks(w, h, rows, cols, gap, jit, vary), *a)


def stained(base, tone, amount=1.0, beta=1.4):
    def f(w, h):
        c = base(w, h)
        m = step(1.2 - amount, 2.0 - amount * .6, noise(w, h, beta) + noise(w, h, .9, lo=6) * .4)[..., None] * .75
        return c * (1 - m) + rgb(1 + noise(w, h, .7) * .15, tone) * m
    return f


def earth(w, h, green):
    big, mid, fine = noise(w, h, 1.6), noise(w, h, 1.0, lo=6), noise(w, h, .35, lo=16)
    t = step(green, green + 1.2, big + mid * .5)[..., None]
    c = np.array((98, 73, 47.)) * (1 - t) + np.array((86, 77, 44.)) * t
    blades = np.clip(noise(w, h, .5, ax=1.6, ay=.7, lo=18), 0, 3)[..., None]
    return c * (1 + big * .06 + fine * .16)[..., None] * (1 + blades * t * .22) * light(mid * 1.1 + fine * .5, .22)[..., None]


def dunes(w, h, waves):
    x, y = grid(w, h)
    big, mid, fine = noise(w, h, 1.7), noise(w, h, 1.2, ax=1.5, lo=4), noise(w, h, .3, lo=20)
    z = np.sin((y / h * waves + big * .5 + np.sin(x / w * 2 * np.pi) * .25) * 2 * np.pi) * 1.6 if waves else mid * 2.6 + big * 1.5
    return rgb(1 + big * .02 + fine * .035, (131, 115, 90)) * light(z + mid * .7, .16 if waves else .25)[..., None]


def cloth(w, h):
    g = noise(w, h, .8, ax=7, lo=4) + noise(w, h, .8, ay=7, lo=4)
    return rgb(1 + g * .07 + noise(w, h, 1.5) * .06 + noise(w, h, .3, lo=20) * .05, (68, 68, 68))


def cast(w, h):
    x, y = grid(w, h)
    c = concrete(w, h, (97, 96, 86), 1.1)
    run = noise(w, h, 1.0, ax=1, ay=8, lo=3)
    d = np.minimum(np.abs(y - h * .5), np.minimum(y, h - y))
    e = np.minimum(np.abs(x - w * .55), 1e9)
    s = 1 + run * .05 - .22 * np.exp(-(d / (w * .006)) ** 2) + .07 * np.exp(-((d - w * .03) / (w * .03)) ** 2) - .1 * np.exp(-(e / (w * .008)) ** 2)
    for px in (.2, .8):
        for py in (.25, .75):
            s *= 1 - .4 * (1 - step(w * .006, w * .014, np.hypot(x - w * px, y - h * py)))
    return c * s[..., None]


def paver(w, h):
    x, y = grid(w, h)
    u, v = x / w * 2 % 1 - .5, y / h * 2 % 1 - .5
    a = np.abs(u) + np.abs(v)
    m = step(.2, .27, a) * (1 - .75 * (1 - step(.0, .03, np.abs(np.abs(u) - .5)) * step(.0, .03, np.abs(np.abs(v) - .5))))
    n, f = noise(w, h, .6, lo=8), noise(w, h, .5, lo=6)
    return (rgb(1 + n * .14, (112, 98, 93)) * m[..., None] + rgb(1 + f * .4, (32, 33, 22)) * (1 - m[..., None])) * light(m * 5, .2)[..., None]


def framed(panel, frame, dark=0.0, seams=0, f=.12, mark=True):
    def g(w, h):
        x, y = grid(w, h)
        b = w * f
        ex, ey = np.minimum(x, w - x), np.minimum(y, h - y)
        e = np.minimum(ex, ey)
        t = 1 + (wood(w, h, True) - 1) * .8 + noise(w, h, 1.5) * .05
        c = rgb(t, panel)
        if dark:
            m = step(.1, .5, noise(w, h, 1.3, ay=1.4) + noise(w, h, .8, lo=6) * .35)[..., None] * dark
            c = c * (1 - m * .62)
        for i in range(1, seams + 1):
            c = c * (1 - .5 * np.exp(-((x - b - (w - 2 * b) * i / (seams + 1)) / (w * .006)) ** 2))[..., None]
        r = np.where((ex < ey)[..., None], rgb(wood(w, h, True), frame), rgb(wood(w, h), frame))
        r = r * (1 - .35 * np.exp(-((ex - ey) / (w * .008)) ** 2))[..., None]
        m = step(b - 1, b + 1, e)[..., None]
        c = c * m * (.45 + .55 * step(b, b * 1.6, e))[..., None] + r * (1 - m)
        z = np.where(e < b, np.minimum(np.minimum(e, b - e) * .9, 3), 0)
        c = c * light(z, .3)[..., None]
        if mark:
            for px, py in ((.5, .5), (.5, 1), (1, .5)):
                for sx in (0, 1):
                    for sy in (0, 1):
                        c = rivet(c, x, y, abs(w * sx - b * px), abs(h * sy - b * py), w * .011, .4, .1)
        return c
    return g


def sheet(tone, worn=0.0, rusty=(104, 66, 38), run=0.0):
    def f(w, h):
        c = rust(w, h, tone, .6)
        drip = noise(w, h, 1.0, ax=1, ay=7, lo=3)
        if worn:
            b = noise(w, h, 1.5, ax=1.4, ay=.8) + noise(w, h, .9, lo=6) * .4 + drip * .35
            m = step(1.6 - worn, 2.1 - worn, b)[..., None]
            c = c * (1 - m) + rgb(1 + noise(w, h, .8) * .25, rusty) * m
            c = c * (1 - .25 * np.exp(-((b - 1.7 + worn) / .1) ** 2))[..., None]
        return c * (1 - run * step(.6, 2.2, drip) * .4)[..., None]
    return f


def knob(c, x, y, px, py, r):
    d = np.hypot(x - px, y - py)
    c = c * (1 - .6 * np.exp(-((d - r) / (r * .5)) ** 2))[..., None]
    m = (1 - step(r * .8, r, d))[..., None]
    return c * (1 - m) + rgb(.5 + .9 * np.clip(1 - np.hypot(x - px + r * .35, y - py + r * .35) / r, 0, 1), (120, 120, 118)) * m


def leaf(base, panes, split=True, frame=None, handle=(.45, .5), glass=(), slots=(), plates=()):
    def f(w, h):
        x, y = grid(w, h)
        c = base(w, h)
        for a, b in (((0, .5), (.5, 1)) if split else ((0, 1),)):
            c, d = panel(c, x, y, (w * a + 2, 2), (w * b - 2, h - 2), False, w * .006)
            for p in panes:
                q0, q1 = a + (b - a) * p[0], a + (b - a) * p[2]
                c, _ = panel(c, x, y, (w * q0, h * p[1]), (w * q1, h * p[3]), p[4] > 0, w * .007)
        for gx0, gy0, gx1, gy1, t in glass:
            c, d = panel(c, x, y, (w * gx0, h * gy0), (w * gx1, h * gy1), True, w * .008)
            q = step(-1, 1, d)[..., None]
            c = c * (1 - q) + rgb(1 + noise(w, h, 1.6) * .2 + ((x + y * .5) / w % .4 < .06) * .5, t) * q
        for sx0, sy0, sx1, sy1, n in slots:
            q = (x > w * sx0) & (x < w * sx1) & (y > h * sy0) & (y < h * sy1)
            s = (y - h * sy0) / (h * (sy1 - sy0)) * n % 1
            c = c * np.where(q, .35 + s * .95, 1)[..., None]
        for px0, py0, px1, py1, t in plates:
            c, d = panel(c, x, y, (w * px0, h * py0), (w * px1, h * py1), False, w * .004)
            q = step(-1, 1, d)[..., None]
            c = c * (1 - q) + rgb(1 + noise(w, h, .8) * .08, t) * q
        if frame:
            e = np.minimum(np.minimum(x, w - x), y)
            m = (1 - step(w * .06, w * .07, e))[..., None]
            c = c * (1 - m) + rust(w, h, frame, .8) * light(np.minimum(e, w * .06 - e) * .5, .2)[..., None] * m
            c = c * (1 - .5 * np.exp(-((e - w * .068) / (w * .008)) ** 2))[..., None]
        if handle:
            c = knob(c, x, y, w * handle[0], h * handle[1], w * .017)
            c, d = panel(c, x, y, (w * handle[0] - w * .012, h * (handle[1] + .02)), (w * handle[0] + w * .012, h * (handle[1] + .055)), True, w * .004)
        return c
    return f


def barn(shift):
    def f(w, h):
        x, y = grid(w, h)
        n = 10
        p = (x / w * n + shift) % 1
        k = (x / w * n + shift).astype(int) % n
        d = np.minimum(p, 1 - p)
        c = rgb(rng.uniform(.9, 1.1, n)[k] * (1 + (wood(w, h, True) - 1) * .5), (36, 66, 39)) * (.35 + .65 * step(0, .07, d))[..., None]
        for py in (.12, .8):
            c, q = panel(c, x, y, (w * .02, h * py), (w * .98, h * (py + .07)), False, w * .006)
        s = np.abs(x - w * (.5 if not shift else 0)) if not shift else np.minimum(x, w - x)
        c = c * (1 - .85 * np.exp(-(s / (w * .008)) ** 2))[..., None]
        for px in (.08, .28, .72, .92):
            for py in (.155, .835):
                c = rivet(c, x, y, w * px, h * py, w * .009, .3, .4)
        return c
    return f


def mesh(w, h, n, tone, back, thick=.16, ratio=1.0):
    x, y = grid(w, h)
    a, b = x / w * n, y / w * n * ratio
    d = np.minimum(np.abs((a + b) % 1 - .5), np.abs((a - b) % 1 - .5))
    m = (1 - step(thick * .7, thick * 1.3, d))[..., None]
    return rgb(1 + noise(w, h, 1.2) * .1, tone) * light(m[..., 0] * 3, .3)[..., None] * m + rgb(1 + noise(w, h, 1.5) * .25, back) * (1 - m)


def rim(c, w, h, t, tone, xs=(), ys=()):
    x, y = grid(w, h)
    d = np.minimum(np.minimum(x, w - x), np.minimum(y, h - y)) - t
    for a, k in xs:
        d = np.minimum(d, np.abs(x - w * a) - t * k)
    for a, k in ys:
        d = np.minimum(d, np.abs(y - h * a) - t * k)
    m = (1 - step(-.7, .7, d))[..., None]
    c = c * (.4 + .6 * step(0, t * 1.2, d))[..., None]
    return c * (1 - m) + rust(w, h, tone, .8) * light(np.clip(-d, 0, 3), .3)[..., None] * m


def glass(w, h, tone, dirt=.12):
    x, y = grid(w, h)
    return rgb(1 + noise(w, h, 1.5) * dirt + noise(w, h, 1.0, ax=1, ay=6, lo=3) * dirt * .5 - .15 * y / h, tone)


def bars(w, h):
    x, y = grid(w, h)
    c = rgb(1 + noise(w, h, 1.4) * .3, (34, 32, 36))
    p = np.abs(x / w * 22 % 1 - .5)
    m = (1 - step(.2, .3, p))[..., None]
    c = c * (1 - m) + rgb((1.25 - p * 2) * (1 + noise(w, h, 1.0) * .1), (128, 98, 101)) * m
    c = rim(c, w, h, w * .02, (118, 90, 93), ((.5, 1.1),), ((.16, .7), (.55, .9), (.88, .7)))
    c, d = panel(c, x, y, (w * .4, h * .48), (w * .6, h * .64), False, w * .008)
    q = step(-1, 1, d)[..., None]
    return knob(c * (1 - q) + rust(w, h, (138, 104, 106)) * q, x, y, w * .54, h * .56, w * .018)


def shutter(n, tone, gap=.25, worn=0.0, seam=0.0, rusty=(20, 20, 20)):
    def f(w, h):
        x, y = grid(w, h)
        p = y / h * n % 1
        k = (y / h * n).astype(int) % n
        s = np.where(p < gap, .12, .75 + .45 * (1 - (p - gap) / (1 - gap)))
        c = rgb(s * rng.uniform(.9, 1.1, n)[k] * (1 + (wood(w, h) - 1) * .5), tone)
        if worn:
            m = step(.5, .9, noise(w, h, 1.2, ax=.8, ay=2.2, lo=2) + noise(w, h, .8, lo=8) * .4)[..., None] * worn
            c = c * (1 - m) + rgb(s, rusty) * m
        if seam:
            c = rim(c, w, h, w * seam, np.array(tone) * .8, ((.5, .8),))
        return c
    return f


def ledge(w, h):
    rows, out, y = 17, [], 0.0
    hs = rng.uniform(.5, 1.7, rows)
    hs *= h / hs.sum()
    for r in range(rows):
        n = int(rng.integers(2, 5))
        cuts = np.sort((np.arange(n) + rng.uniform(-.3, .3, n) + rng.uniform()) * w / n % w)
        for i in range(n):
            b = cuts[(i + 1) % n] + (w if i == n - 1 else 0)
            out.append((cuts[i] + .5, y + .7, b - cuts[i] - 1.5, hs[r] - 1.6))
        y += hs[r]
    return masonry(w, h, out, (142, 115, 96), (72, 54, 43), 5, 1.6, 1.1, 4, .07, .15, .035, 3, .8)


def siding(w, h):
    x, y = grid(w, h)
    p = y / h * 16 % 1
    c = rust(w, h, (74, 72, 70), .9) * (1.1 - .3 * p)[..., None]
    c = c * (1 - .75 * np.exp(-((p - .96) / .05) ** 2))[..., None]
    return c * (1 - step(.8, 2, noise(w, h, 1.0, ax=1, ay=7, lo=3)) * .2)[..., None]


def crates(w, h):
    return np.tile(framed((93, 72, 60), (96, 78, 60), 1.0)(w // 2, h // 2), (2, 2, 1))


PANEL, FRAME = (118, 92, 78), (108, 90, 70)
STONE = (4, 1.6, 1.0, 5, .11, .12, .03, 4, 1.4)
G = {
    '3dcafe/door07': (256, 256, (35, 63, 38), barn(0)),
    '3dcafe/door07_a': (256, 256, (35, 63, 38), barn(.5)),
    '3dcafe/door10': (256, 256, (149, 153, 145), leaf(sheet((152, 156, 148), .1, (120, 104, 84), .5), (), handle=(.46, .52), plates=((.27, .2, .39, .25, (170, 172, 165)),))),
    '3dcafe/door12': (128, 256, (103, 92, 78), leaf(sheet((178, 168, 150), 1.5, (116, 66, 28), .8), ((.12, .1, .88, .46, 1), (.12, .54, .88, .92, 1)), False, (92, 112, 122), (.84, .5))),
    '3dcafe/door15': (128, 256, (116, 127, 123), leaf(sheet((126, 140, 135), 0, run=.4), ((.1, .06, .9, .95, 1),), False, (104, 116, 112), (.16, .53), slots=((.34, .2, .66, .34, 7), (.34, .64, .66, .78, 7)))),
    '3dcafe/objects08': (256, 256, (44, 43, 41), leaf(sheet((44, 43, 40), 0, run=.3), (), handle=(.54, .49), plates=((.24, .13, .31, .18, (196, 164, 30)), (.47, .12, .54, .17, (196, 164, 30)), (.84, .13, .92, .18, (196, 164, 30)), (.35, .24, .43, .33, (168, 172, 172))))),
    '3dcafe/objects09_a': (128, 128, (73, 95, 110), shutter(10, (112, 146, 170), .3, .25, .035, (60, 66, 70))),
    '3dcafe/stone18': (256, 256, (102, 103, 97), lambda w, h: masonry(w, h, packed(w, h, 13, 2.5), (106, 107, 101), (84, 84, 78), 6, 2.4, 1.4, 5, .09, .13, .035, 7, 1.5)),
    'YesWeCamp/beton': (128, 128, (111, 103, 95), lambda w, h: masonry(w, h, bricks(w, h, 3, 3, 2, .05), (114, 106, 98), (62, 57, 53), 4, 1.0, 1.0, 4, .16, .05, .02, 4, .9)),
    'YesWeCamp/senoner': (256, 256, (173, 169, 156), leaf(sheet((192, 190, 178), .45, (138, 88, 52), .4), (), glass=((.2, .14, .29, .58, (44, 46, 58)), (.71, .14, .8, .58, (44, 46, 58))), handle=(.54, .44))),
    'YesWeCamp/stones': (128, 128, (87, 82, 67), wall(8, 3, 1, .22, .16, (92, 88, 74), (34, 32, 22), 5, 3, 2.2, 7, .16, .15, .05, 6, 2.2)),
    'arcitool/Cotta1-grau': (128, 128, (79, 75, 71), slabs((85, 81, 77), (30, 25, 24))),
    'arcitool/Cotta1-graubraun': (128, 128, (85, 77, 67), slabs((91, 83, 73), (34, 26, 20))),
    'arcitool/Cotta1-graubraunhell': (128, 128, (97, 91, 86), slabs((104, 98, 93), (36, 24, 22))),
    'arcitool/Cotta1-hell': (128, 128, (117, 103, 83), slabs((123, 109, 88), (72, 50, 30))),
    'arcitool/Cotta2-beige': (128, 128, (90, 75, 65), slabs((92, 77, 66), (118, 104, 92), .03)),
    'arcitool/Cotta2-dunkel': (128, 128, (81, 69, 57), slabs((83, 71, 58), (112, 100, 84), .03)),
    'arcitool/Cotta2-grau': (128, 128, (64, 59, 54), slabs((66, 60, 55), (94, 88, 82), .03)),
    'arcitool/archibrick01': (256, 256, (110, 98, 81), wall(8, 4, 2, .2, .1, (124, 111, 92), (38, 31, 23), 7, 2.6, 1.6, 9, .1, .12, .03, 7, 2.2)),
    'arcitool/archibrick02': (256, 256, (109, 76, 62), wall(11, 4, 5, .03, .02, (116, 72, 56), (128, 112, 92), 4, 1, .9, 5, .1, .18, .05, 3, 1.4)),
    'arcitool/archibrick03': (256, 256, (155, 151, 151), wall(13, 4, 4, .05, .04, (162, 158, 158), (118, 112, 110), 4, 1.2, .9, 3, .05, .08, .012, 4, .9)),
    'arcitool/archibrick04': (256, 256, (120, 98, 83), wall(12, 4, 4, .05, .03, (118, 92, 74), (138, 122, 108), 4, 1.2, 1, 4, .1, .2, .05, 3, 1.4)),
    'arcitool/archibrick06': (256, 256, (139, 112, 94), ledge),
    'arcitool/archibrick07': (256, 256, (107, 96, 81), lambda w, h: masonry(w, h, packed(w, h, 8, 1.5), (111, 100, 85), (58, 50, 40), 5, 2.2, 1.6, 6, .08, .08, .025, 5, 2)),
    'arcitool/gittersteine2': (64, 64, (84, 74, 70), paver),
    'arcitool/rohbaubims': (128, 128, (68, 66, 70), lambda w, h: masonry(w, h, bricks(w, h, 2, 1, 3, 0), (70, 68, 72), (22, 22, 23), 4, .6, .8, 4, .14, .04, .01, 3, .7)),
    'grsites/brick051': (128, 128, (93, 93, 93), wall(6, 3, 2, .14, .08, (95, 95, 95), (78, 78, 78), 6, 2.2, 1.3, 6, .05, .04, 0, 5, 1.4)),
    'grsites/brick065': (256, 256, (109, 94, 94), stained(wall(17, 5, 3, .06, .04, (120, 84, 78), (128, 118, 116), 4, 1.4, 1.1, 5, .13, .2, .06, 3, 1.5), (142, 136, 138), .55)),
    'grsites/metal026': (32, 32, (37, 34, 33), lambda w, h: rim(shutter(5, (74, 68, 62), .6)(w, h), w, h, w * .06, (28, 28, 28))),
    'grsites/wood060': (256, 256, (57, 58, 56), shutter(13, (92, 96, 94), .22, .8, 0, (34, 28, 24))),
    'nieb/concretebare0154_3': (256, 256, (97, 96, 86), cast),
    'nieb/grass-dirt_2': (256, 256, (91, 72, 46), lambda w, h: earth(w, h, .5)),
    'nieb/img_0060': (256, 256, (90, 75, 45), lambda w, h: earth(w, h, 0.1)),
    'toca/greybricks': (256, 256, (71, 70, 68), wall(11, 5, 5, .06, .06, (78, 78, 76), (46, 44, 42), 6, 1.8, 1.2, 6, .08, .09, .012, 7, 1.3)),
    'toca/sand1': (256, 256, (131, 115, 90), lambda w, h: dunes(w, h, 11)),
    'zastrow/wood_crate_02': (128, 128, (113, 88, 75), framed(PANEL, FRAME, .25)),
    'zastrow/wood_crate_03': (128, 128, (111, 88, 74), framed(PANEL, FRAME, .15, 3)),
    'zastrow/wood_crate_10': (128, 128, (89, 69, 58), framed(PANEL, FRAME, 1.0)),
    'zastrow/2wood_crate_02': (64, 64, (113, 89, 75), framed(PANEL, FRAME, .25)),
    'zastrow/2wood_crate_03': (64, 64, (111, 88, 74), framed(PANEL, FRAME, .15, 3)),
    'zastrow/2wood_crate_10': (64, 64, (88, 69, 58), framed(PANEL, FRAME, 1.0)),
    'zastrow/2wood_crate_12': (64, 64, (99, 77, 64), framed((104, 80, 66), FRAME, .1, 1)),
    'zastrow/3wood_crate_03': (96, 96, (111, 88, 74), framed(PANEL, FRAME, .15, 3)),
    'zastrow/3wood_crate_10': (96, 96, (89, 69, 58), framed(PANEL, FRAME, 1.0)),
    'zastrow/3wood_crate_12': (96, 96, (99, 77, 65), framed((104, 80, 66), FRAME, .1, 1)),
    'zastrow/rb_box_07': (96, 96, (89, 69, 58), lambda w, h: np.roll(framed(PANEL, FRAME, 1.0)(w, h), h // 3, 0)),
    'zastrow/brick_wall_08': (256, 256, (96, 91, 87), wall(19, 5, 1, .16, .1, (103, 97, 92), (52, 49, 46), 5, 1.7, 1.3, 4, .1, .15, .03, 4, 1.0)),
    'zastrow/metal_overlaps': (128, 256, (66, 64, 62), siding),
    'zastrow/metal_plate_fill': (256, 256, (68, 68, 68), cloth),
    'zastrow/sub_doors256nf_01': (256, 256, (81, 65, 66), bars),
    'zastrow/sub_doors512A16': (128, 256, (68, 52, 39), lambda w, h: rim(mesh(w, h, 18, (112, 80, 52), (40, 30, 22), .17), w, h, w * .05, (92, 66, 44), (), ((.33, .9), (.66, .9)))),
    'zastrow/sub_doors512B05': (128, 256, (74, 79, 80), leaf(sheet((82, 88, 89), .1, (92, 78, 62), .5), ((.14, .06, .86, .44, 1), (.14, .58, .86, .95, 1)), False, None, (.84, .5), plates=((.28, .49, .7, .53, (132, 138, 138)),), glass=((.36, .16, .64, .3, (32, 36, 36)),))),
    'zastrow/sub_sand': (256, 256, (113, 98, 76), lambda w, h: dunes(w, h, 0)),
    'zastrow/sub_window23': (128, 64, (95, 96, 89), lambda w, h: rim(mesh(w, h, 26, (128, 130, 120), (72, 74, 66), .16), w, h, w * .02, (150, 152, 148), ((.5, 1),), ((.5, .6),))),
    'zastrow/sub_window31': (64, 128, (94, 95, 99), lambda w, h: rim(glass(w, h, (104, 108, 112), .2), w, h, w * .05, (62, 64, 70), ((.27, .35), (.5, .35), (.73, .35)), ((.18, .35), (.36, .35), (.5, .9), (.68, .35), (.84, .35)))),
    'zastrow/sub_window33': (128, 128, (119, 119, 122), lambda w, h: rim(glass(w, h, (142, 143, 148)), w, h, w * .045, (74, 66, 60), ((.36, .45), (.66, .45)), ((.5, .5),))),
    'zastrow/sub_window38': (64, 128, (102, 90, 91), lambda w, h: rim(glass(w, h, (126, 118, 120)), w, h, w * .09, (84, 58, 54), ((.52, .4),), ((.5, .6),))),
    'zastrow/vent_cap': (64, 64, (77, 83, 86), lambda w, h: rim(mesh(w, h, 9, (104, 124, 138), (26, 30, 34), .17), w, h, w * .1, (126, 124, 110))),
    '../models/mapmodels/ratboy/toca_cardboardbox_reskin/skin': (256, 256, (89, 69, 58), crates),
}


def main(out, only=()):
    global rng
    for i, (name, (w, h, mean, fn)) in enumerate({**F, **G}.items()):
        if only and name.split('/')[-1] not in only:
            continue
        rng = np.random.default_rng(1000 + i)
        a = fn(w * S, h * S).reshape(h, S, w, S, 3).mean((1, 3)) if w > 1 else fn(w, h)
        for _ in range(4):
            a = np.clip(a * (np.array(mean, float) / np.maximum(a.mean((0, 1)), .01)), 0, 255)
        p = os.path.join(out, name + '.jpg')
        os.makedirs(os.path.dirname(p), exist_ok=True)
        Image.fromarray((a + .5).clip(0, 255).astype(np.uint8)).save(p, quality=92, subsampling=0)


main(sys.argv[1], sys.argv[2:])
