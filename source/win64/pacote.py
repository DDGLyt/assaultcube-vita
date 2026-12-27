import os
import sys
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'vita'))
import pack as base

root, build, deps, out = sys.argv[1:5]
VERSION = '0.56'
TOP = 'AssaultCube/'
LISTED = ('packages/textures/', 'packages/models/mapmodels/', 'packages/audio/ambience/')
LEFTOUT = ('packages/misc/startscreen.png', 'packages/misc/startscreen_vita.jpg', 'packages/misc/icon.bmp')
PACKS = {'audio': ['packages/audio'], 'bots': ['bot/waypoints'], 'maps': ['packages/maps'], 'misc': ['packages/crosshairs', 'packages/misc'],
         'models': ['packages/models'], 'textures': ['packages/textures']}
with open(os.path.join(HERE, '..', 'web', 'ficheiros.txt')) as f:
    used = set(f.read().split('\n'))
folders = {n.rsplit('/', i)[0] for n in used for i in range(1, n.count('/'))}


def wanted(n):
    if n.startswith(LEFTOUT):
        return False
    if not n.startswith(LISTED) or n in used:
        return True
    return n.rsplit('/', 1)[0] in folders and n.lower().endswith(('.txt', '.htm', '.html'))


def raw(p):
    with open(p, 'rb') as f:
        return f.read()


def text(p):
    d = raw(p)
    try:
        return d.decode('utf-8-sig').replace('\r\n', '\n')
    except UnicodeDecodeError:
        return d.decode('cp1252', 'replace').replace('\r\n', '\n')


def crlf(s):
    return s.replace('\n', '\r\n').encode('utf-8-sig')


missing = [n for n in used if n and not os.path.exists(os.path.join(root, n))]
if missing:
    sys.exit('pacote.py: missing %s' % missing[:5])
stage = os.path.join(build, 'packs')
os.makedirs(stage, exist_ok=True)
files = {}
texts = [('AssaultCube', 'source/README.txt'), ('Cube engine', 'source/README_CUBEENGINE.txt'), ('ENet', 'source/enet/LICENSE'), ('Game files', 'docs/package_copyrights.txt')]
texts = [(a, os.path.join(root, b)) for a, b in texts]
texts += [('SDL 2.32.10', deps + '/SDL-release-2.32.10/LICENSE.txt'), ('libogg 1.3.5', deps + '/libogg-1.3.5/COPYING'), ('libvorbis 1.3.7', deps + '/libvorbis-1.3.7/COPYING'),
          ('zlib', deps + '/zlib-1.4/LICENSE'), ('OpenAL Soft 1.23.1 (OpenAL32.dll)', deps + '/LGPL-2.txt')]
for name, dirs in PACKS.items():
    names = [n for n in base.names(root, os.path.join(HERE, '..', 'vita', 'mapas.txt'), dirs) if wanted(n)]
    data = {n: raw(os.path.join(root, n)) for n in names}
    texts += [(n, os.path.join(root, n)) for n in names if n.endswith('.txt') and 'igraphs.txt' not in n and not n.startswith('packages/maps/')]
    if name == 'misc':
        data['packages/misc/startscreen_web.jpg'] = raw(os.path.join(HERE, 'startscreen_pc.jpg'))
    p = os.path.join(stage, name + '.zip')
    base.write(p, sorted(data), data.get)
    files['packs/%s.zip' % name] = raw(p)
    print(name, len(data), len(files['packs/%s.zip' % name]) // 1024, 'KB')
for d, _, fs in os.walk(os.path.join(root, 'config')):
    rel = os.path.relpath(d, root).replace(os.sep, '/')
    files.update({rel + '/' + f: raw(os.path.join(d, f)) for f in fs if f.endswith(('.cfg', '.txt')) and f not in ('serverpwd.cfg', 'servercmdline.txt')})
files['config/pc.cfg'] = raw(os.path.join(HERE, 'pc.cfg'))
for n in ('bot/bot_names.txt', 'bot/bot_skill.cfg', 'bot/bot_teams.txt', 'mods/protox_hq_reskin.zip'):
    files[n] = raw(os.path.join(root, n))
files['AssaultCube.exe'] = raw(os.path.join(build, 'ac_client.exe'))
files['OpenAL32.dll'] = raw(os.path.join(build, 'dll', 'OpenAL32.dll'))
files['LEIA-ME.txt'] = crlf(text(os.path.join(HERE, 'LEIA-ME.txt')).replace('VERSION', VERSION))
bar = '=' * 78
files['licencas.txt'] = crlf(text(os.path.join(HERE, 'licencas.txt')) + ''.join('\n\n%s\n%s\n%s\n\n%s\n' % (bar, a, bar, text(p).strip()) for a, p in texts))
with zipfile.ZipFile(out, 'w') as z:
    for n in sorted(files):
        info = zipfile.ZipInfo(TOP + n, (2026, 12, 26, 0, 0, 0))
        info.compress_type = zipfile.ZIP_STORED if n.endswith('.zip') else zipfile.ZIP_DEFLATED
        z.writestr(info, files[n], compresslevel=9)
with open(os.path.join(os.path.dirname(out), 'licencas-pc.txt'), 'wb') as f:
    f.write(files['licencas.txt'])
print(len(files), 'files', os.path.getsize(out) // 1024, 'KB')
