/* Mini "Foundation": implementa so o subconjunto de mensagens ObjC que a engine usa
   (NSString, NSFileManager, NSFileHandle, NSData, NSBundle, NSArray). Todo o resto -> nil + log. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <dirent.h>
#include <unistd.h>
#include <sys/stat.h>
#include "objc_rt.h"
#include "log.h"
#include "prof.h"
#include "config.h"

#define APP_ROOT  "ux0:data/gof/app"
#define SAVE_ROOT "ux0:data/gof/save"
#define CLS_BASE  0xA0000000u
#define INT_BASE  0xA0004000u
enum { C_HANDLE = 0, C_DATA, C_ARRAY, C_ATTRS, C_MANAGER, C_BUNDLE };

typedef struct Obj {          /* os 4 primeiros campos = layout de CFConstantString */
  uint32_t isa, flags; char *s; int32_t len;
  FILE *fp; uint8_t *data; uint32_t dlen; uint64_t fsize; char **items; uint32_t nitems;
} Obj;

static char **cls_names; static uint32_t ncls, cfstr_isa, delta_;

void objc_rt_init(char **names, uint32_t n, uint32_t delta) {
  cls_names = names; ncls = n; delta_ = delta; cfstr_isa = 0;
  for (uint32_t i = 0; i < n; i++) if (!strcmp(names[i], "___CFConstantStringClassReference")) cfstr_isa = CLS_BASE + 16 * i;
  log_printf("objc_rt: CFString isa = %08x, %u classes externas", cfstr_isa, n);
  mkdir("ux0:data/gof/save", 0777);
}

static Obj *mk(uint32_t isa) { Obj *o = calloc(1, sizeof *o); o->isa = isa; return o; }
static Obj *mkstr(const char *s, int n) {
  Obj *o = mk(cfstr_isa); o->flags = 0x7c8; o->s = malloc(n + 1); memcpy(o->s, s, n); o->s[n] = 0; o->len = n; return o;
}
static int valid(uint32_t p) { return p >= 0x81000000u && p < 0xA0000000u || (p >= 0x90000000u && p < 0x901a8000u); }
static int is_str(uint32_t p) { return p && cfstr_isa && valid(p) && *(uint32_t *)(uintptr_t)p == cfstr_isa; }
static const char *S(uint32_t p) { return is_str(p) ? ((Obj *)(uintptr_t)p)->s : ""; }
static const char *class_of(uint32_t p) {
  if (p >= CLS_BASE && p < INT_BASE) { uint32_t i = (p - CLS_BASE) / 16; return i < ncls ? cls_names[i] : NULL; }
  return NULL;
}
static uint32_t cls_internal(int k) { return INT_BASE + 16 * k; }
static int kind(uint32_t p) { if (!valid(p)) return -1; uint32_t isa = *(uint32_t *)(uintptr_t)p; return (isa >= INT_BASE && isa < INT_BASE + 256) ? (int)((isa - INT_BASE) / 16) : -1; }

static char *expand(const char *p) {              /* '~' -> SAVE_ROOT */
  static char b[512];
  if (p[0] == '~') snprintf(b, sizeof b, SAVE_ROOT "%s", p + 1); else snprintf(b, sizeof b, "%s", p);
  { const char *r = config_lang_path(b); if (r != b) snprintf(b, sizeof b, "%s", r); }  /* idioma: abrir, tamanho e existencia apontam para o mesmo .lang */
  return b;
}
static void mkdirs(const char *path) {
  char b[512]; snprintf(b, sizeof b, "%s", path);
  for (char *q = b + 1; *q; q++) if (*q == '/') { *q = 0; mkdir(b, 0777); *q = '/'; }
  mkdir(b, 0777);
}

static void fmt(char *out, size_t cap, const char *f, uint32_t *args, int nargs) {
  size_t o = 0; int ai = 0;
  for (; *f && o + 1 < cap; f++) {
    if (*f != '%') { out[o++] = *f; continue; }
    f++;
    if (*f == '%') { out[o++] = '%'; continue; }
    while (*f && strchr("0123456789.lh", *f)) f++;
    uint32_t a = ai < nargs ? args[ai++] : 0;
    char tmp[64]; const char *r = tmp;
    if (*f == '@') r = S(a); else if (*f == 's') r = valid(a) ? (const char *)(uintptr_t)a : "";
    else if (*f == 'd' || *f == 'i') snprintf(tmp, sizeof tmp, "%d", (int)a);
    else if (*f == 'u') snprintf(tmp, sizeof tmp, "%u", a); else if (*f == 'x') snprintf(tmp, sizeof tmp, "%x", a);
    else tmp[0] = 0;
    while (*r && o + 1 < cap) out[o++] = *r++;
  }
  out[o] = 0;
}

