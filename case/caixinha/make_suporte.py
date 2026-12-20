"""Suporte para o case EM PÉ: um pé pequeno com 2 hastes que entram em 2 furos na borda de baixo do case (a de y negativo,
o lado de baixo da tela) e são coladas. Sem parafuso: o pé vai colado com fita dupla-face; a frente dele não passa da frente do case.
Uso: python make_suporte.py <pasta de saída>."""
import os, sys
import numpy as np
import trimesh
import make_case as mc

CASE_T = mc.CASE_FRONT + mc.BASE_MIN        # espessura do case: da face de colar à frente
PLATE_T = 3.0                              # espessura do pé
LENGTH = 40.0                              # comprimento do pé (em X); as hastes ficam em x = +-12
REAR_EXTRA = 22.0                          # quanto o pé vai para trás do case (atrás da face de colar do case)
AXIS_FROM_BACK = mc.BASE_MIN + mc.PIN_Z    # a haste fica a esta distância da face de colar do case
Y_FRONT = -(CASE_T - AXIS_FROM_BACK)       # a frente do case (lado da tela), no eixo y do suporte (negativo = tela)
Y_BACK = AXIS_FROM_BACK

def stand():
    """Pé liso para colar com fita dupla-face: a frente fica rente à frente do case (não passa dela) e o pé vai para trás,
    onde dá base larga contra o tombo para a frente (a moldura é o lado pesado)."""
    y0, y1 = Y_FRONT, Y_BACK + REAR_EXTRA
    plate = mc.rrect(LENGTH, y1 - y0, 3.0, 0, PLATE_T)
    plate.apply_translation([0, (y0 + y1) / 2, 0])
    pins = [mc.post(sx * mc.PIN_X, 0, PLATE_T - 0.5, PLATE_T + mc.PIN_LEN, mc.PIN_D) for sx in (-1, 1)]
    return mc.union([plate] + pins)

def case_in_stand(mesh):
    """O case de pé: a borda de baixo (y negativo) sobre o pé, a tela virada para o lado negativo de y."""
    m = mc.to_world(mesh)
    t = np.array([[1, 0, 0, 0], [0, 0, -1, AXIS_FROM_BACK], [0, 1, 0, mc.OUT_W / 2 + PLATE_T], [0, 0, 0, 1.0]])
    m.apply_transform(t)
    return m

if __name__ == '__main__':
    out = sys.argv[1]
    os.makedirs(out, exist_ok=True)
    s = stand()
    s.export(os.path.join(out, 'suporte.stl'))
    b, f = case_in_stand(mc.base()), case_in_stand(mc.bezel())
    pcb, glass = case_in_stand(mc.pcb_model()), case_in_stand(mc.glass_model())
    z = (0, -8, -28)   # só para centrar a vista
    dash = mc.box(-80, 80, -50, 70, -4, 0)
    cols = dict(sup=np.array([0.45, 0.46, 0.48]), base=np.array([0.30, 0.31, 0.33]), bez=np.array([0.62, 0.64, 0.66]),
                pcb=np.array([0.10, 0.42, 0.32]), glass=np.array([0.12, 0.13, 0.14]), dash=np.array([0.80, 0.80, 0.78]))
    parts = [(s, cols['sup'], z), (b, cols['base'], z), (f, cols['bez'], z), (pcb, cols['pcb'], z), (glass, cols['glass'], z), (dash, cols['dash'], z)]
    mc.render(parts, os.path.join(out, 'previa_suporte_em_pe.png'), 22, -50, scale=8.5)
    mc.render(parts, os.path.join(out, 'previa_suporte_lado.png'), 0, 0, scale=9)
    # o pé com o case levantado, para ver as hastes entrando nos furos
    up = (0, -8, -28 + 22)
    mc.render([(s, cols['sup'], z), (b, cols['base'], up), (f, cols['bez'], up), (dash, cols['dash'], z)],
              os.path.join(out, 'previa_suporte_hastes.png'), 20, -35, scale=8.5)
    print('suporte: %.1f x %.1f x %.1f mm, estanque %s' % (*s.extents, s.is_watertight))
    print('suporte x case (tem que ser 0): %.2f / %.2f mm3' % (mc.overlap(s, b), mc.overlap(s, f)))
    print('hastes: D%.1f x %.1f mm, furo D%.1f x %.1f mm' % (mc.PIN_D, mc.PIN_LEN, mc.PIN_D + mc.PIN_BORE_CLEAR, mc.PIN_LEN + 0.4))
