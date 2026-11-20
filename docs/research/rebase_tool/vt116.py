import sys,re,struct; sys.path.insert(0,'.'); from macho import *
def segva(I,off):
    for n,vm,vs,fo,fs in I.segs:
        if fo<=off<fo+fs and n!='__LINKEDIT': return vm+off-fo
def find_vt(I,name):
    pat=(str(len(name))+name).encode()+b'\0'; m=bytes(I.m); res=[]
    for mm in re.finditer(re.escape(pat),m):
        sva=segva(I,mm.start())
        if sva is None: continue
        # typeinfo: word == sva
        for s in I.secl:
            if s['seg']!='__DATA' or s['name'] in('__bss','__common'): continue
            for a in range(s['addr'],s['addr']+s['size']-3,4):
                if I.rd32(a)==sva:
                    ti=a-4
                    # vtable: word == ti
                    for s2 in I.secl:
                        if s2['seg']!='__DATA' or s2['name'] in('__bss','__common'): continue
                        for b in range(s2['addr'],s2['addr']+s2['size']-3,4):
                            if I.rd32(b)==ti: res.append((hex(ti),hex(b+4)))
    return res
if __name__=='__main__':
    I=Img(sys.argv[1],int(sys.argv[2]))
    for n in sys.argv[3:]: print(n,find_vt(I,n))