/* NSString guarda UTF-8; length/getCharacters trabalham em unidades UTF-16 (o jogo converte seus textos .lang por aqui) */
static uint32_t u8_to_u16(const char *s, uint32_t n, uint16_t *out) {
  uint32_t o = 0;
  for (uint32_t i = 0; i < n;) {
    uint32_t c = (uint8_t)s[i], k = 1;
    if (c >= 0xF0 && i + 3 < n) { c = ((c & 7) << 18) | (((uint8_t)s[i+1] & 63) << 12) | (((uint8_t)s[i+2] & 63) << 6) | ((uint8_t)s[i+3] & 63); k = 4; }
    else if (c >= 0xE0 && i + 2 < n) { c = ((c & 15) << 12) | (((uint8_t)s[i+1] & 63) << 6) | ((uint8_t)s[i+2] & 63); k = 3; }
    else if (c >= 0xC0 && i + 1 < n) { c = ((c & 31) << 6) | ((uint8_t)s[i+1] & 63); k = 2; }
    i += k;
    if (c >= 0x10000) { c -= 0x10000; if (out) { out[o] = 0xD800 + (c >> 10); out[o + 1] = 0xDC00 + (c & 1023); } o += 2; }
    else { if (out) out[o] = (uint16_t)c; o++; }
  }
  return o;
}
#define IS(x) (!strcmp(sel, x))
static char seen[64][40]; static int nseen;

