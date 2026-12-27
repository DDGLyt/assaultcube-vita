import hashlib
import io
import os
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from PIL import Image, UnidentifiedImageError

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'vita'))
import pack

root, out = sys.argv[1:3]
cache = os.path.join(out, 'cache')
os.makedirs(cache, exist_ok=True)
LISTED = ('packages/textures/', 'packages/models/mapmodels/', 'packages/audio/ambience/')
LEFTOUT = ('packages/audio/soundtracks/', 'packages/misc/startscreen.png', 'packages/misc/startscreen_vita.jpg', 'packages/misc/icon.bmp')
PACKS = {'audio': ['packages/audio'], 'bots': ['bot/waypoints'], 'maps': ['packages/maps'], 'misc': ['packages/crosshairs', 'packages/misc'],
         'models': ['packages/models'], 'textures': ['packages/textures']}
with open(os.path.join(HERE, 'ficheiros.txt')) as f:
    used = set(f.read().split('\n'))
folders = {n.rsplit('/', i)[0] for n in used for i in range(1, n.count('/'))}


def wanted(n):
    if n.startswith(LEFTOUT):
        return False
    if not n.startswith(LISTED) or n in used:
        return True
    return n.rsplit('/', 1)[0] in folders and n.lower().endswith(('.txt', '.htm', '.html'))


def smaller(n, d):
    ext = n.rsplit('.', 1)[-1].lower()
    if ext == 'ogg':
        voice = '/voicecom/' in n or '/player/' in n
        rate = ['-ac', '1', '-ar', '22050'] if '/ambience/' in n else ['-ar', '22050'] if voice else ['-ar', '32000']
        return subprocess.run(['ffmpeg', '-v', 'error', '-i', 'pipe:0', *rate, '-map_metadata', '0', '-c:a', 'libvorbis', '-q:a', '1' if '/ambience/' in n else '2', '-f', 'ogg', 'pipe:1'], input=d, stdout=subprocess.PIPE, check=True).stdout
    if ext not in ('jpg', 'png'):
        return d
    o = io.BytesIO()
    try:
        im = Image.open(io.BytesIO(d))
    except UnidentifiedImageError:
        return d
    if ext == 'jpg':
        im.convert('RGB').save(o, 'JPEG', quality=84, optimize=True, progressive=True)
    elif im.mode == 'RGBA' and n.startswith('packages/models/'):
        im.quantize(256, method=Image.Quantize.FASTOCTREE).save(o, 'PNG', optimize=True)
    else:
        im.save(o, 'PNG', optimize=True)
    return o.getvalue()


def read(n):
    with open(os.path.join(root, n), 'rb') as f:
        d = f.read()
    if not n.endswith(('.ogg', '.jpg', '.png')):
        return d
    p = os.path.join(cache, hashlib.sha1(n.encode() + d + b'3').hexdigest())
    if not os.path.exists(p):
        s = smaller(n, d)
        with open(p, 'wb') as f:
            f.write(s if len(s) < len(d) * .92 else d)
    with open(p, 'rb') as f:
        return f.read()


missing = [n for n in used if n and not os.path.exists(os.path.join(root, n))]
if missing:
    sys.exit('pack.py: missing %s' % missing[:5])
INTRO = '''ASSAULTCUBE NO NAVEGADOR - CREDITOS E LICENCAS
AssaultCube in the browser - credits and licenses

This is an unofficial, free and non-commercial edition for the browser, made by
DDGL. It is not supported by, or connected to, the AssaultCube team.

AssaultCube is by Rabid Viper Productions and contributors:
    https://assault.cubers.net/     https://github.com/assaultcube/AC
It is based on the Cube engine by Wouter van Oortmerssen and others.

Changes made for this edition: the game was ported to WebAssembly and WebGL; only
eight maps are included, unmodified; the sounds and pictures were compressed
again; and the files listed as "made from scratch" below replace the originals.

The maps are by their authors and are used unmodified: ac_arabian by jiba;
ac_gothic by R4zor; ac_industrial by jiba, Sanzo and Brett; ac_kazemat by
YesWeCamp; ac_outpost by Halo, jiba, sunnyd, R4zor, Ruthless and Mr.Floppy;
ac_rattrap by RatBoy; ac_snow by daMfr0; ac_terros by DaylixX and Sanzo.

The skybox "kothic/atsea" is by Kell (monster_kell@hotmail.com).

The program also contains zlib (Jean-loup Gailly and Mark Adler), libogg and
libvorbis (Xiph.Org Foundation, BSD license), SDL (Sam Lantinga, zlib license) and
the runtime of Emscripten (The Emscripten Authors, MIT license).

The license texts of the source code and of every folder of game files follow.
'''


def text(p):
    with open(p, 'rb') as f:
        d = f.read()
    try:
        return d.decode('utf-8-sig').replace('\r\n', '\n')
    except UnicodeDecodeError:
        return d.decode('cp1252', 'replace').replace('\r\n', '\n')


texts = ['source/README.txt', 'source/README_CUBEENGINE.txt', 'source/enet/LICENSE', 'docs/package_copyrights.txt']
with ThreadPoolExecutor(6) as pool:
    for name, dirs in PACKS.items():
        names = [n for n in pack.names(root, os.path.join(HERE, '..', 'vita', 'mapas.txt'), dirs) if wanted(n)]
        data = dict(zip(names, pool.map(read, names)))
        texts += [n for n in names if n.endswith('.txt') and 'igraphs.txt' not in n and not n.startswith('packages/maps/')]
        if name == 'misc':
            with open(os.path.join(HERE, 'startscreen_web.jpg'), 'rb') as f:
                data['packages/misc/startscreen_web.jpg'] = f.read()
        pack.write(os.path.join(out, 'dados', 'packs', name + '.zip'), sorted(data), data.get)
        print(name, len(data), sum(map(len, data.values())) // 1024, 'KB')
with open(os.path.join(out, 'licencas.txt'), 'w', encoding='utf-8') as f:
    f.write(INTRO)
    for n in texts:
        p = os.path.join(root, n)
        if os.path.exists(p):
            f.write('\n\n' + '=' * 78 + '\n' + n + '\n' + '=' * 78 + '\n\n' + text(p).strip() + '\n')
