import sys,re,collections,json,struct; sys.path.insert(0,'rebase')
from rules import *
out={}
# ---------- dados ----------
dr=json.load(open('rebase/data_result.json'))
ptr=set(a for a,v,n in dr['ptr'])
reason=collections.Counter()
for a,v,n in dr['ptr']: reason['dados:'+n]+=1
for a,v,n,k in dr['review']:
    if n in('__data','__const') and k=='interior_dados': ptr.add(a); reason['dados:'+n+':interior']+=1
    elif v==0x1000 and n in('__nl_symbol_ptr','__data'): ptr.add(a); reason['dados:mach_header']+=1
    else: reason['dados:INT_excluido:'+n]+=1
# ---------- texto (pools) ----------
tr=json.load(open('rebase/text_result.json'))
tp=set()
for pa,v,k,h in tr['ptr']:
    if k=='sym' and sec_of(v&~1)=='__text' and (v&1)==0 and v&~1 in THUMB: reason['texto:sym_text_par_excluido']+=1; continue
    tp.add(pa); reason['texto:'+k]+=1
for pa,v,k,h in tr['review']:
    if k=='interior_text' and nearest_sym(pa)==nearest_sym(v&~1) and not v&1:
        tp.add(pa); reason['texto:landing_pad']+=1
    elif k in('interior_outro:__bss','interior_outro:__tconst'):
        tp.add(pa); reason['texto:interior_bss_tconst']+=1
    else: reason['texto:INT_excluido:'+k]+=1
stubs=set(a for a,v in tr['stubs']); reason['stub_pool']=len(stubs)
allp=sorted(ptr|tp|stubs)
assert len(allp)==len(ptr)+len(tp)+len(stubs), 'sobreposicao'
print('TOTAL a rebasear:',len(allp)); 
for k,v in sorted(reason.items()): print(' ',k,v)
open('vita_dossier/rebase_addrs.bin','wb').write(struct.pack('<I',len(allp))+b''.join(struct.pack('<I',a) for a in allp))
json.dump(dict(total=len(allp),dados=len(ptr),texto=len(tp),stubs=len(stubs),reasons=reason),open('vita_dossier/rebase_stats.json','w'),indent=1)
# ---------- verificacao de vazamento: palavras fortes nao incluidas ----------
inc=set(allp); leak=[]
for n,(sg,ad,sz,off,fl) in SECS.items():
    if n in('__cstring','__objc_methname','__objc_methtype','__objc_classname','__dyld','__bss','__common','__gcc_except_tab'): continue
    for a in range(ad,ad+sz-3,4):
        if a in inc or a in EXTREL: continue
        v=rd32(a)
        if not(LO<=v<=HI): continue
        k,strong=target_kind(v)
        if strong and k in('sym','str','cfstring') and n!='__text' and n!='__tconst': leak.append((a,v,n,k))
print('palavras fortes fora da lista (secoes nao-codigo):',len(leak),[(hex(a),hex(v),n) for a,v,n,k in leak[:10]])
