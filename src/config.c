#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <psp2/appmgr.h>
#include <psp2/io/stat.h>
#include <psp2/io/fcntl.h>
#include "config.h"
#include "fontmod.h"
#include "log.h"
#include "gl_shims.h"

#define CFG_FILE "ux0:data/gof/config.txt"
#define LANG_DIR "ux0:data/gof/lang"
gof_cfg_t g_cfg = { "en", 0, 0 };
int g_cfg_mode;

static int exists(const char *p) { struct stat st; return stat(p, &st) == 0; }

static int same_file(const char *a, const char *b) {
  FILE *fa = fopen(a, "rb"), *fb = fopen(b, "rb"); int same = fa && fb;
  while (same) { char x[2048], y[2048]; size_t na = fread(x, 1, sizeof x, fa), nb = fread(y, 1, sizeof y, fb); if (na != nb || memcmp(x, y, na)) same = 0; if (na == 0) break; }
  if (fa) fclose(fa); if (fb) fclose(fb); return same;
}
static void copy_file(const char *src, const char *dst) {
  FILE *a = fopen(src, "rb"); if (!a) return;
  FILE *b = fopen(dst, "wb"); if (!b) { fclose(a); return; }
  char buf[4096]; size_t n; while ((n = fread(buf, 1, sizeof buf, a)) > 0) fwrite(buf, 1, n, b);
  fclose(a); fclose(b);
}

/* procura "chave=valor" (valor termina em & espaco ; ou fim) */
static int find_kv(const char *s, const char *key, char *out, size_t cap) {
  size_t kl = strlen(key);
  for (const char *p = s; (p = strstr(p, key)); p++) {
    if (p[kl] != '=' || (p != s && p[-1] != '&' && p[-1] != '=' && p[-1] != '?' && p[-1] != ' ' && p[-1] != '\n' && p[-1] != ';')) continue;
    p += kl + 1; size_t i = 0;
    while (*p && !strchr("&; \r\n", *p) && i + 1 < cap) out[i++] = *p++;
    out[i] = 0; return i > 0;
  }
  return 0;
}

static void apply(const char *s, int *changed) {
  char v[32];
  if (find_kv(s, "lang", v, sizeof v)) {
    for (char *c = v; *c; c++) if (*c >= 'A' && *c <= 'Z') *c += 32;
    int ok = 1; for (char *c = v; *c; c++) if (!((*c >= 'a' && *c <= 'z') || *c == '-' || *c == '_')) ok = 0;
    if (ok && strlen(v) < sizeof g_cfg.lang && strcmp(v, g_cfg.lang)) { strcpy(g_cfg.lang, v); *changed = 1; }
  }
  if (find_kv(s, "debug", v, sizeof v)) {
    int d = (!strcmp(v, "1") || !strcmp(v, "on") || !strcmp(v, "true")) ? 1 : 0;
    if (d != g_cfg.debug) { g_cfg.debug = d; *changed = 1; }
  }
  if (find_kv(s, "ctrl", v, sizeof v)) {
    int c = (!strncmp(v, "phys", 4) || !strcmp(v, "1") || !strncmp(v, "fis", 3)) ? 1 : 0;
    if (c != g_cfg.ctrl) { g_cfg.ctrl = c; *changed = 1; }
  }
}

void config_save(void) {
  FILE *f = fopen(CFG_FILE, "wb"); if (!f) return;
  fprintf(f, "lang=%s\nctrl=%s\ndebug=%d\n", g_cfg.lang, g_cfg.ctrl ? "physical" : "touch", g_cfg.debug ? 1 : 0); fclose(f);
}

/* sceAppMgrGetAppParam so entrega o parametro na primeira chamada: le uma vez e guarda (a tela de configuracoes depende disso) */
const char *config_launch_param(void) {
  static char prm[1100]; static int done;
  if (!done) { done = 1; memset(prm, 0, sizeof prm); sceAppMgrGetAppParam(prm); }
  return prm;
}

int config_peek_debug(void) {
  FILE *f = fopen(CFG_FILE, "rb"); if (!f) return 0;
  char buf[256]; size_t n = fread(buf, 1, sizeof buf - 1, f); buf[n] = 0; fclose(f);
  char v[8]; return find_kv(buf, "debug", v, sizeof v) && !strcmp(v, "1");
}

void config_init(void) {
  sceIoMkdir(LANG_DIR, 0777);
  /* idiomas originais do jogo ficam na pasta de idiomas (gb.lang = ingles); o usuario pode adicionar outros .lang */
  static const struct { const char *src, *name; } orig[] = { {"gb", "en"}, {"de", "de"}, {"es", "es"}, {"fr", "fr"}, {"it", "it"} };
  for (int i = 0; i < 5; i++) {
    char s[96], d[96]; snprintf(s, sizeof s, "ux0:data/gof/app/%s.lang", orig[i].src); snprintf(d, sizeof d, LANG_DIR "/%s.lang", orig[i].name);
    if (!exists(d)) copy_file(s, d);
  }
  static const char *extra[] = { "pt", "pt-pt", "pl", "ru", "zh-cn", "zh-tw", "ar" };
  for (int i = 0; i < 7; i++) {
    char s[64], d[96]; snprintf(s, sizeof s, "app0:data/%s.lang", extra[i]); snprintf(d, sizeof d, LANG_DIR "/%s.lang", extra[i]);
    if (!exists(d)) copy_file(s, d);
    else if (!same_file(s, d)) {                                   /* idioma do VPK mais novo: guarda o anterior como .bak e atualiza */
      char bk[112]; snprintf(bk, sizeof bk, "%s.bak", d); sceIoRemove(bk); sceIoRename(d, bk); copy_file(s, d); log_printf("[cfg] %s atualizado (anterior em %s)", d, bk);
    }
  }  /* portugues vem no VPK; apague lang/pt.lang para restaurar */
  FILE *f = fopen(CFG_FILE, "rb");
  if (f) { char buf[256]; size_t n = fread(buf, 1, sizeof buf - 1, f); buf[n] = 0; fclose(f); int ch = 0; apply(buf, &ch); }
  const char *param = config_launch_param();
  log_printf("[cfg] parametro de lancamento: '%s'", param);
  int changed = 0; apply(param, &changed);
  if (changed || !f) config_save();
  if (!exists(CFG_FILE)) config_save();
  g_cfg_mode = strstr(param, "-config") != NULL;
  char p[96]; snprintf(p, sizeof p, LANG_DIR "/%s.lang", g_cfg.lang);
  log_printf("[cfg] idioma=%s (%s) controles=%s debug=%d", g_cfg.lang, exists(p) ? "arquivo ok" : "arquivo NAO encontrado, usando ingles", g_cfg.ctrl ? "fisico" : "touch", g_cfg.debug);
}

