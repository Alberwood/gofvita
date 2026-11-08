/* Tela de configuracoes (abre pelo botao da LiveArea, parametro "-config"): idioma e modo de controle.
   Desenha direto no framebuffer (sem vitaGL), fonte bitmap embutida. */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <psp2/display.h>
#include <psp2/ctrl.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/io/dirent.h>
#include "config.h"
#include "font8x16.h"
#include "log.h"

#define W 960
#define H 544
static uint32_t *fb;

static uint32_t utf8next(const char **s) {
  const unsigned char *p = (const unsigned char *)*s; uint32_t c = *p++;
  if (c >= 0xC0 && c < 0xE0 && (*p & 0xC0) == 0x80) { c = ((c & 0x1F) << 6) | (*p++ & 0x3F); }
  else if (c >= 0xE0) { while ((*p & 0xC0) == 0x80) p++; c = '?'; }
  *s = (const char *)p; return c;
}
static void rect(int x, int y, int w, int h, uint32_t col) {
  for (int j = y; j < y + h && j < H; j++) if (j >= 0) for (int i = x; i < x + w && i < W; i++) if (i >= 0) fb[j * W + i] = col;
}
static int text(int x, int y, int sc, uint32_t col, const char *s) {
  while (*s) {
    uint32_t c = utf8next(&s); if (c < 32 || c > 255) c = '?';
    const unsigned char *g = FONT8x16[c - 32];
    for (int r = 0; r < 16; r++) for (int b = 0; b < 8; b++) if (g[r] & (0x80 >> b)) rect(x + b * sc, y + r * sc, sc, sc, col);
    x += 8 * sc;
  }
  return x;
}
#define RGB(r, g, b) (0xFF000000u | ((b) << 16) | ((g) << 8) | (r))

static const char *lang_name(const char *c) {
  static const struct { const char *c, *n; } t[] = { {"en", "English"}, {"pt", "Português (BR)"}, {"pt-pt", "Português (PT)"}, {"pl", "Polski"}, {"de", "Deutsch"}, {"es", "Español"}, {"fr", "Français"}, {"it", "Italiano"} };
  for (unsigned i = 0; i < sizeof t / sizeof *t; i++) if (!strcmp(t[i].c, c)) return t[i].n;
  return c;
}

#define MAXL 24
static char langs[MAXL][16]; static int nl;
static void scan_langs(void) {
  nl = 0; SceUID d = sceIoDopen("ux0:data/gof/lang");
  if (d >= 0) {
    SceIoDirent e;
    while (nl < MAXL && sceIoDread(d, &e) > 0) {
      size_t L = strlen(e.d_name);
      if (L > 5 && L < 21 && !strcmp(e.d_name + L - 5, ".lang")) { memcpy(langs[nl], e.d_name, L - 5); langs[nl][L - 5] = 0; nl++; }
    }
    sceIoDclose(d);
  }
  if (!nl) { strcpy(langs[0], "en"); nl = 1; }
  for (int i = 0; i < nl; i++) for (int j = i + 1; j < nl; j++) {          /* en primeiro, resto em ordem */
    int a = strcmp(langs[i], "en") == 0 ? -1 : 0, b = strcmp(langs[j], "en") == 0 ? -1 : 0;
    if (b < a || (a == b && strcmp(langs[j], langs[i]) < 0)) { char t[16]; strcpy(t, langs[i]); strcpy(langs[i], langs[j]); strcpy(langs[j], t); }
  }
}

static void draw(int sel, int li) {
  for (int y = 0; y < H; y++) { int v = 14 + y * 30 / H; for (int x = 0; x < W; x++) fb[y * W + x] = RGB(4, v, v + 24); }
  text(60, 40, 3, RGB(255, 255, 255), "Galaxy on Fire - Configurações");
  rect(60, 100, 840, 3, RGB(70, 160, 220));
  const char *lab[3] = { "Idioma", "Controles", "Depuração" };
  char val[3][64]; snprintf(val[0], 64, "< %s >", lang_name(langs[li]));
  snprintf(val[1], 64, "< %s >", g_cfg.ctrl ? "Físico (botões do Vita)" : "Touch (tela)");
  snprintf(val[2], 64, "< %s >", g_cfg.debug ? "Ligada (grava logs)" : "Desligada");
  for (int i = 0; i < 3; i++) {
    int y = 140 + i * 80; int on = (i == sel);
    rect(60, y - 10, 840, 64, on ? RGB(30, 90, 150) : RGB(10, 30, 50));
    text(90, y + 4, 2, RGB(255, 255, 255), lab[i]);
    text(420, y + 4, 2, on ? RGB(255, 230, 120) : RGB(190, 200, 210), val[i]);
  }
  text(60, 392, 2, RGB(170, 190, 210), "Idiomas (.lang): ux0:data/gof/lang");
  text(60, 416, 2, RGB(170, 190, 210), "Depuração: logs e imagens em ux0:data/gof/logs");
  rect(60, 440, 840, 2, RGB(70, 160, 220));
  text(60, 456, 2, RGB(255, 255, 255), "Cima/Baixo: escolher  Esq/Dir ou X: mudar");
  text(60, 490, 2, RGB(255, 255, 255), "START: salvar e sair   O: sair sem salvar");
}

void config_ui_run(void) {
  SceUID blk = sceKernelAllocMemBlock("cfgui", SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW, 0x200000, NULL);
  void *base = NULL;
  if (blk < 0 || sceKernelGetMemBlockBase(blk, &base) < 0 || !base) { log_printf("[cfg] sem memoria de video para a tela de configuracoes"); return; }
  fb = (uint32_t *)base;
  scan_langs();
  int li = 0; for (int i = 0; i < nl; i++) if (!strcmp(langs[i], g_cfg.lang)) li = i;
  sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG);
  int sel = 0, save = 0; unsigned prev = 0xFFFFFFFF; int dirty = 1;
  SceDisplayFrameBuf f; memset(&f, 0, sizeof f); f.size = sizeof f; f.base = base; f.pitch = W; f.pixelformat = SCE_DISPLAY_PIXELFORMAT_A8B8G8R8; f.width = W; f.height = H;
  for (;;) {
    SceCtrlData pad; memset(&pad, 0, sizeof pad); sceCtrlPeekBufferPositive(0, &pad, 1);
    unsigned dn = pad.buttons & ~prev; prev = pad.buttons;
    int d = 0;
    if (dn & SCE_CTRL_UP) { sel = (sel + 2) % 3; dirty = 1; }
    if (dn & SCE_CTRL_DOWN) { sel = (sel + 1) % 3; dirty = 1; }
    if (dn & (SCE_CTRL_RIGHT | SCE_CTRL_CROSS)) d = 1;
    if (dn & SCE_CTRL_LEFT) d = -1;
    if (d) {
      if (sel == 0) li = (li + d + nl) % nl; else if (sel == 1) g_cfg.ctrl = !g_cfg.ctrl; else g_cfg.debug = !g_cfg.debug;
      dirty = 1;
    }
    if (dn & SCE_CTRL_START) { save = 1; break; }
    if (dn & SCE_CTRL_CIRCLE) break;
    if (dirty) { draw(sel, li); sceDisplaySetFrameBuf(&f, SCE_DISPLAY_SETBUF_NEXTFRAME); dirty = 0; }
    sceDisplayWaitVblankStart();
  }
  if (save) { strcpy(g_cfg.lang, langs[li]); config_save(); log_printf("[cfg] salvo pela tela: idioma=%s controles=%s debug=%d", g_cfg.lang, g_cfg.ctrl ? "fisico" : "touch", g_cfg.debug); }
  sceKernelExitProcess(0);
}
