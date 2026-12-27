import os
import subprocess
import sys
import numpy as np

SR = 22050
rng = None


def white(n):
    return rng.standard_normal(n)


def band(x, lo, hi, soft=.25, tilt=0.0):
    f = np.fft.rfftfreq(len(x), 1 / SR)
    g = 1 / (1 + (lo / np.maximum(f, 1e-3)) ** (2 / soft)) / (1 + (f / hi) ** (2 / soft))
    return np.fft.irfft(np.fft.rfft(x) * g * np.maximum(f, 20) ** tilt, len(x))


def slow(n, hz):
    x = band(white(n), .01, hz, .5)
    return x / x.std()


def t_(n):
    return np.arange(n) / SR


def whole(f, n):
    return round(f * n / SR) * SR / n


def put(o, x, at, g=1.0):
    i = (int(at * SR) + np.arange(len(x))) % len(o)
    np.add.at(o, i, x * g)


def tone(f, n=None):
    return np.sin(2 * np.pi * np.cumsum(np.broadcast_to(f, n if n else len(f))) / SR)


def vents(n):
    x = band(white(n), 60, 420, tilt=-.5)
    y = band(white(n), 900, 2600, tilt=-.5)
    return x / x.std() * (1 + .12 * slow(n, .6)) + y / y.std() * .22 + .35 * tone(whole(96, n), n)


def factory(n):
    t = t_(n)
    o = sum(tone(whole(50 * k, n), n) / k for k in (1, 2, 3, 5)) * .25 + band(white(n), 80, 500, tilt=-.6) * 6
    beat = SR * 1.0 * n / SR / round(n / SR / 1.6) / SR
    for i in range(round(n / SR / beat)):
        m = int(.5 * SR)
        e = t[:m]
        k = sum(np.sin(2 * np.pi * f * e) * np.exp(-e * d) for f, d in ((187, 9), (431, 13), (713, 17), (1290, 24)))
        put(o, k + band(white(m), 200, 3000) * np.exp(-e * 30) * 2, i * beat, .8)
        m = int(.7 * SR)
        put(o, band(white(m), 1200, 5000) * np.sin(np.linspace(0, np.pi, m)) ** 2, i * beat + beat * .5, .7)
    return o


def waves(n):
    o = band(white(n), 70, 500, tilt=-.5) * 2
    d = n / SR
    k = round(d / 5.5)
    for i in range(k):
        m = int(rng.uniform(3.5, 4.8) * SR)
        e = np.linspace(0, 1, m)
        a = np.where(e < .3, (e / .3) ** 2, np.exp(-(e - .3) * 4.5))
        put(o, band(white(m), 250, 3500, tilt=-.35) * a * np.sin(np.pi * np.clip(e * 1.02, 0, 1)) ** .3, i * d / k + rng.uniform(0, .8), 9)
    return o


def alarm(n):
    p = (t_(n) / (n / SR) * 4) % 1
    f = np.where(p < .5, 740, 587)
    s = tone(f)
    s = np.tanh(s * 2.2 + .5 * tone(f * 2.0))
    return band(s, 300, 4200) * (.85 + .15 * np.cos(4 * np.pi * p))


def static(n):
    x = band(white(n), 400, 6000) * (1 + .25 * slow(n, 3))
    c = np.where(rng.random(n) < .0012, rng.standard_normal(n) * 9, 0)
    return x / x.std() + band(c, 700, 7000) * 1.5


def pipe(lo, drops):
    def f(n):
        x = band(white(n), lo, lo * 5, tilt=-.4)
        o = x / x.std() * (1 + .2 * slow(n, 1.5))
        for _ in range(int(n / SR * drops)):
            m = int(rng.uniform(.03, .09) * SR)
            e = t_(m)
            f0 = rng.uniform(lo * 1.6, lo * 5)
            put(o, np.sin(2 * np.pi * (f0 * e + f0 * 5 * e ** 2)) * np.exp(-e * 60) * np.minimum(e * 800, 1), rng.uniform(0, n / SR), rng.uniform(.4, 1.8))
        return o
    return f