/* 1.1.6: GameText::setLanguage le exatamente 692 textos (1.1.5: 675); se o arquivo tiver menos, o jogo descarta a lista inteira e todo
   getText() devolve nulo (crash ao montar a primeira tela). Os .lang de 675 textos sao completados com os 17 ultimos do gb.lang original. */
extern int g_ios_v116;
#define LANG_N116 692
static size_t lang_count(const unsigned char *d, size_t n, size_t *off675) {
  size_t i = 0, c = 0; if (off675) *off675 = n;
  while (i + 2 <= n) { if (off675 && c == 675) *off675 = i; size_t l = ((size_t)d[i] << 8) | d[i + 1]; if (i + 2 + l > n) break; i += 2 + l; c++; }
  return c;
}
static const char *lang_pad116(const char *p) {
  static char out[96]; static char done_for[96];
  if (!strcmp(done_for, p)) return out;
  FILE *f = fopen(p, "rb"); if (!f) return p;
  fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
  unsigned char *d = malloc(n + 8); if (!d) { fclose(f); return p; }
  if (fread(d, 1, n, f) != (size_t)n) { fclose(f); free(d); return p; } fclose(f);
  size_t c = lang_count(d, n, NULL);
  if (c >= LANG_N116) { free(d); return p; }
  FILE *g = fopen("ux0:data/gof/app/gb.lang", "rb"); if (!g) { free(d); log_printf("[cfg] 1.1.6: gb.lang original ausente, nao da para completar %s", p); return p; }
  fseek(g, 0, SEEK_END); long gn = ftell(g); fseek(g, 0, SEEK_SET);
  unsigned char *e = malloc(gn + 8); if (!e || fread(e, 1, gn, g) != (size_t)gn) { fclose(g); free(d); free(e); return p; } fclose(g);
  size_t off; size_t ec = lang_count(e, gn, &off);
  if (ec != LANG_N116) { free(d); free(e); log_printf("[cfg] 1.1.6: gb.lang original tem %u textos (esperado %d)", (unsigned)ec, LANG_N116); return p; }
  /* traducao dos 17 textos novos (data/tail116_<idioma>.lang); sem ela usa o ingles do gb.lang */
  unsigned char *tl = NULL; long tn = 0;
  { char tp[96]; const char *bn = strrchr(p, '/'); bn = bn ? bn + 1 : p; size_t bl = strlen(bn); if (bl > 5) bl -= 5;
    snprintf(tp, sizeof tp, "app0:data/tail116_%.*s.lang", (int)bl, bn);
    FILE *tf = fopen(tp, "rb");
    if (tf) { fseek(tf, 0, SEEK_END); tn = ftell(tf); fseek(tf, 0, SEEK_SET); tl = malloc(tn + 8);
      if (!tl || fread(tl, 1, tn, tf) != (size_t)tn || lang_count(tl, tn, NULL) != LANG_N116 - 675) { free(tl); tl = NULL; log_printf("[cfg] 1.1.6: %s invalido, usando ingles", tp); }
      fclose(tf); } }
  sceIoMkdir("ux0:data/gof/cache", 0777);
  const char *b = strrchr(p, '/'); b = b ? b + 1 : p;
  snprintf(out, sizeof out, "ux0:data/gof/cache/v116_%s", b);
  FILE *o = fopen(out, "wb"); if (!o) { free(d); free(e); return p; }
  fwrite(d, 1, n, o); if (tl) fwrite(tl, 1, tn, o); else fwrite(e + off, 1, gn - off, o); fclose(o); int tr116 = tl != NULL; free(tl);
  log_printf("[cfg] 1.1.6: %s tem %u textos; completado para %d em %s (+%u textos, %s)", p, (unsigned)c, LANG_N116, out, (unsigned)(LANG_N116 - c), tr116 ? "traduzidos" : "ingles");
  free(d); free(e); snprintf(done_for, sizeof done_for, "%s", p); return out;
}

const char *config_lang_path(const char *orig) {
  size_t L = strlen(orig);
  { const char *fm = fontmod_redirect(orig); if (fm != orig) return fm; }
  if (L < 8 || strcmp(orig + L - 8, "/gb.lang")) return orig;
  static char p[96]; snprintf(p, sizeof p, LANG_DIR "/%s.lang", g_cfg.lang);
  static int logged; if (exists(p)) { if (!logged) { logged = 1; log_printf("[cfg] %s -> %s", orig, p); } return g_ios_v116 ? lang_pad116(p) : p; }
  return orig;
}
