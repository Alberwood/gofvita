#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <sys/stat.h>
#include "fontmod.h"
#include "arabic_tab.h"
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

/* Os glifos nativos do iOS tem tracos com alfa de pico 218 (nao 255): glifos gerados por nos com traco cheio (255 em pelo menos metade
   dos pixels visiveis) ficavam mais brancos que a fonte original. Eles sao normalizados para o mesmo pico (218). */
#define GLYPH_PEAK 218u
static int glyph_full(const uint8_t *al, size_t sz) {
  size_t nz = 0, full = 0;
  for (size_t i = 0; i < sz; i++) if (al[i]) { nz++; if (al[i] == 255) full++; }
  return nz && full * 2 >= nz;
}
static unsigned glyph_norm(unsigned a, int on) { return on ? (a * GLYPH_PEAK + 127) / 255 : a; }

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
    int norm = glyph_full(al, (size_t)w * h);
    for (unsigned j = 0; j < h; j++) for (unsigned i2 = 0; i2 < sw; i2++) {
      unsigned a = 0;
      if (i2 < gw) {
        if (gw == w) a = al[j * w + i2];
        else { unsigned s0 = i2 * w / gw, s1 = (i2 + 1) * w / gw, t = 0, m = 0; if (s1 <= s0) s1 = s0 + 1;
               for (unsigned q = s0; q < s1 && q < w; q++) { t += al[j * w + q]; m++; } a = m ? t / m : 0; }
      }
      uint8_t *q = d + pix + (((size_t)(y + j)) * W + x + i2) * 4; q[0] = q[1] = q[2] = 255; q[3] = (uint8_t)glyph_norm(a, norm);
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


#define ATLAS_FILE "ux0:data/gof/app/data/textures/fontx.aei"
static int g_atlas_on;
int fontmod_atlas_active(void) { return g_atlas_on; }
const char *fontmod_atlas_path(void) { return "data/textures/fontx.aei"; }

/* Fonte propria: atlas novo (1024x1024, igual ao cabecalho do main_menu.aei) com TODOS os glifos (os 160 originais + os do idioma);
   o main_menu.aei servido ao jogo so troca a tabela da fonte, que passa a apontar para o atlas novo. */
/* percentual aplicado aos glifos nativos do Symbian (17-20 px) para caberem nas caixas desenhadas para a fonte latina de 14 px */
static void lang_pct(unsigned *px, unsigned *py) {
  *px = *py = 100;
  /* ru/pl: glifos ja gerados no tamanho e estilo da fonte iOS (14 px, sem suavizacao): sem reducao */
  if (!strcmp(g_cfg.lang, "zh-cn") || !strcmp(g_cfg.lang, "zh-tw")) { *px = 80; *py = 80; }
  else if (!strcmp(g_cfg.lang, "ar")) { *px = 80; *py = 85; }
}
/* reducao por media de area (alfa) */
static void shrink_alpha(const uint8_t *src, unsigned w, unsigned h, uint8_t *dst, unsigned nw, unsigned nh) {
  for (unsigned y = 0; y < nh; y++) for (unsigned x = 0; x < nw; x++) {
    unsigned x0 = x * w / nw, x1 = (x + 1) * w / nw, y0 = y * h / nh, y1 = (y + 1) * h / nh; if (x1 <= x0) x1 = x0 + 1; if (y1 <= y0) y1 = y0 + 1;
    unsigned sum = 0, cnt = 0; for (unsigned j = y0; j < y1 && j < h; j++) for (unsigned k = x0; k < x1 && k < w; k++) { sum += src[j * w + k]; cnt++; }
    dst[y * nw + x] = cnt ? (uint8_t)(sum / cnt) : 0;
  }
}
int fontmod_build_atlas(const char *orig, const char *glyphs, const char *atlas_out, const char *menu_out, int flags) {
  const int alias_arabic = flags & 1, override_orig = flags & 2;
  int rc = -1; uint8_t *d = NULL, *g = NULL, *at = NULL, *tab = NULL; size_t n = 0, gn = 0;
  d = slurp(orig, &n); g = slurp(glyphs, &gn);
  if (!d || !g) { log_printf("[fonte] arquivos ausentes (%s=%d %s=%d)", orig, d != NULL, glyphs, g != NULL); goto done; }
  if (n < 32 || memcmp(d, "AEimage", 8) || d[8] != 1) goto done;
  unsigned W = rd16(d + 9), H = rd16(d + 11), nr = rd16(d + 13);
  size_t pix = 15 + 8 * (size_t)nr, o = pix + (size_t)W * H * 4;
  if (W != 1024 || H != 1024 || o + 4 > n || rd16(d + o) != 1) { log_printf("[fonte] main_menu.aei inesperado (%ux%u)", W, H); goto done; }
  size_t o_nf = o; o += 2; unsigned N = rd16(d + o); o += 2;
  const uint8_t *codes = d + o, *rects = d + o + 2 * (size_t)N;
  if (o + 10 * (size_t)N > n) goto done;
  unsigned gc = rd16(g);
  unsigned cap = N + gc + 64;
  static uint8_t ovr[65536]; memset(ovr, 0, sizeof ovr);
  if (override_orig) { size_t q = 2; for (unsigned i = 0; i < gc && q + 4 <= gn; i++) { ovr[rd16(g + q)] = 1; q += 4 + (size_t)g[q + 2] * g[q + 3]; } }   /* glifos do idioma substituem os de mesmo codigo da fonte original */
  at = (uint8_t *)calloc((size_t)W * H, 4);
  tab = (uint8_t *)calloc(cap, 10);                           /* codigos (2) + retangulos (8) montados abaixo */
  uint16_t *tc = (uint16_t *)calloc(cap, 2); uint16_t (*tr)[4] = (uint16_t (*)[4])calloc(cap, 8);
  if (!at || !tab || !tc || !tr) { free(tc); free(tr); goto done; }
  unsigned total = 0, cx = 2, cy = 2; const unsigned GAP = 2, RH = 24 + GAP;
  /* glifos originais */
  for (unsigned i = 0; i < N; i++) {
    unsigned code = rd16(codes + 2 * i), x = rd16(rects + 8 * i), y = rd16(rects + 8 * i + 2), w = rd16(rects + 8 * i + 4), h = rd16(rects + 8 * i + 6);
    if (h > 14 || w > 64 || x + w > W || y + h > H || (override_orig && ovr[code])) continue;
    if (cx + w + GAP > W) { cx = 2; cy += RH; }
    if (cy + h > H) break;
    for (unsigned j = 0; j < h; j++) memcpy(at + (((size_t)(cy + j)) * W + cx) * 4, d + pix + (((size_t)(y + j)) * W + x) * 4, (size_t)w * 4);
    tc[total] = (uint16_t)code; tr[total][0] = (uint16_t)cx; tr[total][1] = (uint16_t)cy; tr[total][2] = (uint16_t)w; tr[total][3] = (uint16_t)h; total++;
    cx += w + GAP;
  }
  /* glifos do idioma */
  size_t p = 2; unsigned added = 0, lost = 0;
  for (unsigned i = 0; i < gc; i++) {
    if (p + 4 > gn) break;
    unsigned code = rd16(g + p), w = g[p + 2], h = g[p + 3]; size_t sz = (size_t)w * h;
    if (p + 4 + sz > gn) break;
    const uint8_t *al = g + p + 4; p += 4 + sz;
    uint8_t sbuf[64 * 64];
    { unsigned pxx, pyy; lang_pct(&pxx, &pyy);
      if ((pxx < 100 || pyy < 100) && w && h && w <= 64 && h <= 64) { unsigned nw = (w * pxx + 50) / 100, nh = (h * pyy + 50) / 100; if (nw < 1) nw = 1; if (nh < 1) nh = 1; shrink_alpha(al, w, h, sbuf, nw, nh); al = sbuf; w = nw; h = nh; } }
    int exists = 0; for (unsigned k = 0; k < total; k++) if (tc[k] == code) { exists = 1; break; }
    if (exists || total >= cap) continue;
    if (cx + w + GAP > W) { cx = 2; cy += RH; }
    if (cy + h > H) { lost++; continue; }
    int norm2 = glyph_full(al, (size_t)w * h);
    for (unsigned j = 0; j < h; j++) for (unsigned k = 0; k < w; k++) { uint8_t *q = at + (((size_t)(cy + j)) * W + cx + k) * 4; q[0] = q[1] = q[2] = 255; q[3] = (uint8_t)glyph_norm(al[j * w + k], norm2); }
    tc[total] = (uint16_t)code; tr[total][0] = (uint16_t)cx; tr[total][1] = (uint16_t)cy; tr[total][2] = (uint16_t)w; tr[total][3] = (uint16_t)h; total++; added++;
    cx += w + GAP;
  }
  if (alias_arabic) {                                         /* formas ausentes na fonte usam a letra-base (ou outra forma); a base ausente usa uma forma existente */
    for (unsigned b = 0; b < 42; b++) {
      unsigned base = 0x621 + b; int idx[5]; unsigned cd[5] = { base, AR_FORMS[b][1], AR_FORMS[b][2], AR_FORMS[b][3], AR_FORMS[b][0] };
      int any = -1;
      for (int f = 0; f < 5; f++) { idx[f] = -1; if (!cd[f]) continue; for (unsigned k = 0; k < total; k++) if (tc[k] == cd[f]) { idx[f] = (int)k; if (any < 0) any = (int)k; break; } }
      if (any < 0) continue;
      /* a letra-base so serve para medir a largura na quebra de linha (o desenho usa as formas): usa a forma de largura mais proxima da media */
      int pick = idx[0] >= 0 ? idx[0] : any; { unsigned sum = 0, cnt = 0; for (int f = 1; f < 5; f++) if (idx[f] >= 0) { sum += tr[idx[f]][2]; cnt++; }
        if (cnt) { unsigned avg = sum / cnt, bd = 999; for (int f = 1; f < 5; f++) if (idx[f] >= 0) { unsigned dd = tr[idx[f]][2] > avg ? tr[idx[f]][2] - avg : avg - tr[idx[f]][2]; if (dd < bd) { bd = dd; pick = idx[f]; } } } }
      if (idx[0] >= 0) memcpy(tr[idx[0]], tr[pick], 8);
      for (int f = 0; f < 4; f++) {
        if (!cd[f] || idx[f] >= 0 || total >= cap) continue;
        int from = pick;
        tc[total] = (uint16_t)cd[f]; memcpy(tr[total], tr[from], 8); total++;
      }
    }
  }
  log_printf("[fonte] atlas: %u glifos (%u do idioma, %u sem espaco)", total, added, lost);
  { FILE *f = fopen(atlas_out, "wb"); if (!f) { log_printf("[fonte] nao consegui gravar %s", atlas_out); goto done2; }
    uint8_t h0[15]; memcpy(h0, "AEimage\0", 8); h0[8] = 1; wr16(h0 + 9, W); wr16(h0 + 11, H); wr16(h0 + 13, 0);
    uint8_t t4[4]; wr16(t4, 1); wr16(t4 + 2, total);
    fwrite(h0, 1, 15, f); fwrite(at, 4, (size_t)W * H, f); fwrite(t4, 1, 4, f);
    for (unsigned i = 0; i < total; i++) { uint8_t b2[2]; wr16(b2, tc[i]); fwrite(b2, 1, 2, f); }
    for (unsigned i = 0; i < total; i++) { uint8_t b8[8]; for (int k = 0; k < 4; k++) wr16(b8 + 2 * k, tr[i][k]); fwrite(b8, 1, 8, f); }
    fclose(f); }
  { FILE *f = fopen(menu_out, "wb"); if (!f) goto done2;
    uint8_t t4[4]; wr16(t4, 1); wr16(t4 + 2, total);
    fwrite(d, 1, o_nf, f); fwrite(t4, 1, 4, f);
    for (unsigned i = 0; i < total; i++) { uint8_t b2[2]; wr16(b2, tc[i]); fwrite(b2, 1, 2, f); }
    for (unsigned i = 0; i < total; i++) { uint8_t b8[8]; for (int k = 0; k < 4; k++) wr16(b8 + 2 * k, tr[i][k]); fwrite(b8, 1, 8, f); }
    fclose(f); }
  rc = 0;
done2:
  free(tc); free(tr);
done:
  free(d); free(g); free(at); free(tab); return rc;
}

const char *fontmod_redirect(const char *orig) {
  static const char suf[] = "/data/textures/main_menu.aei";
  size_t L = strlen(orig);
  if (L < sizeof suf - 1 || strcmp(orig + L - (sizeof suf - 1), suf)) return orig;
  if (strncmp(orig, "ux0:data/gof/app/", 17)) return orig;   /* so o arquivo real (o jogo tambem consulta o mesmo nome na pasta de saves, que nao existe) */
  static int st;                                            /* 0 = nao tentou, 1 = ok, 2 = sem modificacao */
  if (!st) {
    st = 2;
    const char *gl = NULL;
    if (!strcmp(g_cfg.lang, "pt-pt") || !strcmp(g_cfg.lang, "pt")) gl = "app0:data/glyphs_pl.bin";
    const char *ag = !strcmp(g_cfg.lang, "ru") ? "app0:data/glyphs_ru.bin" : !strcmp(g_cfg.lang, "pl") ? "app0:data/glyphs_plx.bin" : !strcmp(g_cfg.lang, "zh-cn") ? "app0:data/glyphs_zhs.bin" : !strcmp(g_cfg.lang, "zh-tw") ? "app0:data/glyphs_zht.bin" : !strcmp(g_cfg.lang, "ar") ? "app0:data/glyphs_ar.bin" : NULL;
    if (ag) {
      mkdir("ux0:data/gof", 0777); mkdir(CACHE_DIR, 0777);
      if (fontmod_build_atlas(orig, ag, ATLAS_FILE, CACHE_FILE, !strcmp(g_cfg.lang, "ar") ? 1 : (!strcmp(g_cfg.lang, "ru") || !strcmp(g_cfg.lang, "pl")) ? 2 : 0) == 0) { st = 1; g_atlas_on = 1; log_printf("[fonte] fonte propria para %s (%s)", g_cfg.lang, ATLAS_FILE); }
    } else if (gl) {
      char lf[96]; snprintf(lf, sizeof lf, "ux0:data/gof/lang/%s.lang", g_cfg.lang);
      mkdir("ux0:data/gof", 0777); mkdir(CACHE_DIR, 0777);
      if (fontmod_build(orig, gl, lf, CACHE_FILE) == 0) { st = 1; log_printf("[fonte] %s -> %s (idioma %s)", orig, CACHE_FILE, g_cfg.lang); }
    }
  }
  return st == 1 ? CACHE_FILE : orig;
}
