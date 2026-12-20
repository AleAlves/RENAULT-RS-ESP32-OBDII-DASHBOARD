# Gera um visualizador 3D (um .html sozinho, sem internet) da caixinha com a placa. Só para olhar.
import base64
import os
import sys

import numpy as np

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
import make_case as c  # noqa: E402

out = sys.argv[1]
pcb = c.pcb_model()
glass = c.box(c.GLASS_X0, c.GLASS_X0 + c.GLASS_L, -c.GLASS_W / 2, c.GLASS_W / 2, c.PCB_TOP, c.GLASS_TOP)
active = c.box(c.GLASS_CX - 28.8, c.GLASS_CX + 28.8, -21.6, 21.6, c.GLASS_TOP, c.GLASS_TOP + 0.1)
usb = c.stadium(c.PCB_L / 2 - 6.2, c.PCB_L / 2 + 0.4, c.USB_Y, c.POST_Z - c.USB_BELOW_PCB, c.RECEPTACLE_W, c.RECEPTACLE_H)

# nome, malha, cor, grupo (0 corpo, 1 placa e tela, 2 tampa de trás)
layers = [('corpo', c.body(), (0.62, 0.64, 0.66), 0), ('placa', pcb, (0.10, 0.42, 0.32), 1),
          ('vidro', glass, (0.07, 0.07, 0.08), 1), ('area', active, (0.18, 0.35, 0.62), 1),
          ('usb', usb, (0.82, 0.83, 0.85), 1), ('tampa', c.lid(), (0.22, 0.23, 0.25), 2)]
js = []
for name, mesh, col, grp in layers:
    data = base64.b64encode(mesh.triangles.astype('<f4').tobytes()).decode()
    js.append('{n:"%s",c:[%s],g:%d,d:"%s"}' % (name, ','.join(str(v) for v in col), grp, data))

html = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'viewer_template.html'), encoding='utf-8').read()
html = html.replace('/*LAYERS*/', '[' + ','.join(js) + ']').replace('/*LIFT_BOARD*/', '-14').replace('/*LIFT_LID*/', '-28')
open(out, 'w', encoding='utf-8').write(html)
print('ok', os.path.getsize(out) // 1024, 'KB')
