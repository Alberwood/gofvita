import sys,struct; sys.path.insert(0,'.'); from macho import *
I=Img('../i116a/Payload/GalaxyOnFire.app/GalaxyOnFire',6)
def cs(a):
    o=I.va2off(a); e=I.m.index(b'\0',o); return I.m[o:e].decode('latin1')
def classes():
    s=I.secs['__objc_classlist']; out={}
    for a in range(s['addr'],s['addr']+s['size'],4):
        c=I.rd32(a); ro=I.rd32(c+16)&~3
        name=cs(I.rd32(ro+16)); out[name]=(c,ro)
    return out
def methods(ro):
    ml=I.rd32(ro+20); r=[]
    if ml:
        n=I.rd32(ml+4)
        for i in range(n):
            b=ml+8+12*i; r.append((cs(I.rd32(b)),I.rd32(b+8)))
    return r
if __name__=='__main__':
    C=classes()
    for k in sys.argv[1:]:
        c,ro=C[k]; print(k,hex(c))
        for n,i in methods(ro): print('  ',n,hex(i))
