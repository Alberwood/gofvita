/* GoF Vita - Fase 0: diagnostico. Nao roda o jogo ainda.
   Escreve ux0:data/gof/logs/log_AAAAMMDD_HHMMSS.txt */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include "log.h"
#include "probe.h"
#include "ipa.h"
#include "loader.h"
#include <stdio.h>
#include <kubridge.h>
#include <vitaGL.h>
void log_mem(const char *);
#include <psp2/io/stat.h>
#include <psp2/io/fcntl.h>
#define DELTA_ ((uint32_t)(LOAD_BASE - IMG_LO))
#include "audio.h"
#include "splash.h"
#include <psp2/appmgr.h>
#include "config.h"
static void on_fault(KuKernelExceptionContext *c) {
  static const char *tn[] = { "DATA ABORT", "PREFETCH ABORT", "UNDEFINED" };
  log_printf("!!! CRASH: %s  pc=%08x (orig %08x)  lr=%08x (orig %08x)  sp=%08x  FAR=%08x FSR=%08x",
             c->exceptionType < 3 ? tn[c->exceptionType] : "?", c->pc, (c->pc & ~1u) - DELTA_, c->lr, (c->lr & ~1u) - DELTA_, c->sp, c->FAR, c->FSR);
  log_printf("    r0=%08x r1=%08x r2=%08x r3=%08x r4=%08x r5=%08x r6=%08x r7=%08x", c->r0, c->r1, c->r2, c->r3, c->r4, c->r5, c->r6, c->r7);
  log_printf("    r8=%08x r9=%08x r10=%08x r11=%08x r12=%08x", c->r8, c->r9, c->r10, c->r11, c->r12);
  { /* pilha: palavras que parecem enderecos do jogo (traduzidos para o original) */
    uint32_t *sp = (uint32_t *)(uintptr_t)c->sp; int n = 0;
    for (int i = 0; i < 400 && n < 24; i++) {
      uint32_t v = sp[i];
      if (v >= 0x90000000u && v < 0x9016a000u) { log_printf("    stack[%d] = %08x (orig %08x)", i, v, (v & ~1u) - DELTA_); n++; }
    }
  }
  void gl_last_draw_dump(void); gl_last_draw_dump();
  audio_trace_dump();
  log_close();
  sceKernelExitProcess(0);
}

int _newlib_heap_size_user = 176 * 1024 * 1024;
unsigned int sceUserMainThreadStackSize = 4 * 1024 * 1024;

#define IPA_PATH "ux0:data/gof/GalaxyOnFire.ipa"

static uint32_t rd32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

int main(void) {
  power_boost();
  splash_show();
  /* a tela de configuracoes tem log proprio: nao apaga o log da ultima partida */
  log_open(strstr(config_launch_param(), "-config") ? "log_config" : "log");
  log_printf("Galaxy on Fire Vita v" GOF_VERSION " (build " __DATE__ " " __TIME__ ")");


  log_printf("== IPA ==");
  uint32_t sz = 0;
  uint8_t *bin = ipa_read_entry(IPA_PATH, ".app/GalaxyOnFire", &sz);
  if (bin) {
    log_printf("magic=%08x cputype=%u subtype=%u filetype=%u ncmds=%u", rd32(bin),
               rd32(bin + 4), rd32(bin + 8), rd32(bin + 12), rd32(bin + 16));
    /* esperado: feedface 12 6 2 */
    if (rd32(bin) == 0xbebafecau) {   /* binario universal (iOS 1.1.6): outro executavel, ainda sem suporte no loader */
      log_printf("IPA 1.1.6 detectado (Mach-O universal, %u bytes): ainda nao suportado por esta fase; use o IPA 1.1.5", sz);
      { uint32_t na = ((uint32_t)bin[4] << 24) | ((uint32_t)bin[5] << 16) | ((uint32_t)bin[6] << 8) | bin[7];   /* cabecalho fat: campos big-endian */
        for (uint32_t i = 0; i < na && i < 8; i++) { const uint8_t *q = bin + 8 + 20 * i;
          uint32_t v[5]; for (int j = 0; j < 5; j++) v[j] = ((uint32_t)q[4 * j] << 24) | ((uint32_t)q[4 * j + 1] << 16) | ((uint32_t)q[4 * j + 2] << 8) | q[4 * j + 3];
          log_printf("  fatia %u: cputype=%u subtype=%u (%s) offset=%u tamanho=%u", i, v[0], v[1], v[1] == 9 ? "armv7" : (v[1] == 6 ? "armv6" : "?"), v[2], v[3]); } }
      free(bin); log_close(); sceKernelDelayThread(2 * 1000 * 1000); sceKernelExitProcess(0); return 0;
    }
    free(bin);
  }
  for (int t = 0; t < 3; t++) kuKernelRegisterExceptionHandler(t, on_fault, NULL, NULL);
  {
    SceIoStat st;
    if (sceIoGetstat("ux0:data/gof/app/.done", &st) < 0) {
      log_printf("== primeira execucao: extraindo arquivos do IPA ==");
      if (ipa_extract(IPA_PATH, "ux0:data/gof/app") == 0) { FILE *d = fopen("ux0:data/gof/app/.done", "wb"); if (d) fclose(d); }
    }
  }
  config_init();
  if (g_cfg_mode) config_ui_run();
  log_mem("antes do vitaGL");
  log_printf("== vitaGL ==");
  vglInitExtended(0, 960, 544, 0x1000000, SCE_GXM_MULTISAMPLE_NONE);
  vglWaitVblankStart(GL_TRUE);
  log_mem("depois do vitaGL");
  log_printf("vitaGL ok");
  log_printf("== loader ==");
  int r = loader_run(IPA_PATH);
  log_printf("loader_run -> %d", r);
  log_printf("== fim ==");
  log_close();
  sceKernelDelayThread(2 * 1000 * 1000);
  sceKernelExitProcess(0);
  return 0;
}
