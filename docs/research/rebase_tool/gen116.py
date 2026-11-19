import sys,struct,bisect,collections; sys.path.insert(0,'.'); from macho import *
path=sys.argv[1]; sub=int(sys.argv[2]); out=sys.argv[3]
I=Img(path,sub); LO=0x1000; HI=I.hi
fs=sorted(set(I.funcstarts())); starts=[x&~1 for x in fs]; thumb={x&~1:(x&1) for x in fs}
starts_set=set(starts)
secs={s['name']:s for s in I.secl}
def sec(a): return I.sec_of(a)
binds=I.binds('bind')+I.binds('lazy')+I.binds('weak')
bound={b[0] for b in binds}
text=secs['__text']
def fn_of(a):
    i=bisect.bisect_right(starts,a)-1
    return (starts[i], starts[i+1] if i+1<len(starts) else text['addr']+text['size']) if i>=0 else None
rebase=set(); amb=collections.Counter(); notes=[]
def inr(v): return LO<=v<HI
def classify_target(v,fn=None):
    """returns True if pointer"""
    s=sec(v&~1) if True else None
    if s is None: return False
    if s=='__text':
        if v in starts_set or (v&1 and (v-1) in starts_set): return True
        if fn and fn[0]<=v<fn[1]: return True
        return False
    if s in('__stub_helper','__symbolstub1'): return True
    return True
CODE=('__text','__stub_helper','__symbolstub1')
# 1) data / const sections by structure
for s in I.secl:
    n=s['name']; a0=s['addr']; z=s['size']
    if s['seg']=='__TEXT': continue
    if s['seg']=='__DATA' and n in('__bss','__common','__objc_ivar','__objc_imageinfo','__program_vars'): continue
    if n in CODE or n in('__cstring','__objc_methname','__objc_classname','__objc_methtype','__ustring'): continue
    for a in range(a0,a0+z-3,4):
        if a in bound: continue
        v=I.rd32(a)
        if v is None or not inr(v): continue
        if n=='__cfstring':
            if (a-a0)%16!=8: continue
        elif n in('__const','__data','__gcc_except_tab'):
            if not classify_target(v): amb[n]+=1; continue
        elif n=='__nl_symbol_ptr' or n=='__lazy_symbol':
            pass
        rebase.add(a)
# 2) code literal pools
abs_ex=[];ldr_arm=0;ldr_th=0;tbl=0
def scan_arm(a0,a1,fn):
    global ldr_arm,tbl
    a=a0
    while a+4<=a1:
        w=I.rd32(a)
        if (w&0x0F7F0000)==0x051F0000:
            imm=w&0xfff; p=a+8+(imm if w&0x800000 else -imm)
            if (w>>12)&15!=15 or True:
                v=I.rd32(p)
                if v is not None and inr(v) and p not in bound:
                    rd=(w>>12)&15; pic=False
                    for k in range(1,40):
                        x=I.rd32(a+4*k)
                        if x is None or a+4*k>=a1: break
                        if ((x&0x0FE00010)==0x00800000 and ((x>>16)&15)==15 and (x&15)==rd) or ((x&0x0E000010)==0x06000000 and ((x>>16)&15)==15 and (x&15)==rd): pic=True;break
                        if ((x>>12)&15)==rd and (x&0x0C000000)!=0x04000000 and False: break
                    if pic: amb['pic_rel']+=1
                    elif classify_target(v,fn): rebase.add(p); ldr_arm+=1; abs_ex.append((a,p,v))
                    else: amb['pool_arm_text']+=1
        # ldr pc,[pc,rm,lsl#2]
        if (w&0x0FFFFFF0)==0x079FF100 or (w&0x0FFFFFF0)==0x079FF100:
            t=a+8
            while t<a1:
                v=I.rd32(t)
                if v is not None and fn and fn[0]<=v<fn[1]: rebase.add(t); tbl+=1; t+=4
                else: break
        a+=4
def scan_thumb(a0,a1,fn):
    global ldr_th
    a=a0
    while a+2<=a1:
        h=struct.unpack('<H',I.m[I.va2off(a):I.va2off(a)+2])[0]
        if (h&0xF800)==0x4800:
            p=((a+4)&~3)+(h&0xff)*4; v=I.rd32(p)
            if v is not None and inr(v) and p not in bound:
                if classify_target(v,fn): rebase.add(p); ldr_th+=1
                else: amb['pool_thumb_text']+=1
        a+=2
bad=0
for i,st in enumerate(starts):
    en=starts[i+1] if i+1<len(starts) else text['addr']+text['size']
    fn=(st,en)
    pass
# code before first function / stubs
pass

rs=sorted(rebase)
open(out+'/rebase_addrs.bin','wb').write(struct.pack('<I',len(rs))+b''.join(struct.pack('<I',a) for a in rs))
per=collections.Counter(sec(a) for a in rs)
print('rebase',len(rs),dict(per)); print('arm pools',ldr_arm,'thumb pools',ldr_th,'switch',tbl,'rejected',dict(amb))
# 3) imports
imp=[];ext=[]
for addr,sym,add,o in sorted(set(binds)):
    n=sec(addr)
    if n in('__lazy_symbol','__nl_symbol_ptr','__program_vars'): imp.append((addr,n,sym))
    else:
        w=I.rd32(addr) or 0
        ext.append((addr,n,sym,add if add else w))
# nl_symbol_ptr entries without bind => local (info only)
nl=secs['__nl_symbol_ptr']; loc=[a for a in range(nl['addr'],nl['addr']+nl['size'],4) if a not in bound]
with open(out+'/import_slots.tsv','w') as f:
    f.write('slot\tsection\tsymbol\n')
    for a,n,s in imp: f.write('0x%x\t%s\t%s\n'%(a,n,s))
    for a in loc: f.write('0x%x\t__nl_symbol_ptr\t(local/abs)\n'%a)
with open(out+'/extern_relocs.tsv','w') as f:
    f.write('addr\tsection\tsymbol\taddend_na_palavra\n')
    for a,n,s,ad in ext: f.write('0x%x\t%s\t%s\t0x%x\n'%(a,n,s,ad&0xffffffff))
print('imports',len(imp),'local nl',len(loc),'externs',len(ext),collections.Counter(n for a,n,s,ad in ext))

for a,p,v in abs_ex[:40]: print(hex(a),hex(p),hex(v),sec(v),hex(I.rd32(a)),hex(I.rd32(a+4)),hex(I.rd32(a+8)))
