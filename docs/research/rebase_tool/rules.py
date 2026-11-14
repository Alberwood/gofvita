import sys; sys.path.insert(0,'rebase')
from img import *
PTRSEC = {'__objc_const','__objc_data','__objc_classlist','__objc_catlist','__objc_protolist','__objc_protorefs','__objc_classrefs','__objc_superrefs','__objc_selrefs','__nl_symbol_ptr','__la_symbol_ptr','__mod_init_func','__cfstring'}
DATAHOLD = {'__const','__data'}
def cf_start(a):
    sg,ad,sz,off,fl = SECS['__cfstring']; return ad<=a<ad+sz and (a-ad)%16==0
def target_kind(v):
    """Classifica o alvo de um valor candidato. Retorna (tipo, forte)"""
    a = v & ~1
    if a in SYMS: return 'sym', True
    if v in STRALL: return 'str', True
    if cf_start(v): return 'cfstring', True
    s = sec_of(a)
    if s is None: return 'fora', False
    if s in PTRSEC or s in DATAHOLD:
        if v % 4 == 0: return 'interior_dados', False
    if s in ('__text',): return 'interior_text', False
    return 'interior_outro:'+s, False
def data_is_pointer(word_sec, v):
    k,strong = target_kind(v)
    if word_sec == '__gcc_except_tab': return strong and k in('sym','str')
    if strong: return True
    # estruturas ObjC: qualquer valor alinhado dentro de secao de dados e' ponteiro
    if word_sec.startswith('__objc') or word_sec in('__cfstring','__nl_symbol_ptr','__la_symbol_ptr','__mod_init_func'):
        return k in('interior_dados',) or k=='interior_text' and word_sec=='__objc_const'
    return False   # __const/__data: so alvos fortes; o resto vai para revisao
