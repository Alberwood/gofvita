/* Tela de configuracoes (abre pelo botao da LiveArea, parametro "-config"): idioma e modo de controle.
   Desenha direto no framebuffer (sem vitaGL), fonte bitmap embutida. */
#ifndef GOF_VERSION
#define GOF_VERSION "?"
#endif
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
#include "font_ext.h"
#include "arabic.h"
#include "arabic_tab.h"
#include <stdlib.h>
#include "log.h"

#define W 960
#define H 544
static uint32_t *fb;

static uint32_t utf8next(const char **s) {
  const unsigned char *p = (const unsigned char *)*s; uint32_t c = *p++;
  if (c >= 0xC0 && c < 0xE0 && (*p & 0xC0) == 0x80) { c = ((c & 0x1F) << 6) | (*p++ & 0x3F); }
  else if (c >= 0xE0 && c < 0xF0 && (p[0] & 0xC0) == 0x80 && (p[1] & 0xC0) == 0x80) { c = ((c & 0x0F) << 12) | ((p[0] & 0x3F) << 6) | (p[1] & 0x3F); p += 2; }
  else if (c >= 0xE0) { while ((*p & 0xC0) == 0x80) p++; c = '?'; }
  *s = (const char *)p; return c;
}
static void rect(int x, int y, int w, int h, uint32_t col) {
  for (int j = y; j < y + h && j < H; j++) if (j >= 0) for (int i = x; i < x + w && i < W; i++) if (i >= 0) fb[j * W + i] = col;
}

