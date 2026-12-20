# Prévia da caixinha com a placa dentro: montado, explodido e em corte. Só para olhar, não gera peças.
import os
import sys

import numpy as np

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
import make_case as c  # noqa: E402

OUT = sys.argv[1]
os.makedirs(OUT, exist_ok=True)

# a placa: só o que o usuário mediu, mais a USB-C no lado dele (meio da altura, atrás da placa)
pcb = c.pcb_model()
glass = c.box(c.GLASS_X0, c.GLASS_X0 + c.GLASS_L, -c.GLASS_W / 2, c.GLASS_W / 2, c.PCB_TOP, c.GLASS_TOP)
ACTIVE_L, ACTIVE_W = 57.6, 43.2
active = c.box(c.GLASS_CX - ACTIVE_L / 2, c.GLASS_CX + ACTIVE_L / 2, -ACTIVE_W / 2, ACTIVE_W / 2, c.GLASS_TOP, c.GLASS_TOP + 0.1)
usb_z = c.POST_Z - c.USB_BELOW_PCB
usb = c.stadium(c.PCB_L / 2 - 6.2, c.PCB_L / 2 + 0.4, c.USB_Y, usb_z, c.RECEPTACLE_W, c.RECEPTACLE_H)  # a tomada
plug = c.union([c.stadium(c.PCB_L / 2 + 0.4, c.PCB_L / 2 + 16, c.USB_Y, usb_z, c.PLUG_W, c.PLUG_H),
                c.stadium(c.PCB_L / 2 - 6.0, c.PCB_L / 2 + 0.5, c.USB_Y, usb_z, c.RECEPTACLE_W - 0.6, c.RECEPTACLE_H - 0.7)])  # capinha e metal
body, lid = c.body(), c.lid()

PCB_C, GLASS_C, ACTIVE_C, USB_C = (np.array(v) for v in ([0.10, 0.42, 0.32], [0.07, 0.07, 0.08], [0.18, 0.35, 0.62], [0.82, 0.83, 0.85]))
PLUG_C = np.array([0.16, 0.17, 0.20])
BODY_C, LID_C = np.array([0.62, 0.64, 0.66]), np.array([0.22, 0.23, 0.25])


def parts(lift_board=0.0, lift_lid=0.0, with_plug=False):
    b = (0, 0, lift_board)
    return [(body, BODY_C, (0, 0, 0)), (pcb, PCB_C, b), (glass, GLASS_C, b), (active, ACTIVE_C, b), (usb, USB_C, b), (lid, LID_C, (0, 0, lift_lid))] + ([(plug, PLUG_C, b)] if with_plug else [])


def half(mesh):
    keep = c.box(-200, 200, 0, 200, -50, 200)
    return c.trimesh.boolean.intersection([mesh, keep], engine='manifold')


iso = (35.264, 45)
c.render(parts(), os.path.join(OUT, 'placa_montado.png'), *iso, height=700)
c.render(parts(-14, -28), os.path.join(OUT, 'placa_explodido.png'), *iso, scale=6.4, height=900)
c.render(parts(), os.path.join(OUT, 'placa_traseira.png'), -35.264, 45, height=700)
side = [p for p in parts(with_plug=True) if p[0] is not lid]
c.render(side, os.path.join(OUT, 'usb_vista_lateral.png'), 0, 0, scale=19, height=520)
c.render(parts(with_plug=True), os.path.join(OUT, 'usb_com_plugue.png'), 24, 35, scale=8.5, height=720)
cut_parts = [(half(m), col, sh) for m, col, sh in parts()]
c.render(cut_parts, os.path.join(OUT, 'placa_corte.png'), 0, -90, scale=11, height=420)
print('ok')
