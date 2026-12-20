# Case do painel do Sandero (ESP32-2432S028, tela de 2,8"), v2 "abre pela frente". Medidas em milímetros.
#
# Duas peças, as duas com o MESMO contorno de fora (mesmo raio de canto, mesmo arredondado de borda):
#   BASE    - a peça que fica colada no painel com fita dupla face: a face de baixo é plana e inclinada, em cima dela
#             ficam as paredes, 4 apoios e 4 pinos que passam pelos furos da placa. A placa entra POR CIMA.
#   MOLDURA - a frente, rente ao vidro da tela. Encaixa nos 4 pinos e cobre as pontas da placa. Para abrir, puxa-se a
#             moldura; nada precisa ser descolado do painel.
# Sem parafuso, sem botão, sem tampa de trás, sem degrau, sem ganchos por fora.
# Uso: python make_case.py <pasta de saída>   ->   base.stl (já na posição de imprimir), moldura.stl e previa_*.png
import os
import sys

import numpy as np
import trimesh
from PIL import Image

# ---------- a placa (medidas do dono) ----------
PCB_L, PCB_W = 86.0, 50.0       # comprimento (x) e largura (y)
GLASS_L, GLASS_W = 68.9, 49.9   # o módulo da tela (vidro); o dono mandou aumentar de 68,8 x 49,8 para 68,9 x 49,9
LCD_T, PCB_T = 4.2, 1.6         # tela e placa
EXTRA_DEPTH = 0.0               # fundo a mais atrás da placa (5,0 foi tentado e revertido a pedido do dono)
COMPONENTS_T = 4.2 + 3.0 + EXTRA_DEPTH   # componentes atrás da placa + 3 mm que o dono pediu (não coube com 4,2) + o fundo a mais
HOLE_D = 3.2                    # furo da placa
HOLE_DX, HOLE_DY = 78.5, 42.0   # distância entre os centros dos furos, medida num case que o dono confirmou que encaixa

# ---------- folgas: números que uma P1S repete; o gabarito impresso é que confirma ----------
FIT = 0.15          # folga em volta da placa
SCREEN_CLEAR = 0.2  # folga da janela em volta da tela
REAR_GAP = 0.2      # folga entre os componentes de trás e o piso
FACE_GAP = 0.1      # folga entre a moldura e a face da placa
PEG_D = 2.8         # pino da base: passa folgado no furo de 3,2 da placa
SOCKET_D = 3.0      # furo na moldura: 0,1 mm de folga por lado em volta do pino; o 2,4 (aperto de propósito) ficou apertado demais
                    # impresso, porque o furo sai menor que o modelado e o pino maior. O que prende a moldura é o furo justo impresso
SOCKET_LEAD = 0.6   # entrada em cone na boca do furo, para o pino achar o furo ao descer a moldura
SOCKET_DEPTH = 2.6  # fundo do furo na moldura
PEG_SHORT = 0.4     # o pino para antes do fundo do furo, para a moldura assentar na parede e não no pino
STANDOFF_D = 5.0    # apoio redondo embaixo da placa, em volta de cada furo (ver "palpites" no HANDOVER)

# ---------- o contorno único ----------
WALL = 1.6
CORNER_R = 4.5      # raio dos cantos de fora, o mesmo na base e na moldura
EDGE_R = 1.2        # arredondado da borda de cima da moldura e da borda de baixo da base: o mesmo
POCKET_R = 2.0      # raio dos cantos do vão da placa (a placa tem uns 2,5)
SECTIONS = 48

