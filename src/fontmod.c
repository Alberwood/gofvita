#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <sys/stat.h>
#include "fontmod.h"
#include "config.h"
#include "log.h"

#define CACHE_DIR "ux0:data/gof/cache"
#define CACHE_FILE CACHE_DIR "/main_menu.aei"

static unsigned rd16(const uint8_t *p) { return p[0] | (p[1] << 8); }
static void wr16(uint8_t *p, unsigned v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }

static uint8_t *slurp(const char *path, size_t *n) {
  FILE *f = fopen(path, "rb"); if (!f) return NULL;
  fseek(f, 0, SEEK_END); long L = ftell(f); fseek(f, 0, SEEK_SET);
  if (L <= 0) { fclose(f); return NULL; }
  uint8_t *b = (uint8_t *)malloc((size_t)L);
  if (b && fread(b, 1, (size_t)L, f) != (size_t)L) { free(b); b = NULL; }
  fclose(f); if (b) *n = (size_t)L; return b;
}

static void mark_text(uint8_t *need, const uint8_t *d, size_t n) {   /* .lang: [tam BE16][utf-8]... */
  size_t i = 0;
  while (i + 2 <= n) {
    size_t L = ((size_t)d[i] << 8) | d[i + 1]; i += 2; if (i + L > n) break;
    const uint8_t *p = d + i, *e = p + L;
    while (p < e) {
      unsigned c = *p++;
      if (c >= 0xE0 && e - p >= 2) { c = ((c & 0x0F) << 12) | ((p[0] & 0x3F) << 6) | (p[1] & 0x3F); p += 2; }
      else if (c >= 0xC0 && e - p >= 1) { c = ((c & 0x1F) << 6) | (p[0] & 0x3F); p += 1; }
      need[c >> 3] |= (uint8_t)(1u << (c & 7));
    }
    i += L;
  }
}
static int has(const uint8_t *s, unsigned c) { return (s[c >> 3] >> (c & 7)) & 1; }