uint64_t s_objc_msgSend(uint32_t self, const char *sel, uint32_t a2, uint32_t a3, uint32_t a4, uint32_t a5, uint32_t a6, uint32_t a7) {
  if (!self) return 0;
  const char *cn = class_of(self);
  if (g_ctrace > 0) { g_ctrace--; log_printf("[oc] %s %s a2=%08x a3=%08x%s%s%s%s", cn ? cn : "obj", sel, a2, a3,
      is_str(a2) ? " s2=\"" : "", is_str(a2) ? S(a2) : "", is_str(a2) ? "\"" : "", ""); }

  /* ---- mensagens para classes ---- */
  if (cn) {
    if (IS("alloc")) {
      if (!strcmp(cn, "_OBJC_CLASS_$_NSString") || !strcmp(cn, "_OBJC_CLASS_$_NSMutableString")) return (uint32_t)(uintptr_t)mkstr("", 0);
      if (strstr(cn, "NSData")) return (uint32_t)(uintptr_t)mk(cls_internal(C_DATA));
    }
    if (IS("defaultManager")) { static Obj *m; if (!m) m = mk(cls_internal(C_MANAGER)); return (uint32_t)(uintptr_t)m; }
    if (IS("mainBundle"))     { static Obj *b; if (!b) b = mk(cls_internal(C_BUNDLE)); return (uint32_t)(uintptr_t)b; }
    if (IS("fileHandleForReadingAtPath:") || IS("fileHandleForWritingAtPath:")) {
      char *p = expand(S(a2)); p = (char *)config_lang_path(p); FILE *f = fopen(p, IS("fileHandleForReadingAtPath:") ? "rb" : "r+b");
      { static int fo; if (fo++ < 400) log_printf("[fs] %s %s -> %s", sel, p, f ? "ok" : "FALHOU"); }
      if (!f) { log_printf("[fs] abrir falhou: %s", p); return 0; }
      Obj *h = mk(cls_internal(C_HANDLE)); h->fp = f; return (uint32_t)(uintptr_t)h;
    }
    goto unknown;
  }
  int k = kind(self);
  Obj *o = (Obj *)(uintptr_t)self;

  if (IS("release") || IS("retain") || IS("autorelease")) return self;

  /* ---- NSString ---- */
  if (is_str(self)) {
    if (IS("initWithFormat:")) {
      uint32_t args[4] = { a3, a4, a5, a6 }; char b[512]; fmt(b, sizeof b, S(a2), args, 4);
      o->len = strlen(b); o->s = strdup(b); return self;
    }
    if (IS("initWithCharacters:length:")) {
      uint16_t *u = (uint16_t *)(uintptr_t)a2; char *b = malloc(a3 + 1);
      free(b); b = malloc(a3 * 3 + 1); uint32_t bl = 0;
      for (uint32_t i = 0; i < a3; i++) {
        uint32_t c = u[i];
        if (c >= 0xD800 && c < 0xDC00 && i + 1 < a3 && u[i + 1] >= 0xDC00 && u[i + 1] < 0xE000) { c = 0x10000 + ((c - 0xD800) << 10) + (u[i + 1] - 0xDC00); i++; }
        if (c < 0x80) b[bl++] = (char)c;
        else if (c < 0x800) { b[bl++] = (char)(0xC0 | (c >> 6)); b[bl++] = (char)(0x80 | (c & 63)); }
        else if (c < 0x10000) { b[bl++] = (char)(0xE0 | (c >> 12)); b[bl++] = (char)(0x80 | ((c >> 6) & 63)); b[bl++] = (char)(0x80 | (c & 63)); }
        else { b = realloc(b, a3 * 4 + 1); b[bl++] = (char)(0xF0 | (c >> 18)); b[bl++] = (char)(0x80 | ((c >> 12) & 63)); b[bl++] = (char)(0x80 | ((c >> 6) & 63)); b[bl++] = (char)(0x80 | (c & 63)); }
      }
      b[bl] = 0; o->s = b; o->len = bl; return self;
    }
    if (IS("initWithUTF8String:")) { const char *c = (const char *)(uintptr_t)a2; o->s = strdup(c); o->len = strlen(c); return self; }
    if (IS("stringByExpandingTildeInPath")) { char *e = expand(o->s); return (uint32_t)(uintptr_t)mkstr(e, strlen(e)); }
    if (IS("stringByAppendingString:")) {
      const char *b = S(a2); int n = o->len + strlen(b); char *t = malloc(n + 1);
      memcpy(t, o->s, o->len); strcpy(t + o->len, b); Obj *r = mkstr(t, n); free(t); return (uint32_t)(uintptr_t)r;
    }
    if (IS("length")) return u8_to_u16(o->s, o->len, NULL);
    if (strstr(sel, "getCharacters:")) {
      uint16_t *dst = (uint16_t *)(uintptr_t)a2; uint32_t nu = u8_to_u16(o->s, o->len, NULL);
      uint16_t *tmp = malloc((nu + 1) * 2); u8_to_u16(o->s, o->len, tmp);
      uint32_t loc = 0, len = nu;
      if (strstr(sel, "range")) { loc = a3; len = a4; }
      for (uint32_t i = 0; i < len && loc + i < nu; i++) dst[i] = tmp[loc + i];
      free(tmp); return 0;
    }
    goto unknown;
  }
  /* ---- objetos internos ---- */
  switch (k) {
  case C_MANAGER: {
    if (IS("fileExistsAtPath:isDirectory:")) {
      struct stat st; char *p = expand(S(a2)); int ok = stat(p, &st) == 0;
      if (a3) *(uint8_t *)(uintptr_t)a3 = ok && S_ISDIR(st.st_mode);
      return ok;
    }
    if (IS("fileAttributesAtPath:traverseLink:")) {
      struct stat st; char *p = expand(S(a2)); if (stat(p, &st) != 0) return 0;
      Obj *r = mk(cls_internal(C_ATTRS)); r->fsize = st.st_size; return (uint32_t)(uintptr_t)r;
    }
    if (IS("createDirectoryAtPath:attributes:")) { mkdirs(expand(S(a2))); return 1; }
    if (IS("removeItemAtPath:error:")) { return remove(expand(S(a2))) == 0; }
    if (IS("createFileAtPath:contents:attributes:")) {
      char *p = expand(S(a2)); FILE *f = fopen(p, "wb"); if (!f) return 0; fclose(f); return 1;
    }
    if (IS("directoryContentsAtPath:")) {
      char *p = expand(S(a2)); DIR *d = opendir(p); if (!d) return 0;
      Obj *a = mk(cls_internal(C_ARRAY)); struct dirent *e;
      while ((e = readdir(d))) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        a->items = realloc(a->items, sizeof(char *) * (a->nitems + 1)); a->items[a->nitems++] = strdup(e->d_name);
      }
      closedir(d); return (uint32_t)(uintptr_t)a;
    }
    break;
  }
  case C_ATTRS: if (IS("fileSize")) return o->fsize; break;
  case C_ARRAY:
    if (IS("count")) return o->nitems;
    if (IS("objectAtIndex:")) return a2 < o->nitems ? (uint32_t)(uintptr_t)mkstr(o->items[a2], strlen(o->items[a2])) : 0;
    break;
  case C_BUNDLE:
    if (IS("bundlePath")) return (uint32_t)(uintptr_t)mkstr(APP_ROOT, strlen(APP_ROOT));
    if (IS("preferredLocalizations")) {
      Obj *a = mk(cls_internal(C_ARRAY)); a->items = malloc(sizeof(char *)); a->items[0] = strdup("en"); a->nitems = 1; return (uint32_t)(uintptr_t)a;
    }
    break;
  case C_HANDLE:
    if (IS("seekToFileOffset:")) { fseek(o->fp, a2, SEEK_SET); return 0; }
    if (IS("closeFile")) { fclose(o->fp); o->fp = NULL; free(o->data); o->data = NULL; o->nitems = 0; return 0; }
    if (IS("readDataOfLength:") && a2 <= 16384 && o->fp) {
      /* leituras pequenas (o jogo le alguns arquivos de poucos bytes por chamada, dezenas de milhares de vezes; cada sceIoRead no cartao custa ~0,25 ms):
         atende a partir de uma janela de 64 KB lida de uma vez */
      long cur = ftell(o->fp); int fd = fileno(o->fp);
      if (!o->data) o->data = malloc(65536);
      if (o->data && !(o->nitems && (uint64_t)cur >= o->fsize && (uint64_t)cur + a2 <= o->fsize + o->nitems)) {
        PROF_BEGIN; lseek(fd, cur, SEEK_SET); uint32_t got = 0;
        while (got < 65536) { int r = (int)read(fd, o->data + got, 65536 - got); if (r <= 0) break; got += (uint32_t)r; }
        o->fsize = (uint64_t)cur; o->nitems = got; g_prof_bytes += got; PROF_END(P_READ);
      }
      if (o->data) {
        uint32_t off = (uint64_t)cur >= o->fsize ? (uint32_t)((uint64_t)cur - o->fsize) : 0;
        uint32_t avail = o->nitems > off ? o->nitems - off : 0, n = a2 < avail ? a2 : avail;
        Obj *d = mk(cls_internal(C_DATA)); d->data = malloc(n ? n : 1); memcpy(d->data, o->data + off, n); d->dlen = n;
        fseek(o->fp, cur + (long)n, SEEK_SET);
        static Obj *ring2[6]; static int rp2;
        if (ring2[rp2]) { free(ring2[rp2]->data); free(ring2[rp2]); }
        ring2[rp2] = d; rp2 = (rp2 + 1) % 6;
        return (uint32_t)(uintptr_t)d;
      }
    }
    if (IS("readDataOfLength:")) {
      /* aloca so o que existe no arquivo (o jogo pede blocos de 4 MB mesmo para arquivos pequenos) */
      /* leitura direta (um unico sceIoRead grande): o fread do newlib lia em pedacos de 1 KB e era a metade do tempo de carregamento */
      int fd = fileno(o->fp); long cur = ftell(o->fp); long endp = (long)lseek(fd, 0, SEEK_END);
      uint32_t rem = endp > cur ? (uint32_t)(endp - cur) : 0, n = a2 < rem ? a2 : rem;
      Obj *d = mk(cls_internal(C_DATA)); d->data = malloc(n ? n : 1); d->dlen = 0;
      { PROF_BEGIN; lseek(fd, cur, SEEK_SET); uint32_t got = 0; while (got < n) { int r = (int)read(fd, d->data + got, n - got); if (r <= 0) break; got += (uint32_t)r; } d->dlen = got; g_prof_bytes += got; PROF_END(P_READ); }
      fseek(o->fp, cur + (long)d->dlen, SEEK_SET);
      /* autorelease aproximado: guarda os ultimos 6 e libera o mais antigo */
      static Obj *ring[6]; static int rp;
      if (ring[rp]) { free(ring[rp]->data); free(ring[rp]); }
      ring[rp] = d; rp = (rp + 1) % 6;
      return (uint32_t)(uintptr_t)d;
    }
    if (IS("writeData:")) { if (kind(a2) == C_DATA) { Obj *d = (Obj *)(uintptr_t)a2; fwrite(d->data, 1, d->dlen, o->fp); fflush(o->fp); o->nitems = 0; } return 0; }
    break;
  case C_DATA:
    if (IS("initWithBytes:length:")) { o->data = malloc(a3 ? a3 : 1); memcpy(o->data, (void *)(uintptr_t)a2, a3); o->dlen = a3; return self; }
    if (strstr(sel, "getBytes:")) { uint32_t n = strstr(sel, "length") ? (a3 < o->dlen ? a3 : o->dlen) : o->dlen; memcpy((void *)(uintptr_t)a2, o->data, n); return 0; }
    if (IS("length")) return o->dlen;
    break;
  }
unknown:
  {
    int i; for (i = 0; i < nseen; i++) if (!strcmp(seen[i], sel)) break;
    if (i == nseen && nseen < 64) { snprintf(seen[nseen++], 40, "%s", sel); log_printf("[objc?] sem implementacao: %s em %s (self=%08x k=%d)", sel, cn ? cn : "obj", self, k); }
  }
  return 0;
}