# ---------- a base de colar ----------
TILT_DEG = 0.0      # caixinha reta: a tela fica paralela ao console (o código ainda aceita uma inclinação, 0 = sem cunha)
BASE_MIN = 2.4      # espessura da base; é também o piso do vão da placa
LDR_W, LDR_H = 4.0, 3.0        # o sensor de luz da placa (medido pelo dono): comprimento em X, largura em Y
LDR_CLEAR = 0.5               # a janela da moldura é maior que o sensor por esta folga em cada medida (ele enxerga em ângulo)
LDR_POS = (-HOLE_DX / 2, -HOLE_DY / 2 + HOLE_D / 2 + 4.0 + LDR_H / 2)   # (x, y) do centro do sensor, tela de frente, USB em +X: lado esquerdo, acima do furo de baixo, a ~4 mm da borda do furo (o dono disse; 4 mm é aproximado)
LDR_SLOT_EXTRA_Y = 2.0        # o furo é uma fenda mais alta em Y: os 4 mm até o furo da placa são aproximados, a fenda cobre o erro
WINDOW_EXTRA_Y = 0.4   # a janela da moldura mais alta (em Y) só ela: o vão em cima/embaixo da tela estava pequeno; o contorno do case não muda
WINDOW_EXTRA_X = -0.2  # janela mais justa em X: 0,1 mm de folga por lado (era 0,2); só a janela, o contorno não muda
ACTIVE_L, ACTIVE_W = 60.0, 44.0   # área útil da tela (medida pelo dono), em X e em Y; a janela da moldura tem este tamanho e esconde a borda morta do vidro
ACTIVE_OFF = (0.0, 0.0)           # deslocamento da área útil em relação ao centro do vidro: supõe-se centrada; se não for, corrija aqui (x, y em mm)
FRONT_T = 1.2        # a frente da moldura passa por cima do vidro: esta é a espessura dela (3 perímetros de 0,4)
GLASS_GAP = 0.1      # folga entre a frente do vidro e a parte de baixo da frente da moldura
HOOD_DEPTH = 16.0     # o capuz contra a luz: quanto avança para a frente da moldura, no alto da aba de trás
HOOD_WALL = 2.4       # espessura das paredes (colado na moldura, sem raia)
HOOD_FLOOR_T = 1.2     # o piso do capuz: uma placa DENTRO das paredes, que preenche o vão até a janela da área útil
HOOD_Y_END = -(GLASS_W / 2 + 1.0)   # onde as laterais e o piso terminam em y: 1 mm além da borda do vidro (a janela termina em -22)
HOOD_END_H = 1.5      # altura da ponta de baixo das laterais
HOOD_TIP_R = HOOD_END_H / 2   # a ponta é redonda
HOOD_BEND_R = 5.0     # raio de fora das curvas onde a aba de trás vira lateral (vista de cima)
LEAD_IN = 1.5       # a janela da moldura abre em funil por trás ("/" e não "|"): cada lado recua isto na face de trás e vai a zero
                    # na frente. Guia a tela para dentro da janela quando a moldura desce sobre ela
# Orelhas de rato (mouse ears) só no STL de imprimir da BASE: é uma placa larga e fina com paredes em volta, e os cantos
# levantam (empenam) da mesa. Quatro discos finos nos cantos seguram a primeira camada; depois de imprimir, arrancam-se.
BRIM_EAR_D, BRIM_EAR_T, BRIM_EAR_INSET = 18.0, 0.4, 3.0   # diâmetro, espessura (2 camadas de 0,2) e recuo do centro em relação ao canto
PIN_D, PIN_LEN = 4.0, 5.0     # as 2 hastes do suporte (de pé): entram num furo na borda de baixo do case e são coladas
PIN_BORE_CLEAR = 0.2          # folga do furo em volta da haste, para a cola
PIN_X = 12.0                  # as hastes ficam em x = +-12
PIN_Z = 3.3                   # altura do eixo, no meio da base e da parede (a face de colar fica em z = -BASE_MIN, o alto da parede em WALL_TOP)
PIN_BOSS_W, PIN_BOSS_DEPTH = 8.4, 4.4   # bloco que engrossa a parede por dentro, para o furo ter fundo
NOTCH_L, NOTCH_H = 8.0, 1.6  # entalhe na borda de cima da moldura, no lado fino, para enfiar a unha e soltá-la

