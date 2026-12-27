import os
import sys
import numpy as np
from PIL import Image

N, R = 1024, int(os.environ.get('R', 512))
rng = None


def tile(beta, lo=0, ax=1.0, ay=1.0):
    f = np.fft.fftfreq(N) * N
    r = np.hypot(f[None] * ax, f[:, None] * ay)
    a = np.where(r > lo, 1 / np.maximum(r, 1) ** beta, 0)
    a[0, 0] = 0
    n = np.fft.ifft2(np.fft.fft2(rng.standard_normal((N, N))) * a).real
    return n / n.std()


def at(t, u, v):
    x, y = (u % 1) * N, (v % 1) * N
    i, j = np.floor(x).astype(int), np.floor(y).astype(int)
    fx, fy = x - i, y - j
    i, j, k, l = i % N, j % N, (i + 1) % N, (j + 1) % N
    return (t[j, i] * (1 - fx) + t[j, k] * fx) * (1 - fy) + (t[l, i] * (1 - fx) + t[l, k] * fx) * fy


def step(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def mix(a, b, t):
    return a * (1 - t[..., None]) + np.asarray(b, float) * t[..., None]


def full(d, c):
    return np.broadcast_to(np.asarray(c, float), d.shape[:-1] + (3,)).copy()


def ridge(az, seed, base, amp, rough=1.6):
    g = np.random.default_rng(seed)
    x = np.linspace(-np.pi, np.pi, 8193)
    h = np.zeros_like(x)
    for k in range(2, 220):
        h += np.cos(k * x + g.uniform(0, 7)) * g.normal() / (1 + k / 5) ** rough
    h /= h.std()
    return base + amp * np.interp(az, x, h)


def sunlight(d, s):
    s = np.array(s, float)
    return np.clip(d @ (s / np.linalg.norm(s)), -1, 1)


def ground(d, t, k=.12):
    p = d[..., :2] / np.maximum(-d[..., 2:], .03) * k
    e = .004
    z = at(t, p[..., 0], p[..., 1])
    return z, at(t, p[..., 0] + e, p[..., 1] + e * .6) - z


def hills(c, d, az, h, tone, shade, haze, amount, t):
    up = d[..., 2]
    m = step(-.0015, .0015, h - up) * step(-.06, -.02, up)
    z = at(t, az / (2 * np.pi) * 3, up * 1.4)
    g = at(t, az / (2 * np.pi) * 3 + .004, up * 1.4 + .003) - z
    r = np.asarray(tone, float) * np.clip(1 + z * .12 + g * shade, .35, 1.8)[..., None]
    return mix(c, mix(r, haze, np.full_like(up, amount)), m)


def desert(d, az, up):
    s = sunlight(d, (.25, .15, .95))
    c = mix(full(d, (104, 146, 196)), (52, 78, 132), step(0, .75, up))
    c = mix(c, (150, 176, 206), np.exp(-np.maximum(up, 0) / .05) * .7)
    c = mix(c, (255, 252, 240), np.clip(np.exp((s - 1) * 60) * .7 + step(.9965, .9985, s), 0, 1))
    t = tile(1.5, 2)
    c = hills(c, d, az, ridge(az, 5, .085, .05, 1.7), (124, 92, 66), .8, (110, 130, 160), .4, t)
    c = hills(c, d, az, ridge(az, 9, .015, .035, 1.6), (126, 92, 60), .9, (110, 130, 160), .1, t)
    z, g = ground(d, t)
    e = np.asarray((128, 98, 64), float) * np.clip(1 + z * .07 + g * .42, .6, 1.4)[..., None]
    return mix(c, mix(e, (122, 100, 76), np.exp(np.minimum(up, 0) / .06)), step(.004, -.012, up))


def snow(d, az, up):
    s = sunlight(d, (.85, -.25, .42))
    sky = (126, 138, 182)
    c = mix(full(d, sky), (112, 124, 172), step(.1, .9, up))
    f = tile(2.0, 1)
    p = d[..., :2] / (np.abs(up)[..., None] + .35)
    c = c * (1 + at(f, p[..., 0] * .1, p[..., 1] * .1) * .025)[..., None]
    c = mix(c, (240, 242, 250), np.clip(np.exp((s - 1) * 45) * .55 + step(.9965, .999, s) * .7, 0, 1))
    t = tile(1.35, 3)
    for seed, base, amp, tone, hz in ((3, .12, .075, (74, 84, 122), .72), (8, .045, .04, (62, 72, 108), .42), (14, .0, .018, (84, 94, 132), .15)):
        c = hills(c, d, az, ridge(az, seed, base, amp, 1.7), tone, .9, sky, hz, t)
    z, g = ground(d, t)
    rock = step(1.1, 2.0, z + g * .5)
    e = mix(np.asarray((132, 144, 188), float) * np.clip(1 + g * .16 + z * .02, .8, 1.15)[..., None], (66, 76, 96), rock * .85)
    return mix(c, mix(e, (118, 130, 174), np.exp(np.minimum(up, 0) / .12)), step(.0, -.02, up))


def cumulus(d, az, up):
    s = sunlight(d, (.55, -.35, .76))
    c = mix(full(d, (132, 178, 188)), (84, 128, 150), step(.05, .9, up))
    c = mix(c, (255, 253, 240), np.clip(np.exp((s - 1) * 70) * .6 + step(.996, .9985, s), 0, 1))
    big, fine = tile(1.95, 2), tile(1.4, 6)
    u, v = az / (2 * np.pi), np.arcsin(np.clip(up, -1, 1)) / np.pi

    def dens(du, dv):
        return at(big, u + du, v * .8 + dv) + at(fine, u * 2 + du * 2, v * 1.6 + dv * 2) * .34 + ridge(az, 4, 0, .35, 3) - np.maximum(up - .22, 0) * 3.0 + .75
    n = dens(0, 0)
    lit = step(0, 1, .42 + (n - dens(.012, .02)) * .75 + (n - dens(.003, .006)) * .5)
    m = step(-.15, .75, n) * step(1.0, .7, up)
    body = mix(full(d, (108, 142, 158)), (238, 246, 244), lit)
    c = mix(c, body, m * .95)
    low = at(big, u * 2 + .3, v * 2.4) * .06 + at(fine, u * 3, v * 3) * .015
    c = mix(c, (62, 70, 88), step(.26, -.12, up + low))
    return mix(c, (62, 68, 86), step(-.1, -.3, up))


def evening(d, az, up):
    sun = (-.72, -.62, .16)
    big, fine, wave = tile(1.9, 2), tile(1.4, 5), tile(1.1, 6, .5, 1.4)

    def sky(d, az, up):
        s = sunlight(d, sun)
        c = mix(full(d, (150, 164, 182)), (66, 74, 90), step(0, .55, up))
        c = mix(c, (255, 214, 140), np.exp((s - 1) * 9) * .85)
        c = mix(c, (255, 246, 206), np.clip(np.exp((s - 1) * 160), 0, 1))
        p = d[..., :2] / (np.abs(up)[..., None] + .16) * .11
        n = at(big, p[..., 0], p[..., 1]) + at(fine, p[..., 0] * 2, p[..., 1] * 2) * .3
        g = n - at(big, p[..., 0] - .012, p[..., 1] - .01) - at(fine, p[..., 0] * 2 - .012, p[..., 1] * 2 - .01) * .3
        warm = mix(full(d, (150, 138, 130)), (255, 236, 200), np.clip(0.5 + g * .9, 0, 1))
        c = mix(c, warm, step(.4, 1.7, n) * step(.0, .12, up) * .9)
        near = np.exp((s - 1) * 3)
        for seed, base, amp, hz in ((21, .0, .035, .3), (33, -.01, .05, .0)):
            h = ridge(az, seed, base, amp, 1.9 if seed == 21 else 2.1)
            tone = mix(full(d, (148, 88, 52)), (44, 44, 76), step(.3, .85, near))
            z = at(fine, az / (2 * np.pi) * 4, up * 2)
            tone = tone * np.clip(1 + z * .16, .5, 1.5)[..., None]
            c = mix(c, mix(tone, (150, 150, 162), np.full_like(up, hz)), step(-.0015, .0015, h - up))
        return c
    c = sky(d, az, up)
    q = d[..., :2] / np.maximum(-up, .012)[..., None]
    w = at(wave, q[..., 0] * .06, q[..., 1] * .06) * step(.0, -.12, up) + at(wave, q[..., 0] * .02, q[..., 1] * .02) * .5
    r = d.copy()
    r[..., 2] = np.maximum(-up + w * .035 * (1 + 2 * np.maximum(-up, 0)), .002)
    r[..., 0] += w * .02
    r /= np.linalg.norm(r, axis=-1, keepdims=True)
    f = np.clip(.16 + .84 * (1 - np.maximum(-up, 0)) ** 4, 0, 1)
    water = mix(full(d, (16, 20, 28)), sky(r, np.arctan2(r[..., 1], r[..., 0]), r[..., 2]), f * .8)
    return mix(c, water, step(.0015, -.0015, up))


SKIES = {'makke/sand': desert, 'steini/steini2': snow, 'miramar/miramar': cumulus, 'steini/steini4': evening}
g = (np.arange(R * 2) + .5) / R - 1
s, t = np.meshgrid(g, g)
o = np.ones_like(s)
FACES = {'lf': (-o, s, -t), 'rt': (o, -s, -t), 'ft': (-s, -o, -t), 'bk': (s, o, -t), 'dn': (-t, -s, -o), 'up': (t, -s, o)}


def main(out, only=()):
    global rng
    for i, (name, fn) in enumerate(SKIES.items()):
        if only and name.split('/')[1] not in only:
            continue
        for face, v in FACES.items():
            rng = np.random.default_rng(50 + i)
            d = np.stack(v, -1)
            d /= np.linalg.norm(d, axis=-1, keepdims=True)
            c = fn(d, np.arctan2(d[..., 1], d[..., 0]), d[..., 2])
            c = c.reshape(R, 2, R, 2, 3).mean((1, 3)) + np.random.default_rng(1).uniform(-.5, .5, (R, R, 1))
            p = os.path.join(out, name + '_' + face + '.jpg')
            os.makedirs(os.path.dirname(p), exist_ok=True)
            Image.fromarray((c + .5).clip(0, 255).astype(np.uint8)).save(p, quality=90, subsampling=0)


main(sys.argv[1], sys.argv[2:])
