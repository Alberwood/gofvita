import sys,re,collections,json; sys.path.insert(0,'rebase')
from rules import *
SKIP = {'__text','__symbol_stub4','__cstring','__objc_methname','__objc_methtype','__objc_classname','__dyld','__bss','__common'}
ptrs=[]; review=[]
for n,(sg,ad,sz,off,fl) in SECS.items():
    if n in SKIP: continue
    for a in range(ad, ad+sz-3, 4):
        if a in EXTREL: continue
        v=rd32(a)
        if not (LO<=v<=HI): continue
        if data_is_pointer(n,v): ptrs.append((a,v,n))
        elif n not in('__gcc_except_tab',): review.append((a,v,n,target_kind(v)[0]))
print('dados: ponteiros',len(ptrs),'revisar',len(review))
c=collections.Counter((n,k) for a,v,n,k in review); print(c)
json.dump({'ptr':ptrs,'review':review},open('rebase/data_result.json','w'))
