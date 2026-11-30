/* Loader do binario iOS (IPA 1.1.5 Thumb, ou fatia armv6 da 1.1.6, que e ARM): mapeia o Mach-O em LOAD_BASE, aplica o rebase,
   liga os imports a shims (libc, GL, audio, ObjC minimo, stubs de rastreio), aplica os patches de binario (cada um confere os bytes esperados
   e registra "[patch]" no log), roda os static initializers, cria o Engine (a sequencia do AppView initGLES, sem ObjC) e mantem o laco
   de quadros (ApplicationManager::OnUpdate), com entrada (input.c), audio (audio.c) e GL (gl_shims.c). Enderecos fixos: duas tabelas, 1.1.5 e 1.1.6. */
#include <sys/time.h>
#include "input.h"
#include "audio.h"
#include "splash.h"
void log_mem(const char *);
#include <stdint.h>
#include "log.h"
#include "gl_shims.h"
#include "config.h"
#include "fontmod.h"
#include "arabic.h"
#include <string.h>
#include <psp2/kernel/threadmgr.h>
extern volatile const char *g_last_shim; extern volatile uint32_t g_shim_count;
volatile int g_frame = -1; static unsigned g_draws_prev;
#include "prof.h"
volatile uint32_t g_prof_us[P_N]; volatile uint32_t g_prof_bytes;
static volatile uint32_t g_fstart_us;
volatile uint32_t g_heavy_until_us;   /* quadros pesados recentes = tela de carregamento */
#define NSAMP 24
static struct { const char *n; uint32_t c, chg; } g_samp[NSAMP];
/* amostrador: durante quadros longos registra a ultima funcao do jogo->loader chamada (onde o tempo esta sendo gasto) */
static int prof_thread(SceSize a, void *b) {
  uint32_t lastc = 0;
  for (;;) {
    sceKernelDelayThread(4000);
    uint32_t st = g_fstart_us; if (!st || (uint32_t)(sceKernelGetProcessTimeLow() - st) < 300000u) { lastc = g_shim_count; continue; }
    const char *n = g_last_shim ? (const char *)g_last_shim : "?"; uint32_t c = g_shim_count; int chg = c != lastc; lastc = c;
    int k; for (k = 0; k < NSAMP && g_samp[k].n; k++) if (g_samp[k].n == n) break;
    if (k < NSAMP) { g_samp[k].n = n; g_samp[k].c++; g_samp[k].chg += chg; }
  }
  return 0;
}
static int wd_thread(SceSize a, void *b) {
  int last = -2, n = 0; uint32_t lc = 0;
  for (;;) {
    sceKernelDelayThread(3 * 1000 * 1000);
    if (g_frame == last && n < 12) { n++; log_printf("[wd] travado: frame=%d chamadas=%u (+%u) ultima=%s", g_frame, g_shim_count, g_shim_count - lc, g_last_shim ? (const char *)g_last_shim : "?"); }
    last = g_frame; lc = g_shim_count;
  }
  return 0;
}
#include <vitaGL.h>
#include <psp2/ctrl.h>
#include <unistd.h>
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <psp2/kernel/sysmem.h>
#include <kubridge.h>
#include "loader.h"
#include "ipa.h"
#include "log.h"
#include "shims.h"
#include "stubs.h"
#include "objc_rt.h"

#ifndef SCE_KERNEL_MEMBLOCK_TYPE_USER_RX
#define SCE_KERNEL_MEMBLOCK_TYPE_USER_RX (0x0C20D050)
#endif
#define DELTA (LOAD_BASE - IMG_LO)

static uint32_t rd32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static void wr32(uint8_t *p, uint32_t v) { p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; }

static uint8_t *read_file(const char *path, uint32_t *sz) {
  FILE *f = fopen(path, "rb");
  if (!f) { log_printf("ERRO: nao abriu %s", path); return NULL; }
  fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
  uint8_t *b = malloc(n + 1);
  if (fread(b, 1, n, f) != (size_t)n) { log_printf("ERRO: leitura %s", path); free(b); fclose(f); return NULL; }
  b[n] = 0; fclose(f); *sz = n; return b;
}

static void *alloc_fixed(const char *name, uint32_t type, uint32_t addr, uint32_t size) {
  SceKernelAllocMemBlockKernelOpt opt; memset(&opt, 0, sizeof opt);
  opt.size = sizeof opt; opt.attr = 0x1; opt.field_C = addr;
  SceUID id = kuKernelAllocMemBlock(name, type, size, &opt);
  if (id < 0) { log_printf("ERRO alloc %s @%08x+%x: 0x%08x", name, addr, size, id); return NULL; }
  void *base = NULL; sceKernelGetMemBlockBase(id, &base);
  log_printf("alloc %s @%p size %x ok", name, base, size);
  return base;
}


/* O codigo iOS ARMv6 trata r9 (e talvez outros) como registrador de rascunho; o compilador C assume r4-r11/d8-d15
   preservados. Toda chamada ao codigo do jogo passa por aqui, que salva/restaura esses registradores. */
__attribute__((naked, target("arm"))) uint32_t gcall(uint32_t fn, uint32_t a, uint32_t b, uint32_t c, uint32_t d) {
  __asm__ volatile(
    "push {r4-r11, lr}\n"
    "vpush {d8-d15}\n"
    "sub sp, sp, #4\n"
    "mov r4, r0\n"
    "mov r0, r1\n"
    "mov r1, r2\n"
    "mov r2, r3\n"
    "ldr r3, [sp, #104]\n"
    "blx r4\n"
    "add sp, sp, #4\n"
    "vpop {d8-d15}\n"
    "pop {r4-r11, pc}\n");
}

/* Fonte propria (chines/arabe): o atlas de glifos e uma textura nova. Registra o recurso de textura (id 0x7F0) na PaintCanvas, cria a textura
   e aponta a fonte (ImageFont+8) para ela. A tabela de glifos ja vem do main_menu.aei servido por fontmod. */