# ---------- a abertura da ponta (USB e o que mais estiver lá) ----------
# Medida num case de exemplo que encaixa na placa: 21,2 mm de largura de y = -16,95 a +4,25, 5,9 mm de altura, de 1,25 mm
# à frente da face de trás da placa até 4,65 mm atrás. Lado e posição exata ainda não conferidos na placa.
END_OPEN_Y0, END_OPEN_Y1 = -16.95, 4.25
END_OPEN_Z_FRONT, END_OPEN_Z_BEHIND = 1.25, 4.65

# ---------- derivados ----------
EXTRA_Y = 10.0   # o dono pediu o case maior em Y (a largura): 10 mm a mais no total, 5 de cada lado da placa
POCKET_L, POCKET_W = PCB_L + 2 * FIT, PCB_W + 2 * FIT + EXTRA_Y
SPACE_L, SPACE_W = GLASS_L + 2 * SCREEN_CLEAR, GLASS_W + 2 * SCREEN_CLEAR   # a janela da tela
OUT_L, OUT_W = POCKET_L + 2 * WALL, SPACE_W + 2 * WALL + EXTRA_Y                       # o contorno único
POST_Z = COMPONENTS_T + REAR_GAP    # face de trás da placa (z = 0 é o piso do vão, no alto da cunha)
PCB_TOP = POST_Z + PCB_T
WALL_TOP = PCB_TOP + FACE_GAP       # onde a base termina e a moldura começa
GLASS_TOP = PCB_TOP + LCD_T         # a frente do case, rente à tela
CASE_FRONT = GLASS_TOP + GLASS_GAP + FRONT_T   # a frente do case: a frente da moldura, por cima do vidro
BEZEL_H = CASE_FRONT - WALL_TOP
POCKET_H = GLASS_TOP + GLASS_GAP - WALL_TOP   # o fundo do vidro na moldura, de onde o vidro encosta até a frente dela
PEG_TOP = WALL_TOP + SOCKET_DEPTH - PEG_SHORT
PCB_CORNER_R = 2.5                  # estimado da foto, só para a prévia e a conferência
TAB = (PCB_L - GLASS_L) / 2
SPACE_X0, SPACE_X1 = -SPACE_L / 2, SPACE_L / 2
HOLES = [(sx * HOLE_DX / 2, sy * HOLE_DY / 2) for sx in (-1, 1) for sy in (-1, 1)]


