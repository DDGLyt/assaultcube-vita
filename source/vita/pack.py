import os
import re
import sys
import zipfile

DEFLATE = {'.md3', '.md2', '.cfg', '.txt', '.wpt', '.bmp', '.html'}

UNLICENSED = tuple('packages/textures/' + d for d in (
    'makke/', 'mitaman/various/', 'wotwot/urban/', '3dcafe/', 'YesWeCamp/', 'arcitool/', 'grsites/', 'nieb/', 'toca/', 'zastrow/',
    'skymaps/makke/', 'skymaps/miramar/', 'skymaps/steini/'))
LEFTOUT = ('packages/audio/soundtracks/dcp/', 'packages/misc/teams.png', 'packages/misc/test.png', 'packages/textures/kurt/klite2.jpg', 'packages/textures/kurt/dummyfiles_readme.txt')


def names(root, maps, dirs):
    with open(maps) as f:
        keep = set(f.read().split())
    names = []
    for d in dirs:
        for base, _, files in os.walk(os.path.join(root, d)):
            rel = os.path.relpath(base, root).replace(os.sep, '/')
            names += [rel + '/' + f for f in files if f != '.gitignore']
    names = [n for n in names if not n.startswith(('packages/maps/official/', 'bot/waypoints/')) or n.split('/')[-1].split('.')[0] in keep]
    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'texturas.py')) as f:
        ours = {'packages/textures/skymaps/%s_%s.jpg' % (n, s) for n in ('makke/sand', 'miramar/miramar', 'steini/steini2', 'steini/steini4') for s in ('lf', 'rt', 'ft', 'bk', 'dn', 'up')}
        ours |= {'packages/textures/' + n + '.jpg' for n in re.findall(r"^    '([\w/.-]+)': \(", f.read(), re.M)}
    names = [n for n in names if (not n.startswith(UNLICENSED) or n in ours or n.endswith('license.txt')) and not n.startswith(LEFTOUT)]
    names.sort()
    if len({n.lower() for n in names}) != len(names):
        sys.exit('pack.py: names that only differ in case')
    return names


def write(out, names, read):
    with zipfile.ZipFile(out, 'w') as z:
        for n in names:
            info = zipfile.ZipInfo(n, (2000, 1, 1, 0, 0, 0))
            deflate = os.path.splitext(n)[1].lower() in DEFLATE
            info.compress_type = zipfile.ZIP_DEFLATED if deflate else zipfile.ZIP_STORED
            z.writestr(info, read(n), compresslevel=9)


def main(out, root, maps, dirs):
    def read(n):
        with open(os.path.join(root, n), 'rb') as f:
            return f.read()
    write(out, names(root, maps, dirs), read)


if __name__ == '__main__':
    main(sys.argv[1], sys.argv[2], sys.argv[3], sys.argv[4:])