static uint32_t g_fontx_h = 0xFFFFFFFFu, g_fontx_cv, g_fontx_gen;
static uint32_t g_fx_setres, g_fx_texcr, g_fx_thumb;   /* enderecos (originais) de PaintCanvas::SetResourceList / TextureCreate(canvas,id,&saida) e 1 se forem Thumb */
extern volatile int g_fontx_dead;                   /* gl_shims.c: o jogo apagou a textura da fonte (troca de fase de carga) */
extern unsigned g_fontx_watch;
/* cria um recurso de textura novo (id proprio a cada vez) e a textura da fonte; o motor pode esvaziar a lista de recursos ao recarregar */
static int fontx_make(uint32_t cv) {
  uint32_t *res = (uint32_t *)calloc(4, 4), *box = (uint32_t *)calloc(1, 4);
  uint32_t id = 0x7F0 + g_fontx_gen++;
  *box = (uint32_t)(uintptr_t)strdup(fontmod_atlas_path());
  res[0] = id; res[1] = 2; res[2] = 0xFFFFFFFFu; res[3] = (uint32_t)(uintptr_t)box;     /* id, tipo textura, identificador de textura (-1), dados {caminho} */
  uint32_t arr = (uint32_t)(uintptr_t)res;
  gcall((uint32_t)(((uintptr_t)g_fx_setres + DELTA) | g_fx_thumb), cv, (uint32_t)(uintptr_t)&arr, 1, 0);      /* PaintCanvas::SetResourceList */
  uint32_t out = 0xFFFFFFFFu;
  gcall((uint32_t)(((uintptr_t)g_fx_texcr + DELTA) | g_fx_thumb), cv, id, (uint32_t)(uintptr_t)&out, 0);     /* PaintCanvas::TextureCreate */
  uint32_t h = res[2];
  log_printf("[fonte] textura da fonte (recurso %x): id %08x (saida %08x)", id, h, out);
  if (h == 0xFFFFFFFFu) return -1;
  g_fontx_h = h; g_fontx_cv = cv; g_fontx_watch = h; g_fontx_dead = 0;
  return 0;
}
static void fontx_install(uint32_t eng) {
  uint32_t am = rd32((const uint8_t *)(uintptr_t)(eng + 0x40));
  uint32_t cv = am ? rd32((const uint8_t *)(uintptr_t)am) : 0;
  if (!cv) { log_printf("[fonte] canvas nao encontrada"); return; }
  { uint32_t nr = rd32((const uint8_t *)(uintptr_t)(cv + 0x190)), ra = rd32((const uint8_t *)(uintptr_t)(cv + 0x194)), nf = rd32((const uint8_t *)(uintptr_t)(cv + 0x19c));
    log_printf("[fonte] canvas @%08x: %u recursos @%08x, %u fontes", cv, nr, ra, nf);
    if (nr == 0 || nr > 4096 || !ra || nf > 16) { log_printf("[fonte] canvas com campos inesperados: fonte propria desligada"); return; } }
  fontx_make(cv);
}

/* Aponta as fontes do jogo para a textura nova. As fontes podem ser criadas depois da inicializacao e recriadas ao recarregar recursos,
   por isso a conferencia roda a cada quadro (poucos ponteiros). No arabe o espacamento entre letras vai a 0 para as ligacoes se fecharem. */
static void fontx_apply(void) {
  if (!g_fontx_cv) return;
  /* o jogo apaga todas as texturas ao trocar de fase de carga (o id antigo passa a ser de outra textura): recria a da fonte */
  if (g_fontx_dead) { g_fontx_dead = 0; g_fontx_h = 0xFFFFFFFFu; g_fontx_watch = 0; if (fontx_make(g_fontx_cv) != 0) return; }
  if (g_fontx_h == 0xFFFFFFFFu) return;
  uint32_t nf = rd32((const uint8_t *)(uintptr_t)(g_fontx_cv + 0x19c)), fa = rd32((const uint8_t *)(uintptr_t)(g_fontx_cv + 0x1a0));
  if (!fa || nf > 16) return;
  static unsigned logged;
  for (uint32_t i = 0; i < nf; i++) {
    uint32_t font = rd32((const uint8_t *)(uintptr_t)(fa + 4 * i));
    if (!font || (font & 3) || font < 0x80000000u) continue;
    if (rd32((const uint8_t *)(uintptr_t)(font + 8)) != g_fontx_h) {
      if (logged < 8) { logged++; log_printf("[fonte] fonte %u @%08x: textura %08x -> %08x", i, font, rd32((const uint8_t *)(uintptr_t)(font + 8)), g_fontx_h); }
      wr32((uint8_t *)(uintptr_t)(font + 8), g_fontx_h);
    }
    if (!strcmp(g_cfg.lang, "ar")) *(volatile int16_t *)(uintptr_t)(font + 0x10) = 0;
  }
}

/* 1.1.6, so com Depuracao: GameText::getText (0xe7a0) registra os pedidos dos 17 textos novos (indices 675..691: obter creditos / compra) com o
   endereco de quem chamou, para localizar no binario as telas de compra que o Vita nao tem. Cada par (indice, chamador) e registrado uma vez. */
static uint32_t g_gt_orig;
static const char *gt_hook(uint32_t gt, int idx) {
  if (idx >= 675 && idx <= 691) {
    static uint32_t seen[64][2]; static int ns;
    uint32_t ra = (uint32_t)(uintptr_t)__builtin_return_address(0) - 0x8FFFF000u; int f = 0;
    for (int i = 0; i < ns; i++) if (seen[i][0] == (uint32_t)idx && seen[i][1] == ra) f = 1;
    if (!f && ns < 64) { seen[ns][0] = (uint32_t)idx; seen[ns][1] = ra; ns++; log_printf("[texto] getText(%d) chamado de 0x%x", idx, ra); }
  }
  return ((const char *(*)(uint32_t, int))(uintptr_t)g_gt_orig)(gt, idx);
}
uint32_t g_img_hi = 0x1a8000u;
int g_ios_v116;                    /* 1: IPA 1.1.6 (binario universal; fatia armv6) */
#define g_v116 g_ios_v116
/* enderecos do motor por versao (originais, antes do rebase). 1.1.5 = Thumb; 1.1.6 armv6 = ARM (achados no AppView initGLES/drawView/touches*) */
static const struct advec { uint32_t eng_ctor, initgl, init, setdestroy, cb_init, cb_destroy, onupdate, tbegin, tmove, tend, setres, texcr, drawstr; } AD[2] = {
  { 0x8cec, 0x8794, 0x8764, 0x8784, 0x19c98, 0x1a34c, 0x6ae6, 0x6aa6, 0x6a66, 0x6a26, 0xcb26, 0xc9c8, 0xa7cc },
  { 0xc328, 0xcb6c, 0xcaec, 0xcb54, 0x2a674, 0x2a570, 0xa5dc, 0xa8c4, 0xa954, 0xa9e4, 0x123d0, 0x13428, 0xf69c } };
