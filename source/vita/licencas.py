import os
import sys
import pack

HERE = os.path.dirname(os.path.abspath(__file__))
out, root = sys.argv[1:3]
DIRS = ('packages/audio', 'packages/crosshairs', 'packages/misc', 'packages/models', 'packages/textures')


def text(p):
    with open(p, 'rb') as f:
        d = f.read()
    try:
        return d.decode('utf-8-sig').replace('\r\n', '\n')
    except UnicodeDecodeError:
        return d.decode('cp1252', 'replace').replace('\r\n', '\n')


texts = [('AssaultCube', 'source/README.txt'), ('Cube engine', 'source/README_CUBEENGINE.txt'), ('ENet', 'source/enet/LICENSE'), ('Game files', 'docs/package_copyrights.txt')]
libs = os.path.join(HERE, 'licencas')
texts += [(f[:-4], os.path.join(libs, f)) for f in sorted(os.listdir(libs), key=str.lower)]
texts += [(n, n) for n in pack.names(root, os.path.join(HERE, 'mapas.txt'), DIRS) if n.endswith('.txt') and 'igraphs.txt' not in n]
bar = '=' * 78
with open(out, 'w', encoding='utf-8', newline='\r\n') as f:
    f.write(text(os.path.join(HERE, 'licencas.txt')) + ''.join('\n\n%s\n%s\n%s\n\n%s\n' % (bar, a, bar, text(os.path.join(root, p)).strip()) for a, p in texts))
