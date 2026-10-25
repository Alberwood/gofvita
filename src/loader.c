/* Fase 1: carrega o Mach-O do iOS em LOAD_BASE, aplica rebase, liga imports a shims.
   NAO executa nenhum codigo do jogo. */
#include <sys/time.h>
void log_mem(const char *);
#include <stdint.h>
#include "log.h"
#include <psp2/kernel/threadmgr.h>
extern volatile const char *g_last_shim; extern volatile uint32_t g_shim_count;
static volatile int g_frame = -1;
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

int loader_run(const char *ipa_path) {
  uint32_t binsz = 0;
  uint8_t *bin = ipa_read_entry(ipa_path, ".app/GalaxyOnFire", &binsz);
  if (!bin) return -1;
  if (rd32(bin) != 0xfeedface) { log_printf("magic invalido"); return -1; }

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
    } else if (cmd == 5) {                    /* LC_UNIXTHREAD: pc = estado[15] */
      entry = rd32(bin + off + 16 + 15 * 4);
    }
    off += sz;
  }
  log_printf("entry pc (original) = %08x -> %08x", entry, entry + DELTA);

  /* --- rebase --- */
  uint32_t rsz; uint8_t *rb = read_file("app0:data/rebase_addrs.bin", &rsz);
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
  uint32_t esz; uint8_t *et = read_file("app0:data/extern_relocs.tsv", &esz);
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
  uint32_t isz; uint8_t *it = read_file("app0:data/import_slots.tsv", &isz);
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
  stubs_set_names(unres, nunres, DELTA);
  kuKernelCpuUnrestrictedMemcpy(stubblk, stubbuf, STUB_SIZE * nunres);
  kuKernelFlushCaches(stubblk, 0x10000);
  kuKernelCpuUnrestrictedMemcpy(trampblk, trampbuf, TRAMP_SIZE * ntramp);
  kuKernelFlushCaches(trampblk, 0x10000);
  log_printf("imports: %u com shim, %u com stub de rastreio, %u dados falsos", nres, nunres, ndata);

  /* --- copia para memoria final --- */
  uint32_t tsz = 0x16a000, dsz = 0x3d000;
  uint8_t *tb = alloc_fixed("gof_text", SCE_KERNEL_MEMBLOCK_TYPE_USER_RX, LOAD_BASE, tsz);
  uint8_t *db = alloc_fixed("gof_data", 0x0C20D060, LOAD_BASE + tsz, dsz);
  if (!tb || !db) return -1;
  kuKernelCpuUnrestrictedMemcpy(tb, img, tsz);
  memcpy(db, img + tsz, dsz);
  kuKernelFlushCaches(tb, tsz);
  log_printf("imagem copiada: texto %p, dados %p", tb, db);

  /* --- verificacoes --- */
  int ok = memcmp(tb, img, 64) == 0;                       /* texto lido de volta */
  uint32_t mi = 0x16b01c - IMG_LO, goodinit = 0;
  for (int i = 0; i < 28; i++) {
    uint32_t f = rd32(img + mi + 4 * i);
    if (f >= LOAD_BASE && f < LOAD_BASE + tsz) goodinit++;
  }
  log_printf("verificacao: leitura do texto %s; static initializers validos %u/28", ok ? "ok" : "DIFERENTE", goodinit);
  /* amostra: palavra rebaseada em 0x16b4e8 (la_symbol_ptr[0]) e primeira instrucao da funcao de entrada */
  log_printf("amostra: stub[0] pool=%08x  inicio __text=%02x%02x", rd32(img + 0x1206d8 + 8 - IMG_LO),
             tb[0x2884 - IMG_LO], tb[0x2885 - IMG_LO]);
  log_printf("== imagem pronta ==");

  /* --- Fase 2a: static initializers --- */
  typedef void (*initfn)(void);
  for (int i = 0; i < 28; i++) {
    uint32_t f = rd32(img + mi + 4 * i);
    log_printf("init %d: %08x (orig %08x) ...", i, f, (f & ~1u) - DELTA);
    ((initfn)(uintptr_t)f)();
    log_printf("init %d: ok", i);
  }
  log_mem("apos static init");
  log_printf("== static initializers concluidos ==");

  /* --- Fase 2b: sequencia do AppView initGLES (sem ObjC) --- */
  #define G(a) ((uintptr_t)((a) + DELTA) | 1u)
  typedef uint32_t (*g1)(uint32_t);
  typedef uint32_t (*g2)(uint32_t, uint32_t);
  uint32_t eng = (uint32_t)(uintptr_t)calloc(1, 0xb8);
  log_printf("Engine obj @%08x; chamando Engine::Engine() ...", eng);
  ((g1)G(0x8cec))(eng);                       log_printf("Engine::Engine ok");
  log_printf("Engine::InitGL ...");           ((g1)G(0x8794))(eng); log_printf("Engine::InitGL ok"); log_mem("apos InitGL");
  log_printf("Engine::Initialize(OnCreateApplication) ...");
  ((g2)G(0x8764))(eng, (uint32_t)G(0x19c98)); log_printf("Engine::Initialize ok");
  ((g2)G(0x8784))(eng, (uint32_t)G(0x1a34c)); log_printf("SetOnDestroyApp ok");
  log_mem("engine criada");
  log_printf("== engine criada ==");

  /* --- Fase 3a: laco de quadros (AppView drawView -> ApplicationManager::OnUpdate(long long ms)) --- */
  uint32_t am = rd32((uint8_t *)(uintptr_t)eng + 0x40);
  log_printf("ApplicationManager @%08x (engine+0x40)", am);
  if (am) {
    /* ABI Apple: long long em r1:r2 (sem alinhamento par) -> assinatura com dois uint32 */
    typedef void (*upd)(uint32_t, uint32_t, uint32_t);
    upd OnUpdate = (upd)G(0x6ae6);
    struct timeval t0, t1; gettimeofday(&t0, NULL);
    uint32_t last = 0;
    { SceUID t = sceKernelCreateThread("wd", wd_thread, 0x10000100, 0x10000, 0, 0, NULL); if (t >= 0) sceKernelStartThread(t, 0, NULL); }
    SceCtrlData pad; memset(&pad, 0, sizeof pad);
    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG);
    for (int fr = 0; fr < 216000; fr++) {
      gettimeofday(&t1, NULL);
      uint32_t now = (uint32_t)((t1.tv_sec - t0.tv_sec) * 1000 + (t1.tv_usec - t0.tv_usec) / 1000);
      uint32_t dt = now - last; if (dt > 100) dt = 100; if (dt < 1) dt = 1;
      last = now;
      if (fr < 3) log_mem("antes do quadro");
      if (fr < 5 || fr % 600 == 0) log_printf("frame %d dt=%u t=%u", fr, dt, now);
      g_frame = fr;
      tramp_trace_on = (fr < 3);
      OnUpdate(am, dt, 0);
      if (fr < 5 || fr % 600 == 0) log_printf("frame %d ok", fr);
      if (fr < 4 || fr == 30 || fr == 120 || fr == 600) {
        static const int pts[5][2] = {{480, 272}, {200, 100}, {760, 440}, {480, 60}, {300, 400}};
        unsigned char px[4]; char b[160]; int o = 0;
        for (int k = 0; k < 5; k++) { px[0] = px[1] = px[2] = px[3] = 0; glReadPixels(pts[k][0], pts[k][1], 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px); o += snprintf(b + o, sizeof b - o, " %02x%02x%02x%02x", px[0], px[1], px[2], px[3]); }
        log_printf("[pix] frame %d:%s", fr, b);
      }
      vglSwapBuffers(GL_FALSE);
      sceCtrlPeekBufferPositive(0, &pad, 1);
      if ((pad.buttons & (SCE_CTRL_LTRIGGER | SCE_CTRL_RTRIGGER | SCE_CTRL_START)) == (SCE_CTRL_LTRIGGER | SCE_CTRL_RTRIGGER | SCE_CTRL_START)) { log_printf("saida pedida (L+R+Start)"); break; }
    }
    log_printf("== laco de quadros terminou ==");
  }
  return 0;
}