static const char *tabpath(const char *n) { static char b[96]; snprintf(b, sizeof b, "app0:data/%s%s", g_v116 ? "ios116/" : "", n); return b; }

int loader_run(const char *ipa_path) {
  uint32_t binsz = 0;
  uint8_t *bin = ipa_read_entry(ipa_path, ".app/GalaxyOnFire", &binsz);
  if (!bin) return -1;
  if (rd32(bin) == 0xbebafecau) {                          /* fat (cabecalho big-endian): escolhe a fatia armv6 (subtype 6) */
    uint32_t na = __builtin_bswap32(rd32(bin + 4)), pick = 0, poff = 0, psz = 0;
    for (uint32_t i = 0; i < na && i < 8; i++) {
      uint32_t ct = __builtin_bswap32(rd32(bin + 8 + 20 * i)), st = __builtin_bswap32(rd32(bin + 12 + 20 * i));
      uint32_t fo = __builtin_bswap32(rd32(bin + 16 + 20 * i)), fz = __builtin_bswap32(rd32(bin + 20 + 20 * i));
      log_printf("fat: fatia %u cputype=%u subtype=%u off=%u tam=%u", i, ct, st, fo, fz);
      if (st == 6 && !pick) { pick = 1; poff = fo; psz = fz; }
    }
    if (!pick || poff + psz > binsz) { log_printf("fat: sem fatia armv6 utilizavel"); return -1; }
    log_printf("fat: usando a fatia armv6 (offset %u, %u bytes)", poff, psz);
    bin += poff; binsz = psz; g_v116 = 1;
  }
  if (rd32(bin) != 0xfeedface) { log_printf("magic invalido"); return -1; }
  if (g_v116) {                                            /* IMG_HI = fim de __TEXT/__DATA */
    uint32_t nc = rd32(bin + 16), o2 = 28, hi = 0;
    for (uint32_t i = 0; i < nc; i++) {
      uint32_t c = rd32(bin + o2), z = rd32(bin + o2 + 4);
      if (c == 1 && (!memcmp(bin + o2 + 8, "__TEXT", 7) || !memcmp(bin + o2 + 8, "__DATA", 7))) { uint32_t e = rd32(bin + o2 + 24) + rd32(bin + o2 + 28); if (e > hi) hi = e; }
      o2 += z;
    }
    if (hi < IMG_LO || hi > IMG_HI_MAX) { log_printf("IMG_HI invalido %x", hi); return -1; }
    g_img_hi = hi;
  }
  log_printf("versao do binario: %s; imagem %x..%x", g_v116 ? "1.1.6 (armv6)" : "1.1.5", IMG_LO, IMG_HI);
  g_fx_setres = AD[g_v116 ? 1 : 0].setres; g_fx_texcr = AD[g_v116 ? 1 : 0].texcr; g_fx_thumb = g_v116 ? 0u : 1u;
  uint32_t init_addr = 0x16b01cu, init_n = 28, data_va = 0x16b000u;

  /* --- segmentos --- */
  uint8_t *img = calloc(1, IMG_HI - IMG_LO);
  if (!img) { log_printf("sem memoria p/ imagem"); return -1; }
  uint32_t ncmds = rd32(bin + 16), off = 28, entry = 0;
  for (uint32_t i = 0; i < ncmds; i++) {
    uint32_t cmd = rd32(bin + off), sz = rd32(bin + off + 4);
    if (cmd == 1) {
      char nm[17]; memcpy(nm, bin + off + 8, 16); nm[16] = 0;
      uint32_t va = rd32(bin + off + 24), vs = rd32(bin + off + 28), fo = rd32(bin + off + 32), fs = rd32(bin + off + 36);
      log_printf("segmento %-10s va=%08x vsize=%x foff=%x fsize=%x", nm, va, vs, fo, fs);
      if (va >= IMG_LO && va + vs <= IMG_HI && fs) memcpy(img + (va - IMG_LO), bin + fo, fs);
      if (!strcmp(nm, "__DATA")) {
        data_va = va; uint32_t ns = rd32(bin + off + 48);
        for (uint32_t j = 0; j < ns; j++) { const uint8_t *sp = bin + off + 56 + 68 * j;
          if (!memcmp(sp, "__mod_init_func", 16)) { init_addr = rd32(sp + 32); init_n = rd32(sp + 36) / 4; } }
      }
    } else if (cmd == 5) {                    /* LC_UNIXTHREAD: pc = estado[15] */
      entry = rd32(bin + off + 16 + 15 * 4);
    }
    off += sz;
  }
  log_printf("entry pc (original) = %08x -> %08x", entry, entry + DELTA);

  /* --- rebase --- */
  uint32_t rsz; uint8_t *rb = read_file(tabpath("rebase_addrs.bin"), &rsz);
  if (!rb) return -1;
  uint32_t n = rd32(rb), bad = 0;
  for (uint32_t i = 0; i < n; i++) {
    uint32_t a = rd32(rb + 4 + 4 * i);
    if (a < IMG_LO || a + 4 > IMG_HI) { bad++; continue; }
    uint8_t *p = img + (a - IMG_LO);
    wr32(p, rd32(p) + DELTA);
  }
  log_printf("rebase: %u palavras, %u fora da imagem", n, bad);
  free(rb);

  /* --- bloco para simbolos externos falsos (isa de classes ObjC, typeinfo etc.) --- */
  uint32_t dummy_sz = 0x10000;
  uint8_t *dummy = alloc_fixed("gof_dummy", 0x0C20D060 /*USER_RW*/, 0xA0000000u, dummy_sz);
  if (!dummy) return -1;
  memset(dummy, 0, dummy_sz);

  /* --- relocacoes externas --- */
  uint32_t esz; uint8_t *et = read_file(tabpath("extern_relocs.tsv"), &esz);
  if (!et) return -1;
  char **names = calloc(4096, sizeof(char *)); uint32_t nn = 0, nex = 0;
  char *line = strtok((char *)et, "\n");                 /* cabecalho */
  while ((line = strtok(NULL, "\n"))) {
    char sec[40], sym[256]; unsigned addr, addend;
    if (sscanf(line, "%x\t%39[^\t]\t%255[^\t]\t%x", &addr, sec, sym, &addend) != 4) continue;
    uint32_t k; for (k = 0; k < nn; k++) if (!strcmp(names[k], sym)) break;
    if (k == nn) { if (nn >= 4096) continue; names[nn++] = strdup(sym); }
    uint32_t val = 0xA0000000u + 16 * k + addend;         /* objeto falso unico por simbolo */
    if (addr >= IMG_LO && addr + 4 <= IMG_HI) { wr32(img + (addr - IMG_LO), val); nex++; }
  }
  log_printf("externas: %u relocacoes, %u simbolos distintos", nex, nn);
  objc_rt_init(names, nn, DELTA);

  /* --- imports (slots lazy / non-lazy) --- */
  uint32_t isz; uint8_t *it = read_file(tabpath("import_slots.tsv"), &isz);
  if (!it) return -1;
  uint8_t *stubblk = alloc_fixed("gof_stubs", SCE_KERNEL_MEMBLOCK_TYPE_USER_RX, 0xA0010000u, 0x10000);
  if (!stubblk) return -1;
  uint8_t *stubbuf = calloc(1, 0x10000);
  uint8_t *trampblk = alloc_fixed("gof_tramp", SCE_KERNEL_MEMBLOCK_TYPE_USER_RX, 0xA0020000u, 0x10000);
  if (!trampblk) return -1;
  uint8_t *trampbuf = calloc(1, 0x10000); uint32_t ntramp = 0;
  char **unres = calloc(2048, sizeof(char *));
  uint32_t nres = 0, nunres = 0, ndata = 0;
  line = strtok((char *)it, "\n");
  while ((line = strtok(NULL, "\n"))) {
    char sec[40], sym[256]; unsigned slot;
    if (sscanf(line, "%x\t%39[^\t]\t%255[^\t]", &slot, sec, sym) != 3) continue;
    if (slot < IMG_LO || slot + 4 > IMG_HI) continue;
    if (sym[0] == '(') continue;                            /* slot local: ja rebaseado */
    uintptr_t s = shim_lookup(sym);
    if (s) {
      if (ntramp * TRAMP_SIZE + TRAMP_SIZE > 0x10000) { log_printf("trampolins esgotados"); return -1; }
      tramp_build(trampbuf + TRAMP_SIZE * ntramp, s, sym);
      wr32(img + (slot - IMG_LO), 0xA0020000u + TRAMP_SIZE * ntramp); ntramp++;
      nres++; continue;
    }
    if (!strcmp(sec, "__nl_symbol_ptr")) {                  /* dado externo: objeto falso zerado */
      wr32(img + (slot - IMG_LO), 0xA0008000u + 64 * ndata++); continue;
    }
    if (nunres >= 1000) continue;
    unres[nunres] = strdup(sym);
    stubs_build(stubbuf + STUB_SIZE * nunres, nunres);
    wr32(img + (slot - IMG_LO), 0xA0010000u + STUB_SIZE * nunres);
    nunres++;
  }
  /* arabe: ImageFontDrawString (0xa7cc) passa a chamar ar_hook_drawstring, que liga as letras e inverte a ordem; a original roda por um trampolim
     (as 4 primeiras instrucoes thumb, 8 bytes, copiadas + "ldr.w pc,[pc,#0]" de volta para 0xa7cc+8). So com idioma arabe e se os 8 bytes forem os esperados. */
  if (g_v116 && g_cfg.debug) {
    /* getText: "ldr r2,[r0,#8]; cmp r2,r1" (08 20 90 e5 01 00 52 e1), sem referencia a PC: copiadas para o trampolim + "ldr pc,[pc,#-4]" */
    static const uint8_t exg[8] = { 0x08, 0x20, 0x90, 0xe5, 0x01, 0x00, 0x52, 0xe1 };
    uint8_t *fn = img + (0xe7a0u - IMG_LO);
    if (!memcmp(fn, exg, 8) && (ntramp + 1) * TRAMP_SIZE <= 0x10000) {
      uint8_t *t = trampbuf + TRAMP_SIZE * ntramp;
      memcpy(t, fn, 8); wr32(t + 8, 0xe51ff004u); wr32(t + 12, 0xe7a0u + 8 + DELTA);
      g_gt_orig = 0xA0020000u + TRAMP_SIZE * ntramp; ntramp++;
      wr32(fn, 0xe51ff004u); wr32(fn + 4, (uint32_t)(uintptr_t)gt_hook);
      log_printf("[patch] 1.1.6: registro de getText (0xe7a0) ligado");
    } else log_printf("[patch] 1.1.6: getText 0xe7a0 diferente do esperado: registro desligado");
  }
  if (g_v116 && !strcmp(g_cfg.lang, "ar")) {
    /* 1.1.6 (ARM): ImageFontDrawString em 0xf69c comeca por "push {r4-r7,lr}; add r7,sp,#12" (f0 40 2d e9 0c 70 8d e2), duas instrucoes sem
       referencia a PC: copiadas para o trampolim + "ldr pc,[pc,#-4]; .word 0xf69c+8"; a original passa a ser "ldr pc,[pc,#-4]; .word hook". */
    static const uint8_t ex6[8] = { 0xf0, 0x40, 0x2d, 0xe9, 0x0c, 0x70, 0x8d, 0xe2 };
    uint32_t fa = AD[1].drawstr; uint8_t *fn = img + (fa - IMG_LO);
    if (!memcmp(fn, ex6, 8) && TRAMP_SIZE >= 16 && (ntramp + 1) * TRAMP_SIZE <= 0x10000) {
      uint8_t *t = trampbuf + TRAMP_SIZE * ntramp;
      memcpy(t, fn, 8); wr32(t + 8, 0xe51ff004u); wr32(t + 12, fa + 8 + DELTA);
      g_ar_orig = 0xA0020000u + TRAMP_SIZE * ntramp; ntramp++;
      wr32(fn, 0xe51ff004u); wr32(fn + 4, (uint32_t)(uintptr_t)ar_hook_drawstring);
      log_printf("[patch] arabe: ImageFontDrawString (0x%x, ARM) desviada", fa);
    } else log_printf("[patch] arabe: 0x%x (ImageFontDrawString, ARM) diferente do esperado: nao desviada", fa);
  }
  if (!g_v116 && !strcmp(g_cfg.lang, "ar")) {
    struct { uint32_t addr; uint8_t expect[8]; uint32_t hook; uint32_t *orig; const char *nome; } hk[1] = {
      { 0xa7ccu, { 0xf0, 0xb5, 0x5e, 0x46, 0x55, 0x46, 0x44, 0x46 }, (uint32_t)(uintptr_t)ar_hook_drawstring, &g_ar_orig, "ImageFontDrawString" } };
    for (int hi = 0; hi < 1; hi++) {
      uint8_t *fn = img + (hk[hi].addr - IMG_LO);
      /* "ldr.w pc,[pc,#imm]" le o literal de um endereco alinhado em 4: com a funcao alinhada em 4 o literal fica em fn+4 (8 bytes trocados);
         com a funcao em endereco = 2 (mod 4) fica em fn+6 (10 bytes trocados: o 5o opcode, 1c06 = adds r6,r0,#0, e copiado junto) */
      int un = (hk[hi].addr & 3u) == 2u; int nb = un ? 10 : 8;
      if (!memcmp(fn, hk[hi].expect, 8) && (!un || (fn[8] == 0x06 && fn[9] == 0x1c)) && TRAMP_SIZE >= 20 && (ntramp + 1) * TRAMP_SIZE <= 0x10000) {
        uint8_t *t = trampbuf + TRAMP_SIZE * ntramp;
        memcpy(t, fn, nb);
        if (un) { t[10] = 0xc0; t[11] = 0x46; }                                  /* nop: alinha o ldr.w em 4 */
        t[nb + (un ? 2 : 0)] = 0xdf; t[nb + (un ? 2 : 0) + 1] = 0xf8; t[nb + (un ? 2 : 0) + 2] = 0x00; t[nb + (un ? 2 : 0) + 3] = 0xf0;
        wr32(t + nb + (un ? 2 : 0) + 4, (hk[hi].addr + (uint32_t)nb + DELTA) | 1u);
        *hk[hi].orig = (0xA0020000u + TRAMP_SIZE * ntramp) | 1u; ntramp++;
        fn[0] = 0xdf; fn[1] = 0xf8; fn[2] = un ? 0x04 : 0x00; fn[3] = 0xf0;
        wr32(fn + (un ? 6 : 4), hk[hi].hook);
        log_printf("[patch] arabe: %s (0x%x) desviada", hk[hi].nome, hk[hi].addr);
      } else log_printf("[patch] arabe: 0x%x (%s) diferente do esperado: nao desviada", hk[hi].addr, hk[hi].nome);
    }
  }
  stubs_set_names(unres, nunres, DELTA);
  kuKernelCpuUnrestrictedMemcpy(stubblk, stubbuf, STUB_SIZE * nunres);
  kuKernelFlushCaches(stubblk, 0x10000);
  kuKernelCpuUnrestrictedMemcpy(trampblk, trampbuf, TRAMP_SIZE * ntramp);
  kuKernelFlushCaches(trampblk, 0x10000);
  log_printf("imports: %u com shim, %u com stub de rastreio, %u dados falsos", nres, nunres, ndata);

  /* --- copia para memoria final --- */
  uint32_t tsz = data_va - IMG_LO, dsz = IMG_HI - data_va;
  log_printf("texto %x bytes, dados %x bytes, init array %x (%u entradas)", tsz, dsz, init_addr, init_n);
  uint8_t *tb = alloc_fixed("gof_text", SCE_KERNEL_MEMBLOCK_TYPE_USER_RX, LOAD_BASE, tsz);
  uint8_t *db = alloc_fixed("gof_data", 0x0C20D060, LOAD_BASE + tsz, dsz);
  if (!tb || !db) return -1;
  /* menu inicial: o jogo desenha o texto "Open Feint" (MenuWindow::draw, DrawString em 0x3f5e8) em varias telas; troca a chamada por 2 NOPs.
     So se os 4 bytes forem os esperados (outra versao do binario nao e alterada). */
  if (!g_v116) { uint8_t *pp = img + (0x3f5e8u - IMG_LO);
    if (pp[0] == 0xcd && pp[1] == 0xf7 && pp[2] == 0x88 && pp[3] == 0xfd) { pp[0] = 0xc0; pp[1] = 0x46; pp[2] = 0xc0; pp[3] = 0x46; log_printf("[patch] texto Open Feint desligado (0x3f5e8)"); }
    else log_printf("[patch] 0x3f5e8 diferente do esperado (%02x%02x%02x%02x): texto Open Feint mantido", pp[0], pp[1], pp[2], pp[3]); }
  /* menu inicial: remove o item "More Games" (inutil no Vita). So o menu 0 (inicial) e afetado:
     1) a tabela de quantidade de botoes por menu (0x15ace0, 1 palavra por menu) tem 5 para o menu 0; passa a 4 (botoes, navegacao e toque);
     2) o rotulo do 5o botao e desenhado por um "bl 0x41d4c" em 0x3f8b0 (DrawString + salto para o fim de MenuWindow::draw); vira um "b.w 0x423dc",
        que pula so o desenho do texto. As 4 primeiras posicoes e a posicao vertical do bloco (tabela 0x15ad20, mesmo valor para 4 e 5 itens) nao mudam.
     So se os bytes forem os esperados (outra versao do binario nao e alterada). */
  /* 1.1.6 (armv6): "Open Feint" (DrawString em 0x6eed0 de MenuWindow::draw, mesmos argumentos da 1.1.5) vira NOP; item "More Games": tabela de botoes por
     menu (0x2e27c4, menu 0 = 5) passa a 4. O selo GoF2/Supernova e o icone do OpenFeint sao escondidos pelo filtro por tamanho em gl_shims.c.
     So se os bytes forem os esperados. O rotulo do 5o botao ("Mais jogos") e desligado mais abaixo (desvio em 0x6f23c). */
  if (g_v116) {
    uint8_t *cnt = img + (0x2e27c4u - IMG_LO), *pp = img + (0x6eed0u - IMG_LO), *lb = img + (0x6f23cu - IMG_LO);
    /* rotulo do 5o botao (texto 576): 0x6f23c = "b 0x6f7a8" (vai para o DrawString compartilhado em 0x71564); passa a "b 0x71568" (so o que vem depois do desenho) */
    if (lb[0] == 0x59 && lb[1] == 0x01 && lb[2] == 0x00 && lb[3] == 0xea) { lb[0] = 0xc9; lb[1] = 0x08; lb[2] = 0x00; lb[3] = 0xea; log_printf("[patch] 1.1.6: rotulo More Games desligado (0x6f23c)"); }
    else log_printf("[patch] 1.1.6: 0x6f23c diferente do esperado (%02x%02x%02x%02x): rotulo mantido", lb[0], lb[1], lb[2], lb[3]);
    if (pp[0] == 0x5f && pp[1] == 0x8d && pp[2] == 0xfe && pp[3] == 0xeb) { pp[0] = 0x00; pp[1] = 0x00; pp[2] = 0xa0; pp[3] = 0xe1; log_printf("[patch] texto Open Feint desligado (0x6eed0)"); }
    else log_printf("[patch] 1.1.6: 0x6eed0 diferente do esperado (%02x%02x%02x%02x): texto Open Feint mantido", pp[0], pp[1], pp[2], pp[3]);
    if (cnt[0] == 5 && !cnt[1] && !cnt[2] && !cnt[3]) { cnt[0] = 4; log_printf("[patch] 1.1.6: item More Games removido do menu inicial (0x2e27c4)"); }
    else log_printf("[patch] 1.1.6: tabela de botoes diferente do esperado (%02x): More Games mantido", cnt[0]);
    /* Loja do Hangar sem saldo: a 1.1.5 mostra so "Not enough credits." (ChoiceWindow::set(texto 117), um botao). A 1.1.6 acrescenta "Deseja comprar creditos?"
       (texto 687), os botoes Aceitar/Cancelar Venda e a marca +0x84 (compra pendente, abre "Ganhar creditos"). Em 0x78184: a mensagem passa a usar so as duas
       primeiras partes (add r1,sp,#224 -> #216 em 0x79098), o trecho dos botoes e pulado (0x790f4 vira "b 0x7918c") e a marca +0x84 nao e gravada (0x79194 -> nop). */
    /* ChoiceWindow::set(String, bool): a 1.1.5 usa set(String) = set(String, false) (so um botao). O 2o argumento "mov r2,#1" (0x7909c) passa a 0: com 1 o botao
       Aceitar era tratado como confirmacao de compra (v00.87: o jogo fechou ao tocar nele, item nulo em 0x786f4). */
    { uint8_t *m1 = img + (0x79098u - IMG_LO), *m2 = img + (0x790f4u - IMG_LO), *m3 = img + (0x79194u - IMG_LO), *m4 = img + (0x7909cu - IMG_LO);
      if (rd32(m1) == 0xe28d10e0u && rd32(m2) == 0xe59f0eb4u && rd32(m3) == 0xe5cb0084u && rd32(m4) == 0xe3a02001u) {
        wr32(m1, 0xe28d10d8u); wr32(m2, 0xea000024u); wr32(m3, 0xe1a00000u); wr32(m4, 0xe3a02000u);
        log_printf("[patch] 1.1.6: loja sem saldo como na 1.1.5 (so 'creditos insuficientes', botao unico; 0x79098/9c/0x790f4/0x79194)");
      } else log_printf("[patch] 1.1.6: loja 0x79098/9c/0x790f4/0x79194 diferentes do esperado (%08x %08x %08x %08x): dialogo de compra mantido", rd32(m1), rd32(m4), rd32(m2), rd32(m3)); }
    /* MStation::OnTouchEnd (0x87fd4): o quadro "Creditos" do Hangar (teste de area em 0x882b8) abre a janela "Ganhar creditos" (0x45b30). O desvio condicional
       em 0x882c0 ("bne 0x8833c" = nao acertou a area) vira incondicional. (O bloqueio por area de tela da v00.85 impedia o Aceitar da aba Missoes.)
       A dica 685 ("...botao do canto inferior direito...") exibida ao abrir o Hangar: o "bne 0x87444" de 0x87394 (pula a dica) tambem vira incondicional. */
    { uint8_t *c1 = img + (0x882c0u - IMG_LO), *c2 = img + (0x87394u - IMG_LO);
      if (rd32(c1) == 0x1a00001du) { wr32(c1, 0xea00001du); log_printf("[patch] 1.1.6: quadro Creditos do Hangar sem acao (0x882c0)"); }
      else log_printf("[patch] 1.1.6: 0x882c0 diferente do esperado (%08x): quadro Creditos mantido", rd32(c1));
      if (rd32(c2) == 0x1a00002au) { wr32(c2, 0xea00002au); log_printf("[patch] 1.1.6: dica de compra de creditos do Hangar removida (0x87394)"); }
      else log_printf("[patch] 1.1.6: 0x87394 diferente do esperado (%08x): dica mantida", rd32(c2)); }
    /* Outros pontos que abrem a janela "Ganhar creditos" (0x45b30) ao tocar no quadro Creditos, todos com o mesmo teste de area (0x44bf0):
       0x26bf0 (auxiliar 0x26b28, usado pelas abas Nave/Carga/Loja: "bne 0x26c10" -> "b"), 0x79cd0 (Hangar/loja, "bne 0x79d04" -> "b": cobre tambem o toque
       do lado direito de Cancelar Venda) e 0x7eeb4 (Info do destino no mapa: "bne 0x7f700", que abre a janela, vira nop). */
    { uint8_t *d1 = img + (0x26bf0u - IMG_LO), *d2 = img + (0x79cd0u - IMG_LO), *d3 = img + (0x7eeb4u - IMG_LO);
      if (rd32(d1) == 0x1a000006u && rd32(d2) == 0x1a00000bu && rd32(d3) == 0x1a000211u) {
        wr32(d1, 0xea000006u); wr32(d2, 0xea00000bu); wr32(d3, 0xe1a00000u);
        log_printf("[patch] 1.1.6: quadro Creditos sem acao nas abas do Hangar, na loja e no mapa (0x26bf0/0x79cd0/0x7eeb4)");
      } else log_printf("[patch] 1.1.6: 0x26bf0/0x79cd0/0x7eeb4 diferentes do esperado (%08x %08x %08x): quadro Creditos mantido", rd32(d1), rd32(d2), rd32(d3)); }
    /* Mapa galactico, "Viajar" sem saldo (MMap, 0x7edd8): mesma troca. Mensagem = texto 117 + separador (add r1,sp,#64 -> #56 em 0x7f150), set(...,false)
       (0x7f154), sem botoes Aceitar/Cancelar (0x7f1ac vira "b 0x7f240") e sem a marca +0x21d (0x7f248 -> nop; a marca +0x35 continua). */
    { uint8_t *n1 = img + (0x7f150u - IMG_LO), *n2 = img + (0x7f154u - IMG_LO), *n3 = img + (0x7f1acu - IMG_LO), *n4 = img + (0x7f248u - IMG_LO);
      if (rd32(n1) == 0xe28d1040u && rd32(n2) == 0xe3a02001u && rd32(n3) == 0xe59f05d0u && rd32(n4) == 0xe5c6021du) {
        wr32(n1, 0xe28d1038u); wr32(n2, 0xe3a02000u); wr32(n3, 0xea000023u); wr32(n4, 0xe1a00000u);
        log_printf("[patch] 1.1.6: Viajar sem saldo como na 1.1.5 (0x7f150/54/0x7f1ac/0x7f248)");
      } else log_printf("[patch] 1.1.6: mapa 0x7f150.. diferente do esperado (%08x %08x %08x %08x): dialogo de compra mantido", rd32(n1), rd32(n2), rd32(n3), rd32(n4)); }
    /* Hangar/Loja: o quadro Creditos testava o toque antes da janela Compra/Cancelar Venda (0x44bf0 em 0x77d74 e 0x77f64) e consumia o lado direito
       do botao Cancelar Venda. Os dois "bne" viram nop: o toque segue para ChoiceWindow::touch (0x1ec38). */
    { uint8_t *c1 = img + (0x77d7cu - IMG_LO), *c2 = img + (0x77f6cu - IMG_LO);
      if (rd32(c1) == 0x1a00005du && rd32(c2) == 0x1a00007fu) {
        wr32(c1, 0xe1a00000u); wr32(c2, 0xe1a00000u);
        log_printf("[patch] 1.1.6: Cancelar Venda sem conflito com o quadro Creditos (0x77d7c/0x77f6c)");
      } else log_printf("[patch] 1.1.6: 0x77d7c/0x77f6c diferentes do esperado (%08x %08x): Cancelar Venda mantido", rd32(c1), rd32(c2)); }
  }
  if (!g_v116) { uint8_t *cnt = img + (0x15ace0u - IMG_LO), *pp = img + (0x3f8b0u - IMG_LO);
    if (cnt[0] == 5 && !cnt[1] && !cnt[2] && !cnt[3] && pp[0] == 0x02 && pp[1] == 0xf0 && pp[2] == 0x4c && pp[3] == 0xfa) {
      cnt[0] = 4; pp[0] = 0x02; pp[1] = 0xf0; pp[2] = 0x94; pp[3] = 0xbd; log_printf("[patch] item More Games removido do menu inicial (0x15ace0, 0x3f8b0)"); }
    else log_printf("[patch] menu inicial diferente do esperado (%02x, %02x%02x%02x%02x): More Games mantido", cnt[0], pp[0], pp[1], pp[2], pp[3]); }
  kuKernelCpuUnrestrictedMemcpy(tb, img, tsz);
  memcpy(db, img + tsz, dsz);
  kuKernelFlushCaches(tb, tsz);
  log_printf("imagem copiada: texto %p, dados %p", tb, db);

  /* --- verificacoes --- */
  int ok = memcmp(tb, img, 64) == 0;                       /* texto lido de volta */
  uint32_t mi = init_addr - IMG_LO, goodinit = 0;
  for (uint32_t i = 0; i < init_n; i++) {
    uint32_t f = rd32(img + mi + 4 * i);
    if (f >= LOAD_BASE && f < LOAD_BASE + tsz) goodinit++;
  }
  log_printf("verificacao: leitura do texto %s; static initializers validos %u/%u", ok ? "ok" : "DIFERENTE", goodinit, init_n);
  /* amostra: palavra rebaseada em 0x16b4e8 (la_symbol_ptr[0]) e primeira instrucao da funcao de entrada */
  if (!g_v116) log_printf("amostra: stub[0] pool=%08x  inicio __text=%02x%02x", rd32(img + 0x1206d8 + 8 - IMG_LO),
             tb[0x2884 - IMG_LO], tb[0x2885 - IMG_LO]);
  else log_printf("amostra 1.1.6: __text[0]=%08x entrada=%08x", rd32(tb + 0x3b40 - IMG_LO), rd32(tb + entry - IMG_LO));
  log_printf("== imagem pronta ==");

  /* --- static initializers do binario --- */
  typedef void (*initfn)(void);
  for (uint32_t i = 0; i < init_n; i++) {
    uint32_t f = rd32(img + mi + 4 * i);
    log_printf("init %u: %08x (orig %08x) ...", i, f, (f & ~1u) - DELTA);
    gcall(f, 0, 0, 0, 0); (void)(initfn)0;
    log_printf("init %u: ok", i);
  }
  log_mem("apos static init");
  log_printf("== static initializers concluidos ==");
  /* --- criacao do Engine: sequencia do AppView initGLES (sem ObjC) --- */
  const struct advec *ad = &AD[g_v116 ? 1 : 0];
  #define G(a) ((uintptr_t)((a) + DELTA) | (g_v116 ? 0u : 1u))
  typedef uint32_t (*g1)(uint32_t);
  typedef uint32_t (*g2)(uint32_t, uint32_t);
  uint32_t eng = (uint32_t)(uintptr_t)calloc(1, 0xb8);
  log_printf("Engine obj @%08x; chamando Engine::Engine() ...", eng);
  gcall(G(ad->eng_ctor), eng, 0, 0, 0);                       log_printf("Engine::Engine ok");
  log_printf("Engine::InitGL ...");           gcall(G(ad->initgl), eng, 0, 0, 0); log_printf("Engine::InitGL ok"); log_mem("apos InitGL");
  /* tela Sobre/Creditos: "Version: " + Engine+0x7c. O jogo original preenche esse String em -[AppView initGLES] com CFBundleVersion (Info.plist);
     como o loader chama o motor direto, o campo ficava vazio ("Versao:" sem numero). AbyssEngine::String::String(const char*) = 0x6292 (1.1.5) / 0x74a0 (1.1.6). */
  { static const char *ver115 = "1.1.5", *ver116 = "1.1.6"; const char *vs = g_v116 ? ver116 : ver115;
    gcall(G(g_v116 ? 0x74a0u : 0x6292u), eng + 0x7c, (uint32_t)(uintptr_t)vs, 0, 0); log_printf("[versao] Engine+0x7c = \"%s\"", vs); }
  log_printf("Engine::Initialize(OnCreateApplication) ...");
  gcall(G(ad->init), eng, (uint32_t)G(ad->cb_init), 0, 0); log_printf("Engine::Initialize ok");
  if (fontmod_atlas_active()) fontx_install(eng);
  gcall(G(ad->setdestroy), eng, (uint32_t)G(ad->cb_destroy), 0, 0); log_printf("SetOnDestroyApp ok");
  log_mem("engine criada");
  log_printf("== engine criada ==");

  /* --- laco de quadros (AppView drawView -> ApplicationManager::OnUpdate(long long ms)) --- */
  input_set_engine(eng);
  uint32_t am = rd32((uint8_t *)(uintptr_t)eng + 0x40);
  log_printf("ApplicationManager @%08x (engine+0x40)", am);
  if (am) {
    /* ABI Apple: long long em r1:r2 (sem alinhamento par) -> assinatura com dois uint32 */
    typedef void (*upd)(uint32_t, uint32_t, uint32_t);
    upd OnUpdate = (upd)G(ad->onupdate);
    struct timeval t0, t1; gettimeofday(&t0, NULL);
    uint32_t last = 0, vclock = 1000; /* OnUpdate recebe tempo ABSOLUTO em ms (acumula a diferenca) */
    { SceUID t = sceKernelCreateThread("wd", wd_thread, 0x10000100, 0x10000, 0, 0, NULL); if (t >= 0) sceKernelStartThread(t, 0, NULL); }
    audio_init();
    { SceUID t = sceKernelCreateThread("prof", prof_thread, 0x10000100, 0x4000, 0, 0, NULL); if (t >= 0) sceKernelStartThread(t, 0, NULL); }
    SceCtrlData pad; memset(&pad, 0, sizeof pad);
    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG);
    for (int fr = 0; fr < 216000; fr++) {
      gettimeofday(&t1, NULL);
      uint32_t now = (uint32_t)((t1.tv_sec - t0.tv_sec) * 1000 + (t1.tv_usec - t0.tv_usec) / 1000);
      uint32_t dt = now - last; if (dt > 100) dt = 100; if (dt < 1) dt = 1;
      last = now; vclock += dt;
      if (fr < 3) log_mem("antes do quadro");
      if (fr < 5 || fr % 600 == 0) log_printf("frame %d dt=%u t=%u", fr, dt, now);
      g_frame = fr; g_fstart_us = sceKernelGetProcessTimeLow(); memset((void *)g_prof_us, 0, sizeof g_prof_us); g_prof_bytes = 0;
      tramp_trace_on = 0;
      gl_begin_frame();
      gl_trace_frame(fr == 300 || g_want_trace); g_want_trace = 0;
      if (fontmod_atlas_active()) fontx_apply();
      gcall((uint32_t)(uintptr_t)OnUpdate, am, vclock, 0, 0);
      if (fontmod_atlas_active()) fontx_apply();
      input_post_update(am);
      { PROF_BEGIN; audio_pump(); PROF_END(P_PUMP); }
      if (fr < 5 || fr % 600 == 0) log_printf("frame %d ok", fr);
      if (g_want_shot) { char pth[96]; g_want_shot = 0; log_shot_path(pth, sizeof pth); gl_screenshot(pth); }
      input_draw_cursor();
      if (g_after_touch > 0) {
        if (g_after_touch == 320) gl_film_start();
        g_after_touch--;
        { struct mallinfo mi = mallinfo(); log_printf("[hb] fr=%d desenhos=%u usado=%d vram=%uKB", fr, g_draws - g_draws_prev, mi.uordblks, (unsigned)(vglMemFree(VGL_MEM_VRAM) >> 10)); g_draws_prev = g_draws; }
        if (g_after_touch % 20 == 0) gl_film_add();
      }
      { PROF_BEGIN; vglSwapBuffers(GL_FALSE); PROF_END(P_SWAP); }
      if (fr == 1) splash_hide();
      { uint32_t tot = sceKernelGetProcessTimeLow() - g_fstart_us; g_fstart_us = 0; if (tot > 250000u) g_heavy_until_us = sceKernelGetProcessTimeLow() + 2500000u;
        if (tot > 800000u) {
          char tb[300]; tb[0] = 0; for (int k = 0; k < NSAMP && g_samp[k].n; k++) if (g_samp[k].c >= 3) { char e[60]; snprintf(e, sizeof e, " %s=%u(%u)", g_samp[k].n, g_samp[k].c, g_samp[k].chg); if (strlen(tb) + strlen(e) < sizeof tb) strcat(tb, e); }
          log_printf("[prof] quadro %d: total=%ums tex=%u leitura=%u(%uKB) zerar=%u desenho=%u swap=%u audio=%u | amostras(4ms):%s", fr, tot / 1000, g_prof_us[P_TEX] / 1000, g_prof_us[P_READ] / 1000, g_prof_bytes / 1024, g_prof_us[P_ZERO] / 1000, g_prof_us[P_DRAW] / 1000, g_prof_us[P_SWAP] / 1000, g_prof_us[P_PUMP] / 1000, tb);
        }
        memset(g_samp, 0, sizeof g_samp); }
      if (input_frame(am, (touch_fn)G(ad->tbegin), (touch_fn)G(ad->tmove), (touch_fn)G(ad->tend))) { log_printf("saida pedida (L+R+Start)"); break; }
    }
    log_printf("== laco de quadros terminou ==");
  }
  return 0;
}
