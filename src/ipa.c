#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>
#include "ipa.h"
#include "log.h"

static uint16_t u16(const uint8_t *p) { return p[0] | p[1] << 8; }
static uint32_t u32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

uint8_t *ipa_read_entry(const char *ipa, const char *suffix, uint32_t *out_size) {
  FILE *f = fopen(ipa, "rb");
  if (!f) { log_printf("IPA nao encontrado: %s", ipa); return NULL; }
  fseek(f, 0, SEEK_END); long n = ftell(f);
  long tail = n < 65600 ? n : 65600;
  uint8_t *t = malloc(tail);
  fseek(f, n - tail, SEEK_SET); fread(t, 1, tail, f);
  long e = -1;
  for (long i = tail - 22; i >= 0; i--) if (u32(t + i) == 0x06054b50) { e = i; break; }
  if (e < 0) { log_printf("EOCD nao encontrado"); free(t); fclose(f); return NULL; }
  uint32_t cdsz = u32(t + e + 12), cdoff = u32(t + e + 16); uint16_t cnt = u16(t + e + 10);
  free(t);
  uint8_t *cd = malloc(cdsz);
  fseek(f, cdoff, SEEK_SET); fread(cd, 1, cdsz, f);
  uint8_t *p = cd, *res = NULL;
  size_t sl = strlen(suffix);
  for (int i = 0; i < cnt && p + 46 <= cd + cdsz; i++) {
    uint16_t method = u16(p + 10), nl = u16(p + 28), xl = u16(p + 30), cl = u16(p + 32);
    uint32_t csz = u32(p + 20), usz = u32(p + 24), lho = u32(p + 42);
    if (nl >= sl && !memcmp((char *)p + 46 + nl - sl, suffix, sl)) {
      uint8_t lh[30]; fseek(f, lho, SEEK_SET); fread(lh, 1, 30, f);
      fseek(f, lho + 30 + u16(lh + 26) + u16(lh + 28), SEEK_SET);
      uint8_t *c = malloc(csz); fread(c, 1, csz, f);
      res = malloc(usz);
      if (method == 0) memcpy(res, c, usz);
      else {
        z_stream s; memset(&s, 0, sizeof s); inflateInit2(&s, -MAX_WBITS);
        s.next_in = c; s.avail_in = csz; s.next_out = res; s.avail_out = usz;
        int r = inflate(&s, Z_FINISH); inflateEnd(&s);
        if (r != Z_STREAM_END) { log_printf("inflate erro %d", r); free(res); res = NULL; }
      }
      free(c); *out_size = usz;
      log_printf("entrada: %.*s (%u bytes)", nl, (char *)p + 46, usz);
      break;
    }
    p += 46 + nl + xl + cl;
  }
  free(cd); fclose(f);
  return res;
}

#include <sys/stat.h>
static void mkdirs_for(const char *file) {
  char b[512]; snprintf(b, sizeof b, "%s", file);
  for (char *q = b + 1; *q; q++) if (*q == '/') { *q = 0; mkdir(b, 0777); *q = '/'; }
}

/* Extrai data/** e *.lang de Payload/GalaxyOnFire.app/ para destdir (ex.: ux0:data/gof/app). */
int ipa_extract(const char *ipa, const char *destdir) {
  FILE *f = fopen(ipa, "rb");
  if (!f) { log_printf("IPA nao encontrado: %s", ipa); return -1; }
  fseek(f, 0, SEEK_END); long n = ftell(f);
  long tail = n < 65600 ? n : 65600;
  uint8_t *t = malloc(tail);
  fseek(f, n - tail, SEEK_SET); fread(t, 1, tail, f);
  long e = -1;
  for (long i = tail - 22; i >= 0; i--) if (u32(t + i) == 0x06054b50) { e = i; break; }
  if (e < 0) { free(t); fclose(f); return -1; }
  uint32_t cdsz = u32(t + e + 12), cdoff = u32(t + e + 16); uint16_t cnt = u16(t + e + 10);
  free(t);
  uint8_t *cd = malloc(cdsz);
  fseek(f, cdoff, SEEK_SET); fread(cd, 1, cdsz, f);
  const char *pre = "Payload/GalaxyOnFire.app/";
  size_t pl = strlen(pre); uint8_t *p = cd; int done = 0, fails = 0;
  for (int i = 0; i < cnt && p + 46 <= cd + cdsz; i++) {
    uint16_t method = u16(p + 10), nl = u16(p + 28), xl = u16(p + 30), cl = u16(p + 32);
    uint32_t csz = u32(p + 20), usz = u32(p + 24), lho = u32(p + 42);
    char name[300]; size_t L = nl < 299 ? nl : 299; memcpy(name, p + 46, L); name[L] = 0;
    p += 46 + nl + xl + cl;
    if (strncmp(name, pre, pl) || name[L - 1] == '/') continue;
    const char *rel = name + pl;
    int want = !strncmp(rel, "data/", 5) || (!strchr(rel, '/') && L > 5 && !strcmp(name + L - 5, ".lang"));
    if (!want) continue;
    char out[512]; snprintf(out, sizeof out, "%s/%s", destdir, rel);
    mkdirs_for(out);
    uint8_t lh[30]; fseek(f, lho, SEEK_SET); fread(lh, 1, 30, f);
    fseek(f, lho + 30 + u16(lh + 26) + u16(lh + 28), SEEK_SET);
    uint8_t *c = malloc(csz ? csz : 1); fread(c, 1, csz, f);
    uint8_t *r = malloc(usz ? usz : 1); int ok = 1;
    if (method == 0) memcpy(r, c, usz);
    else {
      z_stream s; memset(&s, 0, sizeof s); inflateInit2(&s, -MAX_WBITS);
      s.next_in = c; s.avail_in = csz; s.next_out = r; s.avail_out = usz;
      ok = inflate(&s, Z_FINISH) == Z_STREAM_END; inflateEnd(&s);
    }
    if (ok) { FILE *o = fopen(out, "wb"); if (o) { fwrite(r, 1, usz, o); fclose(o); done++; } else fails++; } else fails++;
    free(c); free(r);
  }
  free(cd); fclose(f);
  log_printf("extracao do IPA: %d arquivos, %d falhas", done, fails);
  return fails ? -1 : 0;
}