def box(x0, x1, y0, y1, z0, z1):
    m = trimesh.creation.box(extents=(x1 - x0, y1 - y0, z1 - z0))
    m.apply_translation(((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2))
    return m


def post(x, y, z0, z1, diameter):
    m = trimesh.creation.cylinder(radius=diameter / 2, height=z1 - z0, sections=SECTIONS)
    m.apply_translation((x, y, (z0 + z1) / 2))
    return m


def union(parts):
    return trimesh.boolean.union(parts, engine='manifold')


def cut(base, parts):
    return trimesh.boolean.difference([base] + parts, engine='manifold')


def rrect(length, width, r, z0, z1, arc=16):
    """Prisma de planta retangular com cantos arredondados de raio r (centrado em x e y)."""
    pts = []
    for z in (z0, z1):
        for sx, sy in ((1, 1), (-1, 1), (-1, -1), (1, -1)):
            for t in np.linspace(0, np.pi / 2, arc):
                pts.append((sx * (length / 2 - r + r * np.cos(t)), sy * (width / 2 - r + r * np.sin(t)), z))
    return trimesh.convex.convex_hull(np.array(pts))


def rounded_shell(length, width, height, corner_r, edge_r, steps=8, arc=16):
    """Bloco de cantos arredondados e borda de cima arredondada: o fecho convexo de anéis de pontos, de baixo para cima."""
    rings = [(0.0, corner_r), (height - edge_r, corner_r)]
    for k in range(1, steps + 1):
        a = np.pi / 2 * k / steps
        rings.append((height - edge_r + edge_r * np.sin(a), corner_r - edge_r + edge_r * np.cos(a)))
    pts = []
    for z, r in rings:
        for sx, sy in ((1, 1), (-1, 1), (-1, -1), (1, -1)):
            cx, cy = sx * (length / 2 - corner_r), sy * (width / 2 - corner_r)
            for t in np.linspace(0, np.pi / 2, arc):
                pts.append((cx + r * np.cos(t) * sx, cy + r * np.sin(t) * sy, z))
    return trimesh.convex.convex_hull(np.array(pts))


def pcb_model():
    """A placa (para as prévias e para conferir se cabe): contorno com cantos arredondados e os 4 furos."""
    return cut(rrect(PCB_L, PCB_W, PCB_CORNER_R, POST_Z, PCB_TOP),
               [post(x, y, POST_Z - 1, PCB_TOP + 1, HOLE_D) for x, y in HOLES])


def glass_model():
    return box(-GLASS_L / 2, GLASS_L / 2, -GLASS_W / 2, GLASS_W / 2, PCB_TOP, GLASS_TOP)


def lcd_active_model():
    """A área útil do LCD (a parte que acende, ACTIVE_L x ACTIVE_W), uma folha fina em cima do vidro: só para as prévias, para ver o que a
    moldura e o capuz cobrem e o que deixam à mostra. O que sobra do vidro em volta dela é a borda preta do módulo."""
    return box(ACTIVE_OFF[0] - ACTIVE_L / 2, ACTIVE_OFF[0] + ACTIVE_L / 2, ACTIVE_OFF[1] - ACTIVE_W / 2, ACTIVE_OFF[1] + ACTIVE_W / 2,
               GLASS_TOP, GLASS_TOP + 0.05)


# ---------- a base de colar ----------

def tape_plane_z(y):
    """Altura (no sistema do case) da face de baixo da base, o plano que vai colado no painel."""
    return -(BASE_MIN + np.tan(np.radians(TILT_DEG)) * (y + OUT_W / 2))


def wedge():
    """A cunha: do piso do vão (z = 0) até o plano de colar, com a borda de baixo arredondada (EDGE_R). É o fecho
    convexo de anéis com o contorno do case, então o contorno de fora é o mesmo da moldura."""
    def ring(inset, lift, flat=False, arc=16):
        length, width = OUT_L - 2 * inset, OUT_W - 2 * inset
        r = max(CORNER_R - inset, 0.3)
        pts = []
        for sx, sy in ((1, 1), (-1, 1), (-1, -1), (1, -1)):
            for a in np.linspace(0, np.pi / 2, arc):
                x, y = sx * (length / 2 - r + r * np.cos(a)), sy * (width / 2 - r + r * np.sin(a))
                pts.append((x, y, 0.0 if flat else tape_plane_z(y) + lift))
        return pts
    pts = ring(0, 0, flat=True)
    for b in np.linspace(0, np.pi / 2, 7):
        pts += ring(EDGE_R * (1 - np.cos(b)), EDGE_R * (1 - np.sin(b)))
    return trimesh.convex.convex_hull(np.array(pts))


def base():
    walls = cut(rrect(OUT_L, OUT_W, CORNER_R, -0.2, WALL_TOP), [rrect(POCKET_L, POCKET_W, POCKET_R, -0.01, WALL_TOP + 1)])
    standoffs = [post(x, y, -0.1, POST_Z, STANDOFF_D) for x, y in HOLES]
    pegs = [post(x, y, POST_Z - 0.01, PEG_TOP, PEG_D) for x, y in HOLES]
    # blocos por dentro da parede de baixo (y negativo), no espaço de 5 mm entre a placa e a parede, com o furo das hastes
    boss_y0 = -POCKET_W / 2 - 0.1
    bosses = [box(sx * PIN_X - PIN_BOSS_W / 2, sx * PIN_X + PIN_BOSS_W / 2, boss_y0, -POCKET_W / 2 + PIN_BOSS_DEPTH, -0.2, POST_Z - 0.4)
              for sx in (-1, 1)]
    m = union([walls] + standoffs + pegs + bosses)
    bore_len = PIN_LEN + 0.4
    bores = []
    r = (PIN_D + PIN_BORE_CLEAR) / 2
    y_in, y_out = -OUT_W / 2 + bore_len, -OUT_W / 2 - 1.0   # fundo do furo e fora da parede
    for sx in (-1, 1):
        # furo em gota: o alto vira ponta de 45 graus, assim ele imprime sem suporte (a peça é impressa com a face de colar embaixo)
        prof = [(sx * PIN_X + r * np.cos(a), PIN_Z + r * np.sin(a)) for a in np.linspace(0, 2 * np.pi, 33)[:-1]]
        prof.append((sx * PIN_X, PIN_Z + r * np.sqrt(2)))
        bores.append(trimesh.convex.convex_hull(np.array([(x, y, z) for x, z in prof for y in (y_out, y_in)])))
    end = box(PCB_L / 2, OUT_L / 2 + 1, END_OPEN_Y0, END_OPEN_Y1, POST_Z - END_OPEN_Z_BEHIND, POST_Z + END_OPEN_Z_FRONT)
    return cut(union([cut(m, [end]), wedge()]), bores)


# ---------- a moldura da frente ----------

def socket(x, y):
    """O furo do pino na moldura: cilindro de SOCKET_D e, na boca (face de trás), um cone de 45 graus de SOCKET_LEAD."""
    bore = post(x, y, -1, SOCKET_DEPTH, SOCKET_D)
    r0, r1 = SOCKET_D / 2, SOCKET_D / 2 + SOCKET_LEAD + 1.0   # o cone começa 1 mm fora da face para o corte atravessar limpo
    ring = lambda r, z: [(x + r * np.cos(a), y + r * np.sin(a), z) for a in np.linspace(0, 2 * np.pi, SECTIONS, endpoint=False)]
    cone = trimesh.convex.convex_hull(np.array(ring(r1, -1.0) + ring(r0, SOCKET_LEAD)))
    return union([bore, cone])


def funnel_window():
    """O berço do vidro: do tamanho certo no teto (z = POCKET_H, rente à frente do vidro) e LEAD_IN maior em cada lado na face
    de trás (z = 0). É o fecho convexo de dois retângulos, estendido 1 mm para trás para o corte atravessar limpo; o teto
    fica exato (a frente da moldura, com a janela da área útil, é o que sobra por cima)."""
    def half(z):
        grow = LEAD_IN * (1 - z / POCKET_H)   # linear: LEAD_IN em z = 0, zero em z = POCKET_H
        return (SPACE_L + WINDOW_EXTRA_X) / 2 + grow, (SPACE_W + WINDOW_EXTRA_Y) / 2 + grow
    pts = []
    for z in (-1.0, POCKET_H):
        hx, hy = half(z)
        pts += [(sx * hx, sy * hy, z) for sx in (-1, 1) for sy in (-1, 1)]
    return trimesh.convex.convex_hull(np.array(pts))


def _arc_pts(cx, cy, r, a0, a1, n=20):
    return [(cx + r * np.cos(a), cy + r * np.sin(a)) for a in np.linspace(np.radians(a0), np.radians(a1), n)]


def visor():
    """O capuz contra a luz, numa peça só, para COLAR no alto da moldura (sem raia). As paredes ficam rentes ao vidro (68,9 x 49,9) e o piso, por dentro delas, cobre tudo
    o que não é a área útil: só a janela de 60 x 44 fica aberta. O sensor de luz fica do lado de FORA do capuz, no aro da moldura. As curvas onde a aba de trás
    vira lateral são arredondadas (HOOD_BEND_R). As laterais descem em diagonal reta até uma ponta redonda.
    Feito como a interseção do U visto de cima e do perfil visto de lado. Sistema do case (z = 0 no piso do vão)."""
    zf, ztop = CASE_FRONT, CASE_FRONT + HOOD_DEPTH
    yb = HOOD_Y_END
    xi, yi = GLASS_L / 2, GLASS_W / 2   # as paredes ficam logo fora do vidro: o piso, por dentro delas, cobre o vidro todo
    xo, yo = xi + HOOD_WALL, yi + HOOD_WALL
    R, ri = HOOD_BEND_R, HOOD_BEND_R - HOOD_WALL
    out = [(-xo, yb), (xo, yb)] + _arc_pts(xo - R, yo - R, R, 0, 90) + _arc_pts(-xo + R, yo - R, R, 90, 180)
    inn = [(-xi, yb - 1), (xi, yb - 1)] + _arc_pts(xi - ri, yi - ri, ri, 0, 90) + _arc_pts(-xi + ri, yi - ri, ri, 90, 180)
    prism = lambda pts, za, zb: trimesh.convex.convex_hull(np.array([(x, y, z) for x, y in pts for z in (za, zb)]))
    plan = cut(prism(out, zf, ztop + 1), [prism(inn, zf - 1, ztop + 2)])
    # perfil de lado (convexo): a base reta, a ponta redonda e a diagonal até o alto, que fica em y = yi (a face de dentro da aba)
    tip = _arc_pts(yb + HOOD_TIP_R, zf + HOOD_TIP_R, HOOD_TIP_R, 90, 270, 14)
    prof = tip + [(yi, ztop), (yo, ztop), (yo, zf)]
    side = trimesh.convex.convex_hull(np.array([(x, y, z) for x in (-xo - 1, xo + 1) for y, z in prof]))
    hood = trimesh.boolean.intersection([plan, side], engine='manifold')
    # o piso: só para dentro, no contorno de fora do U (não passa das paredes); cobre o vidro todo e só a janela da área útil fica aberta
    floor = prism(out, zf, zf + HOOD_FLOOR_T)
    window = box(ACTIVE_OFF[0] - ACTIVE_L / 2, ACTIVE_OFF[0] + ACTIVE_L / 2, ACTIVE_OFF[1] - ACTIVE_W / 2, ACTIVE_OFF[1] + ACTIVE_W / 2,
                 zf - 1, ztop + 1)
    return cut(union([hood, floor]), [window])


def visor_print_pose(v):
    """Em pé, como colado: a face de baixo (a de colar) na mesa, as paredes sobem retas e a diagonal é só a borda de cima: não precisa de suporte."""
    m = v.copy()
    m.apply_translation(-m.bounds[0])
    return m


def bezel():
    shell = rounded_shell(OUT_L, OUT_W, BEZEL_H, CORNER_R, EDGE_R)
    pocket = funnel_window()
    # a janela: só a área útil da tela atravessa a frente da moldura
    window = box(ACTIVE_OFF[0] - ACTIVE_L / 2, ACTIVE_OFF[0] + ACTIVE_L / 2, ACTIVE_OFF[1] - ACTIVE_W / 2, ACTIVE_OFF[1] + ACTIVE_W / 2,
                 POCKET_H - 0.05, BEZEL_H + 1)
    sockets = [socket(x, y) for x, y in HOLES]
    notch = box(-NOTCH_L / 2, NOTCH_L / 2, POCKET_W / 2 - 0.01, OUT_W, -1, NOTCH_H)   # na borda de CIMA: de pé, a de baixo fica dentro do suporte
    cutters = [pocket, window, notch] + sockets
    if LDR_POS:   # furo da moldura sobre o sensor de luz; sem ele o AUTO só enxerga o escuro dentro do case
        cutters.append(box(LDR_POS[0] - (LDR_W + LDR_CLEAR) / 2, LDR_POS[0] + (LDR_W + LDR_CLEAR) / 2,
                           LDR_POS[1] - (LDR_H + LDR_CLEAR + LDR_SLOT_EXTRA_Y) / 2, LDR_POS[1] + (LDR_H + LDR_CLEAR + LDR_SLOT_EXTRA_Y) / 2, -1, BEZEL_H + 1))
    m = cut(shell, cutters)
    m.apply_translation([0, 0, WALL_TOP])
    return m


# ---------- posições ----------

def rotated(mesh):
    m = mesh.copy()
    m.apply_transform(trimesh.transformations.rotation_matrix(np.radians(TILT_DEG), [1, 0, 0]))
    return m


def to_print_pose(mesh):
    """A base com o plano de colar deitado na mesa da impressora (z = 0 embaixo)."""
    m = rotated(mesh)
    m.apply_translation([0, 0, -m.bounds[0][2]])
    return m


def with_brim_ears(printed):
    """Soma as orelhas de rato à peça já na posição de imprimir (face de baixo em z = 0), nos 4 cantos da pegada dela."""
    (x0, y0, _), (x1, y1, _) = printed.bounds
    discs = [post(x, y, 0, BRIM_EAR_T, BRIM_EAR_D)
             for x in (x0 + BRIM_EAR_INSET, x1 - BRIM_EAR_INSET) for y in (y0 + BRIM_EAR_INSET, y1 - BRIM_EAR_INSET)]
    return union([printed] + discs)


def to_world(mesh):
    """No painel do carro: o mesmo giro, com o plano de colar em z = 0."""
    m = rotated(mesh)
    y0 = -OUT_W / 2
    drop = y0 * np.sin(np.radians(TILT_DEG)) + tape_plane_z(y0) * np.cos(np.radians(TILT_DEG))
    m.apply_translation([0, 0, -drop])
    return m


def explode(distance):
    """O deslocamento 'para cima do case' no mundo (o case está inclinado)."""
    t = np.radians(TILT_DEG)
    return (0.0, -distance * np.sin(t), distance * np.cos(t))


def overlap(a, b):
    """Volume em comum de duas peças, em mm3 (0 = encostam ou ficam separadas)."""
    common = trimesh.boolean.intersection([a, b], engine='manifold')
    return 0.0 if common.is_empty else common.volume


def render(parts, name, elev, azim, width=1100, height=720, scale=7.2, ss=2):
    """Rasterizador próprio (z-buffer, sombreamento por face): faces planas saem lisas, sem as faixas do matplotlib."""
    el, az = np.radians(elev), np.radians(azim)
    right = np.array([-np.sin(az), np.cos(az), 0.0])
    toward = np.array([np.cos(el) * np.cos(az), np.cos(el) * np.sin(az), np.sin(el)])  # de onde a câmera olha
    up = np.cross(toward, right)
    light = np.array([0.35, -0.45, 0.82])
    light /= np.linalg.norm(light)
    w, h = width * ss, height * ss
    img = np.full((h, w, 3), 255.0)
    zbuf = np.full((h, w), -1e9)
    k = scale * ss
    for mesh, color, shift in parts:
        tri = mesh.triangles + np.array(shift)
        shade = 0.42 + 0.58 * np.clip(mesh.face_normals @ light, 0, 1)
        for t, sh in zip(tri, shade):
            px = (t @ right) * k + w / 2
            py = h / 2 - (t @ up) * k
            pz = t @ toward
            x0, x1 = int(max(px.min(), 0)), int(min(px.max() + 1, w - 1))
            y0, y1 = int(max(py.min(), 0)), int(min(py.max() + 1, h - 1))
            if x1 <= x0 or y1 <= y0:
                continue
            d = (py[1] - py[2]) * (px[0] - px[2]) + (px[2] - px[1]) * (py[0] - py[2])
            if abs(d) < 1e-9:
                continue
            gx, gy = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
            l0 = ((py[1] - py[2]) * (gx - px[2]) + (px[2] - px[1]) * (gy - py[2])) / d
            l1 = ((py[2] - py[0]) * (gx - px[2]) + (px[0] - px[2]) * (gy - py[2])) / d
            l2 = 1 - l0 - l1
            inside = (l0 >= -1e-6) & (l1 >= -1e-6) & (l2 >= -1e-6)
            z = l0 * pz[0] + l1 * pz[1] + l2 * pz[2]
            sub = zbuf[y0:y1 + 1, x0:x1 + 1]
            win = inside & (z > sub)
            sub[win] = z[win]
            img[y0:y1 + 1, x0:x1 + 1][win] = np.clip(np.array(color) * sh, 0, 1) * 255
    small = img.reshape(height, ss, width, ss, 3).mean(axis=(1, 3))
    Image.fromarray(small.astype(np.uint8)).save(name)



def section(mesh, x):
    """A peça cortada em x, ficando o lado de x menor (para ver por dentro, olhando de +x)."""
    return trimesh.boolean.intersection([mesh, box(-200, x, -200, 200, -200, 200)], engine='manifold')


if __name__ == '__main__':
    out = sys.argv[1]
    os.makedirs(out, exist_ok=True)
    b, f, pcb, glass = base(), bezel(), pcb_model(), glass_model()
    to_print_pose(b).export(os.path.join(out, 'base.stl'))   # sem orelhas de rato: se a borda levantar, aba (brim) no fatiador
    f.export(os.path.join(out, 'moldura.stl'))
    visor_print_pose(visor()).export(os.path.join(out, 'capuz.stl'))
    base_c, bezel_c = np.array([0.30, 0.31, 0.33]), np.array([0.62, 0.64, 0.66])
    pcb_c, glass_c, dash_c = np.array([0.10, 0.42, 0.32]), np.array([0.12, 0.13, 0.14]), np.array([0.80, 0.80, 0.78])
    dash = box(-70, 70, -60, 60, -4, 0)
    zero = (0, 0, 0)
    world = [(to_world(b), base_c, zero), (to_world(f), bezel_c, zero), (to_world(pcb), pcb_c, zero),
             (to_world(glass), glass_c, zero), (dash, dash_c, zero)]
    render(world, os.path.join(out, 'previa_iso_montado.png'), 35.264, 45)
    render(world, os.path.join(out, 'previa_perfil.png'), 0, 0, scale=9)
    far = 26.0
    render([(to_world(b), base_c, zero), (to_world(pcb), pcb_c, explode(far * 0.45)), (to_world(glass), glass_c, explode(far * 0.45)),
            (to_world(f), bezel_c, explode(far))], os.path.join(out, 'previa_aberto.png'), 35.264, 45)
    x = HOLE_DX / 2
    render([(to_world(section(m, x)), c, zero) for m, c in ((b, base_c), (f, bezel_c), (pcb, pcb_c), (glass, glass_c))],
           os.path.join(out, 'previa_corte.png'), 0, 0, scale=11)
    pose = to_print_pose(b)
    print('base (posicao de imprimir): %.1f x %.1f x %.1f mm, estanque %s' % (*pose.extents, pose.is_watertight))
    print('moldura: %.1f x %.1f x %.1f mm, estanque %s' % (*f.extents, f.is_watertight))
    print('sobreposicao mm3 (tem que ser 0): base x placa %.2f, moldura x placa %.2f, base x vidro %.2f, moldura x vidro %.2f' %
          (overlap(b, pcb), overlap(f, pcb), overlap(b, glass), overlap(f, glass)))
    print('pino x furo da moldura (folga, tem que ser 0): %.2f mm3' % overlap(b, f))
    print('altura do case montado: %.1f mm; sobre o painel, no lado alto: %.1f mm' % (CASE_FRONT, to_world(f).bounds[1][2]))
