# Gabarito do case do painel do Sandero: peças pequenas para provar NA PLACA o que hoje é palpite.
# Uso: python make_gabarito.py <pasta de saída>
# Escreve gabarito_placa.stl, gabarito_encaixe.stl e gabarito_janela.stl. Imprima do jeito que estão (já na posição certa).
#
#  gabarito_placa.stl   - base com os 4 apoios e 4 pinos nos furos da placa, a parede do lado oposto, 2 trechos de parede e a parede da ponta com a abertura da USB.
#                         Prova: a placa assenta plana (nada embaixo dos furos)? os furos batem com os pinos (78,5 x 42)?
#                         a placa entra no vão sem forçar? o plugue USB-C passa pela abertura, e onde está cada conector?
#  gabarito_encaixe.stl - 4 blocos com furo de 2,2 / 2,3 / 2,4 / 2,5 mm (1 a 4 risquinhos na lateral). Cada um encaixa num
#                         pino de 2,6 mm da placa do gabarito. Prova: qual aperto prende sem rachar nem ficar frouxo.
#  gabarito_janela.stl  - 3 molduras com janela de folga 0,1 / 0,2 / 0,3 mm (1 a 3 risquinhos). Cada uma desce em volta da
#                         tela já montada na placa. Prova: a folga que fica justa sem raspar.
import os
import sys

import numpy as np
import trimesh

PCB_L, PCB_W, PCB_T = 86.0, 50.0, 1.6
GLASS_L, GLASS_W, LCD_T = 68.8, 49.8, 4.2
HOLE_DX, HOLE_DY = 78.5, 42.0
COMPONENTS_T = 4.2 + 3.0      # espaço atrás da placa, como no case
REAR_GAP = 0.2
FIT = 0.25                    # folga do vão em volta da placa neste teste (o case usa 0,15 se este ficar folgado demais)
WALL = 1.6
FLOOR_T = 2.0
STANDOFF_D, PEG_D = 5.0, 2.6
PEG_UP = 2.6                  # quanto o pino passa da face da frente da placa
SOCKET_DEPTH, SOCKETS = 3.0, (2.2, 2.3, 2.4, 2.5)
WINDOW_CLEARS = (0.1, 0.2, 0.3)
END_OPEN_Y0, END_OPEN_Y1 = -16.95, 4.25   # abertura da ponta, do case de exemplo
END_OPEN_Z_FRONT, END_OPEN_Z_BEHIND = 1.25, 4.65
CORNER_R, SECTIONS = 4.5, 48
HOLES = [(sx * HOLE_DX / 2, sy * HOLE_DY / 2) for sx in (-1, 1) for sy in (-1, 1)]
POST_Z = FLOOR_T + COMPONENTS_T + REAR_GAP   # face de trás da placa
PCB_TOP = POST_Z + PCB_T


