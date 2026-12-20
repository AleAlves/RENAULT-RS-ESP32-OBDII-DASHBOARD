# Gera fonts.h, com tudo já suavizado (4 bits de transparência por ponto):
#  - letras: fonte Inter (SIL Open Font License), que vem com o Android Studio;
#  - números: dígitos de LCD de 7 segmentos desenhados aqui, com as bordas de cima e de baixo
#    caindo certinho nas linhas da tela.
import os
import sys
from PIL import Image, ImageDraw, ImageFont, ImageOps

FONTS = 'C:/Program Files/Android/Android Studio/jbr/lib/fonts/'
TEXT = ''.join(chr(c) for c in range(32, 127)) + 'ÁÀÂÃÉÊÍÓÔÕÚÇáàâãéêíóôõúçªº°'
NUMBERS = ' 0123456789,:-+hN'
GEARS = ' 0123456789-N'
SUPER = 8     # amostras por ponto, em cada direção
SLANT = 0.10  # inclinação dos dígitos

# nome, fonte, altura da maiúscula
LETTERS = [('SMALL', 'Inter-SemiBold.otf', 8), ('LABEL', 'Inter-SemiBold.otf', 9)]
# nome, altura, espessura do segmento, largura, fresta, espaço entre dígitos, caracteres.
# (altura - espessura) é par, para o segmento do meio também cair em linhas inteiras.
DIGITS = [
    ('ROW', 26, 4, 14, 1.3, 5, NUMBERS),
    ('BIG', 30, 4, 16, 1.4, 5, NUMBERS),
    ('JUMBO', 41, 5, 22, 1.6, 6, NUMBERS),
    ('GEAR_TALL', 74, 10, 40, 2.8, 10, GEARS),
]

# segmentos de cada caractere: a em cima, b e c à direita, d embaixo, e e f à esquerda, g no meio
SHOWS = {'0': 'abcdef', '1': 'bc', '2': 'abdeg', '3': 'abcdg', '4': 'bcfg', '5': 'acdfg', '6': 'acdefg',
         '7': 'abc', '8': 'abcdefg', '9': 'abcdfg', '-': '', '+': '', 'h': 'cefg', 'N': '', ' ': ''}


N_WIDE = 1.2


def segments(h, t, w, gap):
    s = gap * 0.707  # quanto cada lado recua do corte em 45 graus
    m = h / 2
    return {
        'a': [(s, 0), (w - s, 0), (w - t - s, t), (t + s, t)],
        'b': [(w, s), (w, m - s), (w - t / 2, m - s), (w - t, m - t / 2 - s), (w - t, t + s)],
        'c': [(w, m + s), (w, h - s), (w - t, h - t - s), (w - t, m + t / 2 + s), (w - t / 2, m + s)],
        'd': [(t + s, h - t), (w - t - s, h - t), (w - s, h), (s, h)],
        'e': [(0, m + s), (t / 2, m + s), (t, m + t / 2 + s), (t, h - t - s), (0, h - s)],
        'f': [(0, s), (t, t + s), (t, m - t / 2 - s), (t / 2, m - s), (0, m - s)],
        'g': [(t / 2 + s, m), (t + s, m - t / 2), (w - t - s, m - t / 2), (w - t / 2 - s, m), (w - t - s, m + t / 2),
              (t + s, m + t / 2)],
    }


def shapes(c, h, t, w, gap):
    """Os polígonos de um caractere e quanto ele avança (sem o espaço)."""
    if c == ',':  # ponto decimal, como no LCD
        return [[(0, h - t), (t, h - t), (t, h), (0, h)]], t
    if c == ':':
        return [[(0, y), (t, y), (t, y + t), (0, y + t)] for y in (round(h * 0.28 - t / 2), round(h * 0.72 - t / 2))], t
    all_segments = segments(h, t, w, gap)
    out = [all_segments[k] for k in SHOWS[c]]
    if c in '-+':  # o traço vai de lado a lado, senão parece um ponto
        m, k = h / 2, t / 2
        out.append([(0.4, m), (0.4 + k, m - k), (w - 0.4 - k, m - k), (w - 0.4, m), (w - 0.4 - k, m + k), (0.4 + k, m + k)])
    if c == '+':
        x, reach, thin = w / 2, w / 2 - 0.4, t * 0.4
        out.append([(x - thin, h / 2 - reach), (x + thin, h / 2 - reach), (x + thin, h / 2 + reach), (x - thin, h / 2 + reach)])
    if c == 'N':  # inteiro, sem frestas: em pedaços ele não se lê como N
        w = round(w * N_WIDE)
        out.append([(0, 0), (t, 0), (t, h), (0, h)])
        out.append([(w - t, 0), (w, 0), (w, h), (w - t, h)])
        out.append([(0, 0), (t * 1.3, 0), (w, h), (w - t * 1.3, h)])
    return out, w


