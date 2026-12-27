import os
import cv2
import numpy as np
from PIL import Image

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../packages/misc')
LINKS = {'qr_discord.png': 'https://discord.gg/wHPg65RsWU', 'qr_site.png': 'https://ddgl.pro'}

for name, link in LINKS.items():
    params = cv2.QRCodeEncoder_Params()
    params.correction_level = cv2.QRCodeEncoder_CORRECT_LEVEL_M
    code = cv2.QRCodeEncoder_create(params).encode(link)
    dark = np.argwhere(code == 0)
    (top, left), (bottom, right) = dark.min(0), dark.max(0)
    code = np.pad(code[top:bottom + 1, left:right + 1], 4, constant_values=255)
    scale = 512 // len(code)
    code = code.repeat(scale, 0).repeat(scale, 1)
    rest = 512 - len(code)
    code = np.pad(code, (rest // 2, rest - rest // 2), constant_values=255)
    assert cv2.QRCodeDetector().detectAndDecode(code)[0] == link
    Image.fromarray(code).convert('RGB').save(os.path.join(OUT, name), optimize=True)
    print(name, link, code.shape, (right - left + 1))
