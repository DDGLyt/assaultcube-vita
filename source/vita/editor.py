import os
import sys
from PIL import Image, ImageDraw, ImageFont

TEXTURES = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'packages', 'textures')
NOTE = """PS VITA AND BROWSER PORT
========================
The files in this folder and its subfolders are NOT the original AssaultCube
files. They were made from scratch by the program source/vita/editor.py for the
PS Vita and browser ports and contain no third party material. They are free to
use, change and redistribute for any purpose.
"""


def save(img, name, **kw):
    img.save(os.path.join(TEXTURES, name), **kw)


def checks(name, tints):
    img = Image.new('RGBA', (512, 512))
    d = ImageDraw.Draw(img)
    for y in range(16):
        for x in range(16):
            r, g, b = tints[(x // 8) + 2 * (y // 8)]
            k = 1.08 if (x + y) % 2 else .92
            d.rectangle((x * 32, y * 32, x * 32 + 31, y * 32 + 31), fill=(int(r * k), int(g * k), int(b * k), 255))
    save(img, 'map_editor/%s.png' % name, optimize=True)


def axes():
    img = Image.new('RGB', (192, 192))
    d = ImageDraw.Draw(img)
    font = ImageFont.load_default(15)
    for p in (40, 156):
        d.line((p, 0, p, 191), fill=(110, 110, 110))
        d.line((0, p, 191, p), fill=(110, 110, 110))
    d.rectangle((40, 40, 156, 156), outline=(255, 255, 255), width=2)
    d.rectangle((31, 31, 49, 49), outline=(235, 30, 30), width=2)
    yellow = (250, 230, 70)
    d.line((68, 66, 132, 66), fill=yellow, width=2)
    d.polygon(((132, 60), (144, 66), (132, 72)), fill=yellow)
    d.line((68, 66, 68, 126), fill=yellow, width=2)
    d.polygon(((62, 126), (68, 138), (74, 126)), fill=yellow)
    for text, at in (('N', (98, 16)), ('S', (98, 176)), ('W', (18, 98)), ('E', (176, 98)), ('X', (126, 84)), ('Y', (88, 128))):
        d.text(at, text, fill=yellow, font=font, anchor='mm')
    save(img, 'map_editor/axes.png', optimize=True)


checks('wall', ((128, 125, 108), (124, 120, 116), (112, 108, 104), (108, 106, 98)))
checks('floor', ((104, 114, 130), (100, 112, 114), (98, 102, 114), (94, 102, 102)))
checks('ceil', ((126, 122, 128), (114, 124, 130), (116, 114, 118), (106, 114, 118)))
axes()
for name, colour in (('black', (0, 0, 0)), ('blue', (60, 90, 250)), ('green', (60, 240, 70)), ('red', (245, 75, 75)), ('yellow', (250, 240, 80))):
    save(Image.new('RGB', (32, 32), colour), 'map_editor/marker/%s.png' % name, optimize=True)
save(Image.new('RGB', (32, 32), (0, 0, 0)), 'kurt/klite1.jpg', quality=90)
for folder in ('map_editor', 'kurt'):
    with open(os.path.join(TEXTURES, folder, 'license.txt'), 'w', newline='\n') as f:
        f.write(NOTE)
