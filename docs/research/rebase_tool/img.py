"""Carrega o Mach-O iOS em memoria virtual (imagem 0x1000..0x1a8000) e expoe simbolos/secoes."""
import struct, json, bisect
B='ipa/Payload/GalaxyOnFire.app/GalaxyOnFire'
LO, HI = 0x1000, 0x1a8000
d = open(B,'rb').read()
M = json.load(open('vita_dossier/macho_structure.json'))
st = M['symtab']; dy = M['dysymtab']
SECS = {}   # nome -> (seg, addr, size, off, flags)
for sg in M['segments']:
    for s in sg['sections']:
        nm = s['name'] if not (sg['name']=='__TEXT' and s['name']=='__const') else '__tconst'
        SECS[nm] = (sg['name'], int(s['addr'],16), s['size'], s['off'], int(s['flags'],16))
img = bytearray(HI - LO)
for sg in M['segments']:
    if sg['name'] in ('__PAGEZERO','__LINKEDIT'): continue
    va=int(sg['vmaddr'],16); fo=sg['fileoff']; fs=sg['filesize']
    img[va-LO:va-LO+fs] = d[fo:fo+fs]
def rd32(a): return struct.unpack_from('<I', img, a-LO)[0]
def sec_of(a):
    for n,(sg,ad,sz,off,fl) in SECS.items():
        if ad <= a < ad+sz: return n
    return None
# simbolos
SYMS = {}      # addr(sem thumb bit) -> [nomes]
THUMB = set()
EXT_UNDEF = {}
strtab = d[st['stroff']:st['stroff']+st['strsize']]
for i in range(st['nsyms']):
    p = st['symoff']+i*12
    sx,t,sc,desc,v = struct.unpack('<IBBHI', d[p:p+12])
    if t & 0xe0: continue          # stabs
    if (t & 0xe) == 0xe:           # N_SECT
        nm = strtab[sx:strtab.index(b'\0',sx)].decode('latin1')
        a = v & ~1
        SYMS.setdefault(a, []).append(nm)
        if desc & 8 or v & 1: THUMB.add(a)
# extrel (descarta pointers que o dyld resolveria por simbolo)
EXTREL = {}
for i in range(dy['nextrel']):
    p = dy['extreloff']+i*8
    ra,w = struct.unpack('<II', d[p:p+8])
    EXTREL[ra] = (w & 0xffffff, (w>>27)&1)   # (symbolnum, extern)
# inicios de strings
def string_starts(secname):
    sg,ad,sz,off,fl = SECS[secname]; out=set(); s=0
    for k in range(sz):
        if k==0 or img[ad-LO+k-1]==0: out.add(ad+k)
    return out
STR = {}
for n in ('__cstring','__objc_methname','__objc_methtype','__objc_classname'):
    STR[n] = string_starts(n)
STRALL = set().union(*STR.values())
SYMADDRS = sorted(SYMS)
def nearest_sym(a):
    i = bisect.bisect_right(SYMADDRS, a)-1
    return SYMADDRS[i] if i>=0 else None