def buzz(n):
    s = sum(tone(whole(100 * k, n), n) * a for k, a in ((1, 1), (2, .8), (3, .3), (4, .5), (6, .35), (8, .25), (11, .15), (15, .1)))
    c = band(np.where(rng.random(n) < .004, rng.standard_normal(n), 0), 1500, 8000) * step(slow(n, 2.5), 1.0, 1.8)
    return s * (1 + .06 * slow(n, 4)) + c * 14


def step(x, a, b):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def chirps(o, n, count, g):
    for _ in range(count):
        at, f0 = rng.uniform(0, n / SR), rng.uniform(2300, 4600)
        for j in range(int(rng.integers(2, 7))):
            m = int(rng.uniform(.05, .13) * SR)
            e = np.linspace(0, 1, m)
            put(o, tone(f0 * (1 + rng.uniform(-.18, .25) * e + .05 * np.sin(e * rng.uniform(8, 30)))) * np.sin(np.pi * e) ** 1.5, at + j * rng.uniform(.13, .2), g * rng.uniform(.5, 1))


def city(n):
    x = band(white(n), 40, 260, tilt=-.8)
    o = x / x.std() * (1 + .3 * slow(n, .3))
    chirps(o, n, 14, .8)
    return o


def generator(n):
    f = whole(27, n)
    t = t_(n)
    p = (t * f) % 1
    o = np.exp(-p * 7) * np.sin(2 * np.pi * p * 3.2) * 1.6 + sum(tone(whole(54 * k, n), n) / k for k in range(1, 7)) * .35
    x = band(white(n), 150, 1800, tilt=-.4)
    return o + x / x.std() * .28 * (.6 + .8 * np.exp(-p * 4))


def flies(n):
    o = np.zeros(n)
    for f in (176, 203, 231):
        v = tone(f * (1 + .035 * slow(n, 3)))
        w = np.sign(v) * np.abs(v) ** .6
        o += band(w, 150, 3500) * np.clip(.35 + .5 * slow(n, .8), 0, 2)
    e = np.minimum(np.arange(n), np.arange(n)[::-1]) / SR
    return o * np.clip(e / .08, 0, 1)


def hawk(n):
    o = band(white(n), 150, 900, tilt=-.6) * .6
    for at, d in ((1.2, 1.0), (4.2, .8), (9.0, 1.1)):
        m = int(d * SR)
        e = np.linspace(0, 1, m)
        f = 3050 * (1 - .32 * e ** 1.4) * (1 + .012 * np.sin(2 * np.pi * 27 * e * d))
        a = np.minimum(e * 14, 1) * (1 - e) ** .8
        x = (tone(f) + .5 * tone(f * 2) + .25 * tone(f * .5) + band(white(m), 2000, 5000) * .7) * a
        put(o, x, at, 1)
        for j in range(1, 5):
            put(o, x, at + .17 * j, .24 / j)
    return o


def hiss(n):
    x = band(white(n), 1500, 7000)
    y = band(white(n), 80, 300, tilt=-.5)
    return x / x.std() * (1 + .1 * slow(n, 5)) + y / y.std() * .5


def crow(n):
    o = band(white(n), 100, 700, tilt=-.5) * .25
    for at in (.6, 1.25, 1.9, 6.1, 6.8):
        m = int(rng.uniform(.3, .4) * SR)
        e = np.linspace(0, 1, m)
        f = rng.uniform(520, 580) * (1 + .1 * np.sin(np.pi * e) - .1 * e) * (1 + .03 * band(white(m), 30, 90) * 6)
        v = sum(tone(f * k) * a for k, a in ((1, .5), (2, 1), (3, .9), (4, .5), (5, .3)))
        x = np.tanh(v * (1 + .8 * tone(whole(71, m), m)) * .7) + band(white(m), 900, 3500) * .5
        put(o, band(x, 600, 4000) * np.minimum(e * 12, 1) * (1 - e) ** .6, at, 1)
    return o