/* glifos de idiomas sem fonte bitmap embutida (chines/arabe): vem de data/glyphs_*.bin (alfa 14 px de altura), o mesmo arquivo que o jogo usa */
static uint8_t *gbin; static unsigned gcnt; static const uint8_t *gptr[2600]; static char gbin_lang[16];
static void gbin_load(const char *lang) {
  if (!strcmp(gbin_lang, lang)) return;
  strncpy(gbin_lang, lang, 15); gbin_lang[15] = 0; gcnt = 0;
  if (gbin) { free(gbin); gbin = NULL; }
  const char *f = !strcmp(lang, "zh-cn") ? "app0:data/glyphs_zhs.bin" : !strcmp(lang, "zh-tw") ? "app0:data/glyphs_zht.bin" : !strcmp(lang, "ar") ? "app0:data/glyphs_ar.bin" : NULL;
  if (!f) return;
  FILE *fp = fopen(f, "rb"); if (!fp) return;
  fseek(fp, 0, SEEK_END); long n = ftell(fp); fseek(fp, 0, SEEK_SET);
  gbin = (uint8_t *)malloc((size_t)n); if (!gbin || fread(gbin, 1, (size_t)n, fp) != (size_t)n) { free(gbin); gbin = NULL; fclose(fp); return; }
  fclose(fp);
  unsigned cnt = gbin[0] | (gbin[1] << 8); size_t p = 2;
  for (unsigned i = 0; i < cnt && i < 2600 && p + 4 <= (size_t)n; i++) { gptr[gcnt++] = gbin + p; p += 4 + (size_t)gbin[p + 2] * gbin[p + 3]; }
}
static const uint8_t *gb_find(unsigned c) {
  for (unsigned i = 0; i < gcnt; i++) if ((unsigned)(gptr[i][0] | (gptr[i][1] << 8)) == c) return gptr[i];
  if (c >= 0xFE70 && c <= 0xFEFC) {                                   /* forma ausente: usa a letra-base */
    for (unsigned b = 0; b < 42; b++) for (int f = 0; f < 4; f++) if (AR_FORMS[b][f] == c) return gb_find(0x621 + b);
  }
  return NULL;
}
static int cp_ok(unsigned c) {
  if (c >= 32 && c <= 255) return 1;
  for (int k = 0; k < FONT_EXT_N; k++) if (FONT_EXT[k].code == c) return 1;
  return gb_find(c) != NULL;
}
static int decode(const char *s, uint16_t *o, int max) {
  int n = 0; while (*s && n < max) o[n++] = (uint16_t)utf8next(&s); return n;
}
static int shape_ar(uint16_t *c, int n) {
  if (!arabic_has(c, n)) return n;
  uint16_t t[256]; arabic_visual(c, n, t); memcpy(c, t, (size_t)n * 2); return n;
}
static int str_ok(const char *s) {                                   /* todos os caracteres (ja ligados, no caso do arabe) tem glifo */
  uint16_t c[256]; int n = decode(s, c, 255); n = shape_ar(c, n);
  for (int i = 0; i < n; i++) if (!cp_ok(c[i])) return 0;
  return 1;
}
static void blend(int x, int y, uint32_t col, unsigned a) {
  if (x < 0 || y < 0 || x >= W || y >= H) return;
  uint32_t d = fb[y * W + x]; unsigned r = (col & 255), g = (col >> 8) & 255, b = (col >> 16) & 255;
  unsigned dr = d & 255, dg = (d >> 8) & 255, db = (d >> 16) & 255;
  fb[y * W + x] = 0xFF000000u | (((db * (255 - a) + b * a) / 255) << 16) | (((dg * (255 - a) + g * a) / 255) << 8) | ((dr * (255 - a) + r * a) / 255);
}
static int text(int x, int y, int sc, uint32_t col, const char *s) {
  uint16_t cp[256]; int n = decode(s, cp, 255); n = shape_ar(cp, n);
  for (int i = 0; i < n; i++) {
    uint32_t c = cp[i]; const unsigned char *g = NULL;
    if (c > 255) { for (int k = 0; k < FONT_EXT_N; k++) if (FONT_EXT[k].code == c) { g = FONT_EXT[k].g; break; } }
    if (!g && c > 255) {
      const uint8_t *e = gb_find(c);
      if (e) {
        unsigned w = e[2], h = e[3]; const uint8_t *al = e + 4;
        /* glifo do Symbian ampliado (0,75 x escala) com filtro bilinear, para ficar do tamanho do texto latino de 16 px */
        int nw = (int)(w * (unsigned)sc * 3 / 4), nh = (int)(h * (unsigned)sc * 3 / 4); if (nw < 1) nw = 1; if (nh < 1) nh = 1;
        int oy = (16 * sc - nh) / 2; if (oy < 0) oy = 0;
        for (int j = 0; j < nh; j++) for (int k = 0; k < nw; k++) {
          int fx = (int)(((k * 2 + 1) * (int)w * 128) / nw) - 128, fy = (int)(((j * 2 + 1) * (int)h * 128) / nh) - 128;   /* coordenadas 24.8 do centro do pixel */
          int x0 = fx >> 8, y0 = fy >> 8, tx = fx & 255, ty = fy & 255; unsigned a[4];
          for (int q = 0; q < 4; q++) { int xx = x0 + (q & 1), yy = y0 + (q >> 1); xx = xx < 0 ? 0 : xx >= (int)w ? (int)w - 1 : xx; yy = yy < 0 ? 0 : yy >= (int)h ? (int)h - 1 : yy; a[q] = al[yy * (int)w + xx]; }
          unsigned v = (a[0] * (256 - tx) * (256 - ty) + a[1] * tx * (256 - ty) + a[2] * (256 - tx) * ty + a[3] * tx * ty) >> 16;
          if (v) blend(x + k, y + oy + j, col, v);
        }
        x += nw + sc; continue;
      }
    }
    if (!g) { if (c < 32 || c > 255) c = '?'; g = FONT8x16[c - 32]; }
    for (int r = 0; r < 16; r++) for (int b = 0; b < 8; b++) if (g[r] & (0x80 >> b)) rect(x + b * sc, y + r * sc, sc, sc, col);
    x += 8 * sc;
  }
  return x;
}
#define RGB(r, g, b) (0xFF000000u | ((b) << 16) | ((g) << 8) | (r))

