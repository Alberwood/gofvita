import re, struct, collections, json, sys
sys.path.insert(0,'rebase')
from img import *
# 1) candidatos em secoes de dados (tudo exceto __text, __symbol_stub4, strings)
SKIP = {'__text','__symbol_stub4','__cstring','__objc_methname','__objc_methtype','__objc_classname','__dyld','__bss','__common'}
cands = {}   # addr_da_palavra -> (valor, secao)
for n,(sg,ad,sz,off,fl) in SECS.items():
    if n in SKIP: continue
    for a in range(ad, ad+sz-3, 4):
        if a in EXTREL: continue
        v = rd32(a)
        if LO <= v < HI+1: cands[a] = (v, n)
print('palavras de dados candidatas:', len(cands), 'extrel puladas:', sum(1 for a in EXTREL if sec_of(a) not in SKIP))
def classify(v):
    a = v & ~1
    if a in SYMS: return 'sym'
    if v in STRALL: return 'str'
    s = sec_of(a)
    return 'int:'+(s or '?')
cl = collections.Counter(); amb = collections.defaultdict(list)
for a,(v,n) in cands.items():
    c = classify(v); cl[(n,c.split(':')[0])]+=1
    if c.startswith('int'): amb[n].append((a,v))
for k,v in sorted(cl.items()): print(k,v)
print({n:len(x) for n,x in amb.items()})
json.dump({hex(a):[hex(v),n] for a,(v,n) in cands.items()}, open('rebase/data_cands.json','w'))
