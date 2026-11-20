import struct
def uleb(d,i):
    r=0;s=0
    while True:
        c=d[i];i+=1;r|=(c&0x7f)<<s;s+=7
        if not c&0x80:break
    return r,i
def sleb(d,i):
    r=0;s=0
    while True:
        c=d[i];i+=1;r|=(c&0x7f)<<s;s+=7
        if not c&0x80:
            if c&0x40:r-=1<<s
            break
    return r,i
class Img:
    def __init__(s,path,subtype=6):
        b=open(path,'rb').read(); n=struct.unpack('>I',b[4:8])[0] if b[:4]==b'\xca\xfe\xba\xbe' else 0
        if n==0: s.m=b
        for i in range(n):
            ct,cs,off,size,al=struct.unpack('>5I',b[8+20*i:28+20*i])
            if cs==subtype: s.m=b[off:off+size]
        m=s.m; s.segs=[];s.secs={};s.secl=[];s.info={}
        nc=struct.unpack('<I',m[16:20])[0];o=28
        for i in range(nc):
            c,sz=struct.unpack('<II',m[o:o+8])
            if c==1:
                nm=m[o+8:o+24].rstrip(b'\0').decode(); vm,vs,fo,fs=struct.unpack('<4I',m[o+24:o+40]); ns=struct.unpack('<I',m[o+48:o+52])[0]
                s.segs.append((nm,vm,vs,fo,fs)); p=o+56
                for j in range(ns):
                    sn=m[p:p+16].rstrip(b'\0').decode(); a,z,fo2=struct.unpack('<3I',m[p+32:p+44])
                    flags=struct.unpack('<I',m[p+64:p+68])[0]
                    sec=dict(name=sn,seg=nm,addr=a,size=z,off=fo2,flags=flags,idx=len(s.secl)); s.secl.append(sec); s.secs.setdefault(sn,sec); p+=68
            elif c in(0x22,0x80000022): s.info['dyld']=struct.unpack('<10I',m[o+8:o+48])
            elif c==2: s.info['symtab']=struct.unpack('<4I',m[o+8:o+24])
            elif c==5: s.info['pc']=struct.unpack('<%dI'%((sz-8)//4),m[o+8:o+sz])[15+2]
            elif c==0x26: s.info['fs']=struct.unpack('<2I',m[o+8:o+16])
            elif c==0xb: s.info['dysymtab']=struct.unpack('<18I',m[o+8:o+80])
            o+=sz
        s.hi=max(v+z for n,v,z,fo,fs in s.segs if n in('__TEXT','__DATA'))
    def va2off(s,a):
        for n,vm,vs,fo,fs in s.segs:
            if vm<=a<vm+fs and fs: return fo+a-vm
        return None
    def rd32(s,a):
        o=s.va2off(a); return struct.unpack('<I',s.m[o:o+4])[0] if o is not None else None
    def sec_of(s,a):
        for x in s.secl:
            if x['addr']<=a<x['addr']+x['size']: return x['name']
        return None
    def funcstarts(s):
        off,sz=s.info['fs']; d=s.m[off:off+sz]; i=0; a=0x1000; out=[]
        first=True
        while i<len(d):
            v,i=uleb(d,i)
            if v==0: break
            a+=v; out.append(a)
        return out
    def binds(s,which):
        d0=s.info['dyld']; off,size={'bind':(d0[2],d0[3]),'lazy':(d0[6],d0[7]),'weak':(d0[4],d0[5])}[which]
        d=s.m[off:off+size]; i=0; out=[]; sym=None; seg=0; addr=0; add=0; ordn=0; typ=1
        def emit(): out.append((addr,sym,add,ordn))
        while i<len(d):
            op=d[i];i+=1;o=op&0xf0;im=op&0xf
            if o==0x00: continue
            elif o==0x10: ordn=im
            elif o==0x20: ordn,i=uleb(d,i)
            elif o==0x30: ordn=-im
            elif o==0x40:
                e=d.index(0,i);sym=d[i:e].decode();i=e+1
            elif o==0x50: typ=im
            elif o==0x60: add,i=sleb(d,i)
            elif o==0x70:
                seg=im; off2,i=uleb(d,i); addr=s.segs[seg][1]+off2
            elif o==0x80: v,i=uleb(d,i); addr=(addr+v)&0xffffffff
            elif o==0x90: emit(); addr+=4
            elif o==0xa0: v,i=uleb(d,i); emit(); addr+=4+v
            elif o==0xb0: emit(); addr+=4+im*4
            elif o==0xc0:
                cnt,i=uleb(d,i); skip,i=uleb(d,i)
                for k in range(cnt): emit(); addr+=4+skip
        return out