static const char *lang_name(const char *c) {
  static const struct { const char *c, *n; } t[] = { {"en", "English"}, {"pt", "Português (BR)"}, {"pt-pt", "Português (PT)"}, {"de", "Deutsch"}, {"es", "Español"}, {"fr", "Français"}, {"it", "Italiano"}, {"pl", "Polski"}, {"ru", "Русский"}, {"zh-cn", "简体中文"}, {"zh-tw", "繁體中文"}, {"ar", "العربية"} };
  for (unsigned i = 0; i < sizeof t / sizeof *t; i++) if (!strcmp(t[i].c, c)) return t[i].n;
  return c;
}

/* textos da tela de configuracoes por idioma (o idioma mostrado acompanha o idioma selecionado na lista) */
typedef struct { const char *code, *title, *l_lang, *l_ctrl, *l_dbg, *touch, *phys, *on, *off, *h_lang, *h_dbg, *nav1, *nav2; } ui_t;
static const ui_t UI[] = {
  { "en", "Galaxy on Fire - Settings", "Language", "Controls", "Debug", "Touch (screen)", "Physical (Vita buttons)", "On (saves logs)", "Off",
    "Languages (.lang): ux0:data/gof/lang", "Debug: logs and images in ux0:data/gof/logs", "Up/Down: select  Left/Right or X: change", "START: save and exit   O: exit without saving" },
  { "pt", "Galaxy on Fire - Configurações", "Idioma", "Controles", "Depuração", "Touch (tela)", "Físico (botões do Vita)", "Ligada (grava logs)", "Desligada",
    "Idiomas (.lang): ux0:data/gof/lang", "Depuração: logs e imagens em ux0:data/gof/logs", "Cima/Baixo: escolher  Esq/Dir ou X: mudar", "START: salvar e sair   O: sair sem salvar" },
  { "pt-pt", "Galaxy on Fire - Definições", "Idioma", "Controlos", "Depuração", "Toque (ecrã)", "Físico (botões da Vita)", "Ligada (grava registos)", "Desligada",
    "Idiomas (.lang): ux0:data/gof/lang", "Depuração: registos e imagens em ux0:data/gof/logs", "Cima/Baixo: escolher  Esq/Dir ou X: alterar", "START: guardar e sair   O: sair sem guardar" },
  { "de", "Galaxy on Fire - Einstellungen", "Sprache", "Steuerung", "Debug", "Touch (Bildschirm)", "Physisch (Vita-Tasten)", "An (speichert Logs)", "Aus",
    "Sprachen (.lang): ux0:data/gof/lang", "Debug: Logs und Bilder in ux0:data/gof/logs", "Hoch/Runter: wählen  Links/Rechts oder X: ändern", "START: speichern und beenden   O: abbrechen" },
  { "es", "Galaxy on Fire - Ajustes", "Idioma", "Controles", "Depuración", "Táctil (pantalla)", "Físico (botones de Vita)", "Activada (guarda registros)", "Desactivada",
    "Idiomas (.lang): ux0:data/gof/lang", "Depuración: registros e imágenes en ux0:data/gof/logs", "Arriba/Abajo: elegir  Izq/Der o X: cambiar", "START: guardar y salir   O: salir sin guardar" },
  { "fr", "Galaxy on Fire - Paramètres", "Langue", "Commandes", "Débogage", "Tactile (écran)", "Physique (boutons Vita)", "Activé (enregistre les logs)", "Désactivé",
    "Langues (.lang) : ux0:data/gof/lang", "Débogage : logs et images dans ux0:data/gof/logs", "Haut/Bas : choisir  Gauche/Droite ou X : changer", "START : sauvegarder   O : quitter sans sauvegarder" },
  { "it", "Galaxy on Fire - Impostazioni", "Lingua", "Controlli", "Debug", "Touch (schermo)", "Fisico (tasti Vita)", "Attivo (salva i log)", "Disattivo",
    "Lingue (.lang): ux0:data/gof/lang", "Debug: log e immagini in ux0:data/gof/logs", "Su/Giù: scegli  Sinistra/Destra o X: cambia", "START: salva ed esci   O: esci senza salvare" },
  { "pl", "Galaxy on Fire - Ustawienia", "Język", "Sterowanie", "Debugowanie", "Dotykowe (ekran)", "Fizyczne (przyciski Vita)", "Włączone (zapisuje logi)", "Wyłączone",
    "Języki (.lang): ux0:data/gof/lang", "Debugowanie: logi i obrazy w ux0:data/gof/logs", "Góra/Dół: wybierz  Lewo/Prawo lub X: zmień", "START: zapisz i wyjdź   O: wyjdź bez zapisu" },
  { "zh-cn", "Galaxy on Fire - 设置", "语言", "控制", "调试", "触摸", "按键", "开启", "关闭", "语言: ux0:data/gof/lang", "调试: ux0:data/gof/logs", "上/下: 选择  左/右 或 X: 更改", "START: 保存并退出   O: 不保存退出" },
  { "zh-tw", "Galaxy on Fire - 設定", "語言", "控制", "除錯", "觸控", "按鍵", "開啟", "關閉", "語言: ux0:data/gof/lang", "除錯: ux0:data/gof/logs", "上/下: 選擇  左/右 或 X: 更改", "START: 儲存並關閉   O: 不儲存關閉" },
  { "ar", "Galaxy on Fire - الإعدادات", "اللغة", "التحكم", "التصحيح", "لمس", "أزرار الجهاز", "تشغيل (يسجل الأحداث)", "إيقاف",
    "اللغات: ux0:data/gof/lang", "التصحيح: ux0:data/gof/logs", "أعلى/أسفل: اختيار   يسار/يمين أو X: تغيير", "START: حفظ وخروج   O: خروج بدون حفظ" },
  { "ru", "Galaxy on Fire - Настройки", "Язык", "Управление", "Отладка", "Сенсор (экран)", "Кнопки (кнопки Vita)", "Вкл. (пишет журнал)", "Выкл.",
    "Языки (.lang): ux0:data/gof/lang", "Отладка: журналы и снимки в ux0:data/gof/logs", "Вверх/Вниз: выбор  Влево/Вправо или X: смена", "START: сохранить и выйти   O: выйти без сохранения" },
};
static const ui_t *ui_for(const char *c) {
  for (unsigned i = 0; i < sizeof UI / sizeof *UI; i++) if (!strcmp(UI[i].code, c)) return &UI[i];
  return &UI[0];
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
  const ui_t *u = ui_for(langs[li]); const ui_t *en = &UI[0];
  gbin_load(langs[li]);
  #define PK(f) (u->f[0] && str_ok(u->f) ? u->f : en->f)
  for (int y = 0; y < H; y++) { int v = 14 + y * 30 / H; for (int x = 0; x < W; x++) fb[y * W + x] = RGB(4, v, v + 24); }
  text(60, 40, 3, RGB(255, 255, 255), PK(title));
  { char vs[24]; snprintf(vs, sizeof vs, "v%s", GOF_VERSION); text(900 - (int)strlen(vs) * 16, 64, 2, RGB(170, 190, 210), vs); }
  rect(60, 100, 840, 3, RGB(70, 160, 220));
  const char *lab[3] = { PK(l_lang), PK(l_ctrl), PK(l_dbg) };
  char val[3][64]; snprintf(val[0], 64, "< %s >", lang_name(langs[li]));
  snprintf(val[1], 64, "< %s >", g_cfg.ctrl ? PK(phys) : PK(touch));
  snprintf(val[2], 64, "< %s >", g_cfg.debug ? PK(on) : PK(off));
  for (int i = 0; i < 3; i++) {
    int y = 140 + i * 80; int on = (i == sel);
    rect(60, y - 10, 840, 64, on ? RGB(30, 90, 150) : RGB(10, 30, 50));
    text(90, y + 4, 2, RGB(255, 255, 255), lab[i]);
    text(420, y + 4, 2, on ? RGB(255, 230, 120) : RGB(190, 200, 210), val[i]);
  }
  text(60, 364, 2, RGB(170, 190, 210), PK(h_lang));
  text(60, 402, 2, RGB(170, 190, 210), PK(h_dbg));
  rect(60, 440, 840, 2, RGB(70, 160, 220));
  text(60, 456, 2, RGB(255, 255, 255), PK(nav1));
  text(60, 490, 2, RGB(255, 255, 255), PK(nav2));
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