def pack(image, data):
    pixels, (w, h) = image.load(), image.size
    for y in range(h):
        for x in range(0, w, 2):
            high = (pixels[x, y] + 8) // 17
            low = (pixels[x + 1, y] + 8) // 17 if x + 1 < w else 0
            data.append(high << 4 | low)


def letter_face(file, cap):
    font = ImageFont.truetype(FONTS + file, cap / 0.727)
    glyphs, data, drop = [], [], 0
    for c in TEXT:
        x0, y0, x1, y1 = font.getbbox(c, anchor='ls') if c != ' ' else (0, 0, 0, 0)
        w, h, offset = x1 - x0, y1 - y0, len(data)
        if w and h:
            image = Image.new('L', (w, h), 0)
            ImageDraw.Draw(image).text((-x0, -y0), c, font=font, fill=255, anchor='ls')
            pack(image, data)
        drop = max(drop, y1)
        glyphs.append((ord(c), w, h, x0, -y0, round(font.getlength(c)), offset))
    return glyphs, data, drop


def digit_face(h, t, w, gap, space, chars):
    glyphs, data = [], []
    for c in chars:
        polygons, advance = shapes(c, h, t, w, gap)
        room = round(w * N_WIDE) + int(h * SLANT) + 2
        big = Image.new('L', (room * SUPER, h * SUPER), 0)
        draw = ImageDraw.Draw(big)
        for points in polygons:
            draw.polygon([((x + (h - y) * SLANT) * SUPER, y * SUPER) for x, y in points], fill=255)
        image = big.resize((room, h), Image.BOX)
        box = image.getbbox()
        offset = len(data)
        if box:
            image = image.crop(box)
            pack(image, data)
            x0, y0, x1, y1 = box
        else:
            x0 = y0 = x1 = y1 = 0
        glyphs.append((ord(c), x1 - x0, y1 - y0, x0, h - y0 if box else 0, advance + space, offset))
    return glyphs, data, 0


def wordmark_face(height=20):
    """A marca RENAULT SPORT (tools/renault_sport.png, preto sobre branco) como uma imagem só: caractere 1."""
    logo = Image.open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'renault_sport.png')).convert('L')
    ink = ImageOps.invert(logo)
    ink = ink.crop(ink.getbbox())
    width = round(ink.width * height / ink.height)
    image = ink.resize((width, height), Image.BOX)  # média da área: borda suave
    data = []
    pack(image, data)
    return [(1, width, height, 0, height, width + 1, 0)], data, 0


out = ['#pragma once', '// Gerado por tools/make_fonts.py. Letras: fonte Inter (SIL Open Font License).',
       '#include <stdint.h>', '',
       'struct Glyph { uint16_t code; uint8_t w, h; int8_t left, top; uint8_t advance; uint32_t offset; };',
       'struct Face { const Glyph *glyphs; const uint8_t *alpha; uint16_t count; uint8_t cap, drop; };', '']
faces = [(name, cap, letter_face(file, cap)) for name, file, cap in LETTERS]
faces.append(('WORDMARK', 20, wordmark_face()))
faces += [(name, h, digit_face(h, t, w, gap, space, chars)) for name, h, t, w, gap, space, chars in DIGITS]
for name, cap, (glyphs, data, drop) in faces:
    out.append('static const Glyph %s_GLYPHS[] = {%s};' % (name, ','.join('{%d,%d,%d,%d,%d,%d,%d}' % g for g in glyphs)))
    out.append('static const uint8_t %s_ALPHA[] = {%s};' % (name, ','.join(map(str, data))))
    out.append('static const Face %s = {%s_GLYPHS, %s_ALPHA, %d, %d, %d};' % (name, name, name, len(glyphs), cap, drop))
    out.append('')
    print(name, len(data), 'bytes', file=sys.stderr)
open(sys.argv[1], 'w', encoding='utf-8', newline='\n').write('\n'.join(out))
