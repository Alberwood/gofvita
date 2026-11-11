#include <stdint.h>
#include <string.h>
#include "arabic.h"
#include "arabic_tab.h"

uint32_t g_ar_orig, g_ar_orig_w3, g_ar_orig_w4;

static int ar_letter(unsigned c) { return c >= 0x621 && c <= 0x64A; }
static int ar_diac(unsigned c) { return c >= 0x64B && c <= 0x652; }
static int ar_any(unsigned c) { return (c >= 0x600 && c <= 0x6FF) || (c >= 0xFB50 && c <= 0xFEFF); }
static int dual(unsigned c) { return c == 0x640 || (ar_letter(c) && AR_FORMS[c - 0x621][2] != 0); }     /* liga com a letra seguinte */
static int joiner(unsigned c) { return c == 0x640 || (ar_letter(c) && AR_FORMS[c - 0x621][1] != 0); }   /* aceita ligacao com a anterior */

int arabic_has(const uint16_t *s, int n) {
  for (int i = 0; i < n; i++) if (ar_letter(s[i])) return 1;
  return 0;
}

enum { CL_L, CL_R, CL_N };
static int cls(unsigned c) {
  if (ar_any(c)) return CL_R;
  if (c == ' ' || (c < 0x80 && !((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')))) return CL_N;
  if (c == 0xAB || c == 0xBB || (c >= 0x2000 && c <= 0x206F)) return CL_N;
  return CL_L;
}
static unsigned mirror(unsigned c) {
  switch (c) { case '(': return ')'; case ')': return '('; case '[': return ']'; case ']': return '['; case '<': return '>'; case '>': return '<'; case 0xAB: return 0xBB; case 0xBB: return 0xAB; }
  return c;
}

int arabic_visual(const uint16_t *in, int n, uint16_t *out) {
  if (n <= 0) return 0;
  uint16_t sh[1024]; unsigned char cl[1024];
  if (n > 1024) { memcpy(out, in, (size_t)n * 2); return n; }
  /* 1) formas de apresentacao */
  for (int i = 0; i < n; i++) {
    unsigned c = in[i];
    if (!ar_letter(c)) { sh[i] = (uint16_t)c; continue; }
    int j = i - 1; while (j >= 0 && ar_diac(in[j])) j--;
    int k = i + 1; while (k < n && ar_diac(in[k])) k++;
    int prev = j >= 0 && dual(in[j]) && joiner(c);
    int next = k < n && joiner(in[k]) && dual(c);
    int f = prev && next ? 3 : prev ? 1 : next ? 2 : 0;
    unsigned g = f ? AR_FORMS[c - 0x621][f] : 0;           /* a forma isolada usa o proprio codigo-base (a fonte Symbian guarda assim) */
    sh[i] = (uint16_t)(g ? g : c);
  }
  /* 2) classes: neutros entre dois trechos latinos ficam latinos; os demais seguem a direcao do paragrafo (direita para a esquerda) */
  for (int i = 0; i < n; i++) cl[i] = (unsigned char)cls(in[i]);
  for (int i = 0; i < n; i++) if (cl[i] == CL_N) {
    int a = i - 1; while (a >= 0 && cl[a] == CL_N) a--;
    int b = i + 1; while (b < n && cl[b] == CL_N) b++;
    cl[i] = (a >= 0 && b < n && cl[a] == CL_L && cl[b] == CL_L) ? CL_L : CL_R;
  }
  /* neutros resolvidos acima foram gravados em cl[] em ordem; reavalia os que dependiam de outros neutros */
  /* 3) ordem visual: trechos em ordem inversa; trechos R invertidos por dentro */
  int o = 0, e = n;
  while (e > 0) {
    int s = e - 1; while (s > 0 && cl[s - 1] == cl[e - 1]) s--;
    if (cl[s] == CL_R) { for (int k = e - 1; k >= s; k--) out[o++] = (uint16_t)mirror(sh[k]); }
    else for (int k = s; k < e; k++) out[o++] = sh[k];
    e = s;
  }
  return n;
}

void ar_hook_drawstring(uint32_t font, const uint16_t *s, uint32_t len, uint32_t x, uint32_t y, uint32_t canvas, uint32_t eng, uint32_t flag) {
  static uint16_t buf[1024];
  typedef void (*fn_t)(uint32_t, const uint16_t *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
  if (s && len > 0 && len <= 1024 && arabic_has(s, (int)len)) { arabic_visual(s, (int)len, buf); s = buf; }
  ((fn_t)(uintptr_t)g_ar_orig)(font, s, len, x, y, canvas, eng, flag);
}

/* larguras (quebra de linha / centralizacao): medidas sobre o texto ja ligado, que e o que sera desenhado */
uint32_t ar_hook_getwidth3(uint32_t font, const uint16_t *s, uint32_t len) {
  static uint16_t buf[1024];
  typedef uint32_t (*fn_t)(uint32_t, const uint16_t *, uint32_t);
  if (s && len > 0 && len <= 1024 && arabic_has(s, (int)len)) { arabic_visual(s, (int)len, buf); s = buf; }
  return ((fn_t)(uintptr_t)g_ar_orig_w3)(font, s, len);
}
uint32_t ar_hook_getwidth4(uint32_t font, const uint16_t *s, uint32_t start, uint32_t cnt) {
  static uint16_t buf[1024];
  typedef uint32_t (*fn_t)(uint32_t, const uint16_t *, uint32_t, uint32_t);
  if (s && cnt > 0 && cnt <= 1024 && arabic_has(s + start, (int)cnt)) { arabic_visual(s + start, (int)cnt, buf); return ((fn_t)(uintptr_t)g_ar_orig_w4)(font, buf, 0, cnt); }
  return ((fn_t)(uintptr_t)g_ar_orig_w4)(font, s, start, cnt);
}
