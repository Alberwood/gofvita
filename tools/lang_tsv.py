#!/usr/bin/env python3
"""Converte entre os arquivos .lang do jogo e planilhas TSV editaveis (tr/<idioma>.tsv).

  lang_tsv.py export <idioma>   data/<idioma>.lang (+ data/tail116_<idioma>.lang) -> tr/<idioma>.tsv
  lang_tsv.py build  <idioma>   tr/<idioma>.tsv -> data/<idioma>.lang (675 textos) e data/tail116_<idioma>.lang (17 textos)
  lang_tsv.py check  <idioma>   confere que o TSV gera exatamente os .lang que estao em data/

TSV: uma linha por texto, "indice<TAB>texto"; no texto, quebra de linha = \\n, tabulacao = \\t, barra = \\\\.
Indices 0..674 = gb.lang das duas versoes (mesma ordem do ingles); 675..691 = os 17 textos que so a 1.1.6 usa (fim do gb.lang dela).
Run from the project root. / Execute na raiz do projeto.
"""
import os, sys

N_BASE, N_TAIL = 675, 17

def read_lang(path):
    d = open(path, 'rb').read(); i = 0; out = []
    while i + 2 <= len(d):
        n = int.from_bytes(d[i:i+2], 'big'); i += 2
        out.append(d[i:i+n].decode('utf-8')); i += n
    assert i == len(d), 'arquivo truncado: ' + path
    return out

def write_lang(path, texts):
    open(path, 'wb').write(b''.join(len(t.encode()).to_bytes(2, 'big') + t.encode() for t in texts))

def esc(s): return s.replace('\\', '\\\\').replace('\t', '\\t').replace('\n', '\\n')
def unesc(s):
    o = []; i = 0
    while i < len(s):
        c = s[i]
        if c == '\\' and i + 1 < len(s):
            o.append({'n': '\n', 't': '\t', '\\': '\\'}.get(s[i+1], s[i+1])); i += 2
        else: o.append(c); i += 1
    return ''.join(o)

def load_tsv(path):
    rows = {}
    for ln in open(path, encoding='utf-8').read().split('\n'):
        if not ln.strip(): continue
        k, t = ln.split('\t', 1); rows[int(k)] = unesc(t)
    assert sorted(rows) == list(range(N_BASE + N_TAIL)), 'o TSV precisa ter os indices 0..%d, sem faltas' % (N_BASE + N_TAIL - 1)
    return [rows[i] for i in range(N_BASE + N_TAIL)]

def main():
    if len(sys.argv) != 3 or sys.argv[1] not in ('export', 'build', 'check'): sys.exit(__doc__)
    cmd, lang = sys.argv[1:]
    base, tail, tsv = 'data/%s.lang' % lang, 'data/tail116_%s.lang' % lang, 'tr/%s.tsv' % lang
    if cmd == 'export':
        a, b = read_lang(base), read_lang(tail)
        assert len(a) == N_BASE and len(b) == N_TAIL, (len(a), len(b))
        os.makedirs('tr', exist_ok=True)
        open(tsv, 'w', encoding='utf-8').write(''.join('%d\t%s\n' % (i, esc(t)) for i, t in enumerate(a + b)))
    else:
        t = load_tsv(tsv)
        if cmd == 'build': write_lang(base, t[:N_BASE]); write_lang(tail, t[N_BASE:])
        else:
            tmp = '/tmp/_chk_%s' % lang; write_lang(tmp + '.a', t[:N_BASE]); write_lang(tmp + '.b', t[N_BASE:])
            ok = open(tmp + '.a', 'rb').read() == open(base, 'rb').read() and open(tmp + '.b', 'rb').read() == open(tail, 'rb').read()
            print(lang, 'ok' if ok else 'DIFERENTE'); sys.exit(0 if ok else 1)

if __name__ == '__main__': main()
