#!/usr/bin/env python3
"""Gera data/glyphs_<nome>.bin com os glifos que a fonte do iOS (main_menu.aei) nao tem, para os textos de um idioma.

  make_glyphs.py --aei main_menu.aei --font FONTE.ttf --lang data/xx.lang [--lang data/tail116_xx.lang ...]
                 --out data/glyphs_xx.bin [--size 12] [--aa] [--ttc-index N]

--aei   o main_menu.aei do IPA (data/textures/main_menu.aei); so e lido para saber quais codigos ja existem (nao e copiado).
--font  qualquer TTF/OTF/TTC com os caracteres do idioma (ex.: Noto Sans CJK JP para japones, Liberation Sans para latim/cirilico).
--size  tamanho da fonte em px. Latim/cirilico: 12 (celula de 14 px, como a fonte original). CJK: 12 (WenQuanYi) ou 16-20.
--aa    com suavizacao (alfa 0-255); sem esta opcao o glifo e de 1 bit (255/0), no estilo da fonte original.
Celula: altura 14; linha de base na linha 11 (maiusculas de 9 px ocupam as linhas 2..10, como os glifos ja incluidos), largura = 3 px de margem a esquerda + tinta + 1 px a direita.
Formato do .bin: ver docs/en/languages-and-fonts.md. Requer Pillow. Depois de gerar, registre o idioma em fontmod.c (ver o guia "Adding a language").
"""
import argparse, struct, sys
from PIL import Image, ImageDraw, ImageFont

BASE, CELL_H = 11, 14

def aei_codes(path):
    d = open(path, 'rb').read()
    assert d[:8] == b'AEimage\0' and d[8] == 1, 'nao e um .aei de textura'
    W, H, nr = struct.unpack('<HHH', d[9:15]); o = 15 + 8 * nr + W * H * 4
    assert struct.unpack('<H', d[o:o+2])[0] == 1, 'sem tabela de fonte'
    n = struct.unpack('<H', d[o+2:o+4])[0]
    return set(struct.unpack('<%dH' % n, d[o+4:o+4+2*n]))

def lang_chars(paths):
    cs = set()
    for p in paths:
        d = open(p, 'rb').read(); i = 0
        while i + 2 <= len(d):
            n = int.from_bytes(d[i:i+2], 'big'); i += 2
            cs.update(ord(c) for c in d[i:i+n].decode('utf-8')); i += n
    return cs

def render(font, ch, aa):
    wide = 3 + int(round(font.getlength(chr(ch)))) + 4
    im = Image.new('L', (wide, CELL_H + 12), 0); dr = ImageDraw.Draw(im)
    dr.fontmode = 'L' if aa else '1'
    dr.text((3, BASE + 6), chr(ch), font=font, fill=255, anchor='ls')      # linha de base em BASE (+6 de folga em cima)
    im = im.crop((0, 6, wide, 6 + CELL_H))
    cols = [x for x in range(wide) if any(im.getpixel((x, y)) for y in range(CELL_H))]
    w = max(cols) + 2 if cols else 5                                       # tinta + 1 px de margem a direita
    im = im.crop((0, 0, w, CELL_H))
    return w, im.tobytes()

def main():
    ap = argparse.ArgumentParser(); ap.add_argument('--aei', required=True); ap.add_argument('--font', required=True)
    ap.add_argument('--lang', action='append', required=True); ap.add_argument('--out', required=True)
    ap.add_argument('--size', type=int, default=12); ap.add_argument('--aa', action='store_true'); ap.add_argument('--ttc-index', type=int, default=0)
    a = ap.parse_args()
    font = ImageFont.truetype(a.font, a.size, index=a.ttc_index)
    need = sorted(c for c in lang_chars(a.lang) - aei_codes(a.aei) if c >= 0x20 and c not in (0x0A, 0x0D))
    out = bytearray(struct.pack('<H', len(need))); empty = []
    for c in need:
        w, px = render(font, c, a.aa)
        if not any(px): empty.append(c)
        out += struct.pack('<HBB', c, w, CELL_H) + px
    open(a.out, 'wb').write(out)
    print('%d glifos -> %s' % (len(need), a.out))
    if empty: print('AVISO: a fonte nao tem estes caracteres:', ' '.join('U+%04X' % c for c in empty), file=sys.stderr)

if __name__ == '__main__': main()