def owl(n):
    o = pipe(300, 5)(n) * .3
    for at in (3.0, 11.5):
        for d, l, f in ((0, .22, 370), (.42, .16, 385), (.68, .16, 385), (1.05, .5, 365)):
            m = int(l * SR)
            e = np.linspace(0, 1, m)
            x = (tone(f * (1 + .03 * np.sin(np.pi * e))) + .18 * tone(f * 2.0, m)) * np.sin(np.pi * e) ** .6
            put(o, x, at + d, 1)
            put(o, x, at + d + .21, .18)
    return o


def radio(n):
    o = band(white(n), 500, 3000) * .35
    at = .5
    while at < n / SR - 5:
        d = rng.uniform(1.2, 3)
        m = int(d * SR)
        e = t_(m)
        syl = np.clip(np.sin(2 * np.pi * rng.uniform(3.4, 4.6) * e + slow(m, 2)) + .25, 0, 1) ** .7
        f = 118 * (1 + .09 * slow(m, 2.5))
        src = np.sign(tone(f)) * .5 + band(white(m), 1000, 3000) * .5
        a, b = 480 + 180 * np.clip(slow(m, 5), -2, 2), 1500 + 420 * np.clip(slow(m, 5), -2, 2)
        v = src * .15 + tone(a) * (.5 + .5 * tone(f)) * .6 + tone(b) * (.5 + .5 * tone(f)) * .4
        put(o, np.tanh(band(v * syl, 450, 2700) * 3), at, .8)
        q = int(.09 * SR)
        put(o, tone(1180, q) * np.hanning(q), at + d + .05, .7)
        at += d + rng.uniform(1.4, 3.5)
    return o


def gore(n):
    t = t_(n)
    o = band(white(n), 60, 900, tilt=-.3) * np.exp(-t * 9) * 5
    o += np.sin(2 * np.pi * (95 * t - 40 * t ** 2)) * np.exp(-t * 14) * 3
    for _ in range(46):
        m = int(rng.uniform(.012, .05) * SR)
        e = t_(m)
        f = rng.uniform(250, 1500)
        at = min(rng.exponential(.16), .6)
        put(o, (np.sin(2 * np.pi * (f * e + f * 7 * e ** 2)) + band(white(m), 300, 3000) * .8) * np.hanning(m), at, rng.uniform(.5, 1.6) * np.exp(-at * 3))
    return np.tanh(o * .9) * np.clip((t[-1] - t) * 25, 0, 1) * np.minimum(t * 900, 1)


S = {
    'ambience/t_vents': (12, vents, -25), 'ambience/t_factory01': (16, factory, -29), 'ambience/t_waterfront': (22, waves, -36),
    'ambience/warningalarm01': (4, alarm, -21), 'ambience/t_static01': (8, static, -30), 'ambience/t_waterpipe01': (12, pipe(420, 26), -29),
    'ambience/t_waterpipe02': (12, pipe(260, 16), -29), 'ambience/t_electricbuzz': (10, buzz, -27), 'ambience/citynoisebirds': (20, city, -34),
    'ambience/t_generator': (10, generator, -20), 'ambience/flies': (6, flies, -28), 'ambience/deserthawk': (16, hawk, -30),
    'ambience/t_gastank': (4, hiss, -32), 'ambience/t_crow': (12, crow, -38), 'ambience/t_water_owl': (18, owl, -38),
    'ambience/t_radio_comms': (24, radio, -22), 'player/gib': (.75, gore, -12),
}


def main(out):
    global rng
    for i, (name, (d, fn, db)) in enumerate(S.items()):
        rng = np.random.default_rng(300 + i)
        x = fn(int(d * SR))
        x = x - x.mean()
        x *= 10 ** (db / 20) / x.std()
        x = np.tanh(x * 1.1) / 1.1
        p = os.path.join(out, name + '.ogg')
        os.makedirs(os.path.dirname(p), exist_ok=True)
        subprocess.run(['ffmpeg', '-v', 'error', '-y', '-f', 's16le', '-ar', str(SR), '-ac', '1', '-i', '-', '-c:a', 'libvorbis', '-q:a', '2', p], input=(x * 32767).astype('<i2').tobytes(), check=True)


main(sys.argv[1])
