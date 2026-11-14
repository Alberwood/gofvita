import sys,re,collections,json; sys.path.insert(0,'rebase')
from rules import *
pool = {}   # endereco do pool -> {'ldr','adr'}
rx_ldr=re.compile(r'^\s+([0-9a-f]+):.*?\tldr\t\w+, \[pc, #(0x[0-9a-f]+|\d+)\]')
rx_add=re.compile(r'^\s+([0-9a-f]+):.*?\tadd\t\w+, pc, #(0x[0-9a-f]+|\d+)')
lines=0
for l in open('dis_ios.txt'):
    m=rx_ldr.match(l)
    if m:
        a=int(m.group(1),16); imm=int(m.group(2),0); pool.setdefault(((a+4)&~3)+imm,set()).add('ldr'); continue
    m=rx_add.match(l)
    if m:
        a=int(m.group(1),16); imm=int(m.group(2),0); pool.setdefault(((a+4)&~3)+imm,set()).add('adr')
print('pools unicos:',len(pool), 'por adr:',sum(1 for v in pool.values() if 'adr' in v))
ptrs=[];review=[];cl=collections.Counter()
for pa,how in sorted(pool.items()):
    v=rd32(pa)
    if not(LO<=v<=HI): continue
    k,strong=target_kind(v)
    cl[(k,strong)]+=1
    (ptrs if strong or (k=='interior_dados') else review).append((pa,v,k,sorted(how)))
print(cl)
print('texto: ponteiros',len(ptrs),'revisar',len(review))
# stubs ARM: palavra em +8 de cada stub de 12 bytes
sg,ad,sz,off,fl=SECS['__symbol_stub4']
stubs=[(ad+12*i+8, rd32(ad+12*i+8)) for i in range(sz//12)]
print('stubs',len(stubs), all(sec_of(v)=='__la_symbol_ptr' for a,v in stubs))
json.dump({'ptr':ptrs,'review':review,'stubs':stubs},open('rebase/text_result.json','w'))
c2=collections.Counter(k for a,v,k,h in review); print(c2)
