# Vista de cima da placa na caixinha (sem as tampinhas), com as cotas da tela centrada. Só para olhar.
import os
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFont

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
import make_case as c  # noqa: E402

out = sys.argv[1]
os.makedirs(out, exist_ok=True)
pcb = c.pcb_model()
glass = c.box(c.GLASS_X0, c.GLASS_X0 + c.GLASS_L, -c.GLASS_W / 2, c.GLASS_W / 2, c.PCB_TOP, c.GLASS_TOP)
active = c.box(c.GLASS_CX - 28.8, c.GLASS_CX + 28.8, -21.6, 21.6, c.GLASS_TOP, c.GLASS_TOP + 0.1)
W, H, K = 1200, 720, 10.5
parts = [(c.body(), np.array([0.62, 0.64, 0.66]), (0, 0, 0)), (pcb, np.array([0.10, 0.42, 0.32]), (0, 0, 0)),
         (glass, np.array([0.07, 0.07, 0.08]), (0, 0, 0)), (active, np.array([0.18, 0.35, 0.62]), (0, 0, 0))]
path = os.path.join(out, 'cotas_vista_de_cima.png')
c.render(parts, path, 90, -90, width=W, height=H, scale=K)

img = Image.open(path).convert('RGB')
d = ImageDraw.Draw(img)
try:
    font = ImageFont.truetype('C:/Program Files/Android/Android Studio/jbr/lib/fonts/Inter-SemiBold.otf', 17)
except OSError:
    font = ImageFont.load_default()
X = lambda x: W / 2 + x * K
Y = lambda y: H / 2 - y * K
INK = (20, 20, 20)


def dim(x0, x1, y, label, up=True):
    d.line([(X(x0), Y(y)), (X(x1), Y(y))], fill=INK, width=2)
    for x in (x0, x1):
        d.line([(X(x), Y(y) - 7), (X(x), Y(y) + 7)], fill=INK, width=2)
    w = d.textlength(label, font=font)
    d.text(((X(x0) + X(x1)) / 2 - w / 2, Y(y) - (26 if up else -8)), label, fill=INK, font=font)


half = c.PCB_L / 2
y_top, y_bot = c.OUT_W / 2 + 3.2, -(c.OUT_W / 2 + 3.2)
dim(-half, c.GLASS_X0, y_top, '%.2f' % c.TAB)
dim(c.GLASS_X0, c.GLASS_X0 + c.GLASS_L, y_top, 'tela %.1f' % c.GLASS_L)
dim(c.GLASS_X0 + c.GLASS_L, half, y_top, '%.2f' % c.TAB)
dim(c.SPACE_X0, c.SPACE_X1, y_bot, 'vão da tela %.1f' % c.SPACE_L, up=False)
d.line([(X(0), Y(c.OUT_W / 2 + 0.5)), (X(0), Y(-c.OUT_W / 2 - 0.5))], fill=(200, 40, 40), width=1)
img.save(path)
print('ok')
