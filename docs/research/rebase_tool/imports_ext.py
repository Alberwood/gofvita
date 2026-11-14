import sys,struct,json,collections; sys.path.insert(0,'rebase')
from img import *
# tabela de simbolos completa (indice -> nome, tipo)
names=[]
for i in range(st['nsyms']):
    p=st['symoff']+i*12; sx,t,sc,desc,v=struct.unpack('<IBBHI',d[p:p+12])
    names.append((strtab[sx:strtab.index(b'\0',sx)].decode('latin1'),t,sc,desc,v))
ind=[struct.unpack('<I',d[dy['indirectsymoff']+4*i:dy['indirectsymoff']+4*i+4])[0] for i in range(dy['nindirectsyms'])]
rows=[]
for sn in ('__nl_symbol_ptr','__la_symbol_ptr'):
    sg,ad,sz,off,fl=SECS[sn]; res1=int(json.load(open('vita_dossier/macho_structure.json'))['segments'][2]['sections'][[s['name'] for s in json.load(open('vita_dossier/macho_structure.json'))['segments'][2]['sections']].index(sn)]['res1'])
    for i in range(sz//4):
        si=ind[res1+i]
        nm='(local/abs)' if si&0xC0000000 else names[si][0]
        rows.append((hex(ad+4*i),sn,nm))
open('vita_dossier/import_slots.tsv','w').write('slot\tsection\tsymbol\n'+'\n'.join('\t'.join(r) for r in rows)+'\n')
print('slots',len(rows),collections.Counter(r[1] for r in rows)); print(rows[:3],rows[-2:])
# relocs externas
rr=[]
for i in range(dy['nextrel']):
    p=dy['extreloff']+i*8; ra,w=struct.unpack('<II',d[p:p+8]); num=w&0xffffff; ext=(w>>27)&1
    nm=names[num][0] if ext else '(sect %d)'%num
    rr.append((hex(ra),sec_of(ra),nm,hex(rd32(ra))))
open('vita_dossier/extern_relocs.tsv','w').write('addr\tsection\tsymbol\taddend_na_palavra\n'+'\n'.join('\t'.join(map(str,r)) for r in rr)+'\n')
c=collections.Counter((r[2][:28],r[3]) for r in rr); print(c.most_common(10))