def box(x0, x1, y0, y1, z0, z1):
    m = trimesh.creation.box(extents=(x1 - x0, y1 - y0, z1 - z0))
    m.apply_translation(((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2))
    return m


def post(x, y, z0, z1, d):
    m = trimesh.creation.cylinder(radius=d / 2, height=z1 - z0, sections=SECTIONS)
    m.apply_translation((x, y, (z0 + z1) / 2))
    return m


def union(parts):
    return trimesh.boolean.union(parts, engine='manifold')


def cut(base, parts):
    return trimesh.boolean.difference([base] + parts, engine='manifold')


def rrect(length, width, r, z0, z1, arc=16):
    pts = []
    for z in (z0, z1):
        for sx, sy in ((1, 1), (-1, 1), (-1, -1), (1, -1)):
            for t in np.linspace(0, np.pi / 2, arc):
                pts.append((sx * (length / 2 - r + r * np.cos(t)), sy * (width / 2 - r + r * np.sin(t)), z))
    return trimesh.convex.convex_hull(np.array(pts))


def placa():
    half_l, half_w = PCB_L / 2 + FIT, PCB_W / 2 + FIT
    plate = rrect(PCB_L + 2 * FIT + 2 * WALL + 6, PCB_W + 2 * FIT + 2 * WALL + 6, CORNER_R, 0, FLOOR_T)
    top = PCB_TOP
    parts = [plate]
    parts += [post(x, y, FLOOR_T - 0.1, POST_Z, STANDOFF_D) for x, y in HOLES]
    parts += [post(x, y, POST_Z - 0.01, PCB_TOP + PEG_UP, PEG_D) for x, y in HOLES]
    parts.append(box(-half_l - WALL, -half_l, -half_w - WALL, half_w + WALL, FLOOR_T - 0.1, top))   # parede do lado oposto à USB
    for sy in (-1, 1):   # e um trecho de 10 mm de parede de cada lado comprido, para o vão da placa ter forma
        y0, y1 = (half_w, half_w + WALL) if sy > 0 else (-half_w - WALL, -half_w)
        parts.append(box(-half_l, -half_l + 10, y0, y1, FLOOR_T - 0.1, top))
    end = box(half_l, half_l + WALL, -half_w - WALL, half_w + WALL, FLOOR_T - 0.1, top)
    opening = box(half_l - 1, half_l + WALL + 1, END_OPEN_Y0, END_OPEN_Y1, POST_Z - END_OPEN_Z_BEHIND, POST_Z + END_OPEN_Z_FRONT)
    return cut(union(parts + [end]), [opening])


def ticks(block, count, x0, x1, y_edge, z0, z1, width=1.0):
    """Risquinhos para saber qual é qual depois de impresso: 'count' sulcos na lateral y_edge."""
    cuts = []
    for k in range(count):
        cx = x0 + (x1 - x0) * (k + 1) / (count + 1)
        cuts.append(box(cx - width / 2, cx + width / 2, y_edge - 0.8, y_edge + 0.8, z0 - 1, z1 + 1))
    return cut(block, cuts)


BLOCK_X, BLOCK_Y = 6.0, 8.0   # o bloco cabe montado na ponta da placa: entre a tela e a borda, sem encostar em nada
RING_W, RING_H = 1.6, 2.4


def block(i, cx=0.0):
    b = rrect(BLOCK_X, BLOCK_Y, 1.2, 0, SOCKET_DEPTH + 2)
    b.apply_translation((cx, 0, 0))
    b = cut(b, [post(cx, 0, -1, SOCKET_DEPTH, SOCKETS[i])])   # furo aberto embaixo, como na moldura
    return ticks(b, i + 1, cx - BLOCK_X / 2, cx + BLOCK_X / 2, BLOCK_Y / 2, 0, SOCKET_DEPTH + 2, width=0.5)


def encaixe():
    return union([block(i, i * 14.0) for i in range(len(SOCKETS))])


def ring(i, cx=0.0):
    c = WINDOW_CLEARS[i]
    inner_l, inner_w = GLASS_L + 2 * c, GLASS_W + 2 * c
    r = cut(rrect(inner_l + 2 * RING_W, inner_w + 2 * RING_W, 3, 0, RING_H),
            [box(-inner_l / 2, inner_l / 2, -inner_w / 2, inner_w / 2, -1, RING_H + 1)])
    r.apply_translation((cx, 0, 0))
    return ticks(r, i + 1, cx - inner_l / 2, cx + inner_l / 2, inner_w / 2 + RING_W, 0, RING_H)


def janela():
    return union([ring(i, i * 80.0) for i in range(len(WINDOW_CLEARS))])


if __name__ == '__main__':
    out = sys.argv[1]
    os.makedirs(out, exist_ok=True)
    for name, mesh in (('gabarito_placa', placa()), ('gabarito_encaixe', encaixe()), ('gabarito_janela', janela())):
        mesh.export(os.path.join(out, name + '.stl'))
        print('%s: %.1f x %.1f x %.1f mm, estanque %s' % (name, *mesh.extents, mesh.is_watertight))