int fontmod_build(const char *orig, const char *glyphs, const char *langfile, const char *out) {
  int rc = -1; uint8_t *d = NULL, *g = NULL, *lg = NULL; size_t n = 0, gn = 0, ln = 0;
  uint8_t need[8192]; memset(need, 0, sizeof need);
  d = slurp(orig, &n); g = slurp(glyphs, &gn); lg = slurp(langfile, &ln);
  if (!d || !g || !lg) { log_printf("[fonte] arquivos ausentes (%s=%d %s=%d %s=%d)", orig, d != NULL, glyphs, g != NULL, langfile, lg != NULL); goto done; }
  if (n < 32 || memcmp(d, "AEimage", 8) || d[8] != 1) { log_printf("[fonte] formato inesperado"); goto done; }
  unsigned W = rd16(d + 9), H = rd16(d + 11), nr = rd16(d + 13);
  size_t pix = 15 + 8 * (size_t)nr, o = pix + (size_t)W * H * 4;
  if (o + 4 > n || rd16(d + o) != 1) { log_printf("[fonte] tabela de fontes inesperada"); goto done; }
  o += 2; unsigned N = rd16(d + o); o += 2;
  uint8_t *codes = d + o, *rects = d + o + 2 * (size_t)N;
  if (o + 10 * (size_t)N > n) { log_printf("[fonte] tabela truncada"); goto done; }
  mark_text(need, lg, ln);
  for (unsigned c = 'A'; c <= 'Z'; c++) need[c >> 3] |= (uint8_t)(1u << (c & 7));
  for (unsigned c = 'a'; c <= 'z'; c++) need[c >> 3] |= (uint8_t)(1u << (c & 7));
  for (unsigned c = '0'; c <= '9'; c++) need[c >> 3] |= (uint8_t)(1u << (c & 7));
  for (const char *q = " .,:;-/%+()!?'\""; *q; q++) need[(unsigned char)*q >> 3] |= (uint8_t)(1u << ((unsigned char)*q & 7));
  /* glifos novos pedidos pelo texto e ausentes da fonte original */
  unsigned gc = rd16(g); size_t go[512]; unsigned ng = 0; size_t p = 2;
  for (unsigned i = 0; i < gc && ng < 512; i++) {
    if (p + 4 > gn) break;
    unsigned code = rd16(g + p), w = g[p + 2], h = g[p + 3]; size_t sz = (size_t)w * h;
    if (p + 4 + sz > gn) break;
    int exists = 0; for (unsigned k = 0; k < N; k++) if (rd16(codes + 2 * k) == code) { exists = 1; break; }
    if (!exists && has(need, code)) go[ng++] = p;
    p += 4 + sz;
  }
  /* ordena por largura (maior primeiro) */
  for (unsigned i = 0; i < ng; i++) for (unsigned j = i + 1; j < ng; j++) if (g[go[j] + 2] > g[go[i] + 2]) { size_t t = go[i]; go[i] = go[j]; go[j] = t; }
  uint8_t used[1024]; memset(used, 0, sizeof used);
  unsigned placed = 0, lost = 0;
  for (unsigned i = 0; i < ng; i++) {
    unsigned code = rd16(g + go[i]), w = g[go[i] + 2], h = g[go[i] + 3]; const uint8_t *al = g + go[i] + 4;
    int best = -1; unsigned bw = 0xFFFF, widest = 0; int wk = -1;
    for (unsigned k = 0; k < N && k < sizeof used * 8; k++) {
      unsigned sc = rd16(codes + 2 * k), sw = rd16(rects + 8 * k + 4), sh = rd16(rects + 8 * k + 6);
      if (has(need, sc) || ((used[k >> 3] >> (k & 7)) & 1) || sh != h) continue;
      if (sw >= w && sw < bw) { bw = sw; best = (int)k; }
      if (sw > widest) { widest = sw; wk = (int)k; }
    }
    unsigned gw = w;                                              /* largura final do glifo (pode ser comprimido) */
    if (best < 0 && wk >= 0 && widest * 4 >= w * 3) { best = wk; gw = widest; }     /* sem espaco: comprime ate 25% */
    if (best < 0) { lost++; log_printf("[fonte] sem espaco para U+%04X (largura %u)", code, w); continue; }
    unsigned x = rd16(rects + 8 * best), y = rd16(rects + 8 * best + 2), sw = rd16(rects + 8 * best + 4);
    if (x + sw > W || y + h > H) { lost++; continue; }
    for (unsigned j = 0; j < h; j++) for (unsigned i2 = 0; i2 < sw; i2++) {
      unsigned a = 0;
      if (i2 < gw) {
        if (gw == w) a = al[j * w + i2];
        else { unsigned s0 = i2 * w / gw, s1 = (i2 + 1) * w / gw, t = 0, m = 0; if (s1 <= s0) s1 = s0 + 1;
               for (unsigned q = s0; q < s1 && q < w; q++) { t += al[j * w + q]; m++; } a = m ? t / m : 0; }
      }
      uint8_t *q = d + pix + (((size_t)(y + j)) * W + x + i2) * 4; q[0] = q[1] = q[2] = 255; q[3] = (uint8_t)a;
    }
    wr16(codes + 2 * best, code); wr16(rects + 8 * best + 4, gw);
    used[best >> 3] |= (uint8_t)(1u << (best & 7)); placed++;
  }
  log_printf("[fonte] %u glifos gravados, %u sem espaco (de %u pedidos)", placed, lost, ng);
  { FILE *f = fopen(out, "wb"); if (!f) { log_printf("[fonte] nao consegui gravar %s", out); goto done; }
    size_t w = fwrite(d, 1, n, f); fclose(f); if (w != n) goto done; }
  rc = 0;
done:
  free(d); free(g); free(lg); return rc;
}

const char *fontmod_redirect(const char *orig) {
  static const char suf[] = "/data/textures/main_menu.aei";
  size_t L = strlen(orig);
  if (L < sizeof suf - 1 || strcmp(orig + L - (sizeof suf - 1), suf)) return orig;
  static int st;                                            /* 0 = nao tentou, 1 = ok, 2 = sem modificacao */
  if (!st) {
    st = 2;
    const char *gl = NULL;
    if (!strcmp(g_cfg.lang, "ru")) gl = "app0:data/glyphs_ru.bin";
    else if (!strcmp(g_cfg.lang, "pl") || !strcmp(g_cfg.lang, "pt-pt") || !strcmp(g_cfg.lang, "pt")) gl = "app0:data/glyphs_pl.bin";
    if (gl) {
      char lf[96]; snprintf(lf, sizeof lf, "ux0:data/gof/lang/%s.lang", g_cfg.lang);
      mkdir("ux0:data/gof", 0777); mkdir(CACHE_DIR, 0777);
      if (fontmod_build(orig, gl, lf, CACHE_FILE) == 0) { st = 1; log_printf("[fonte] %s -> %s (idioma %s)", orig, CACHE_FILE, g_cfg.lang); }
    }
  }
  return st == 1 ? CACHE_FILE : orig;
}
