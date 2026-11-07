#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <psp2/io/stat.h>
#include <psp2/io/fcntl.h>
#include <psp2/io/dirent.h>
#include <psp2/rtc.h>
#include "log.h"
#include "config.h"
#define LOG_DIR  "ux0:data/gof/logs"
#define LOG_KEEP 12   /* quantos logs de cada tipo ficam guardados */
static FILE *lf;
volatile int g_ctrace, g_after_touch;

static int cmp_name(const void *a, const void *b) { return strcmp((const char *)a, (const char *)b); }

/* apaga os logs mais antigos do mesmo prefixo (o nome tem data/hora, entao ordem alfabetica = ordem cronologica) */
static void prune(const char *prefix) {
  static char names[256][64]; int n = 0;
  SceUID d = sceIoDopen(LOG_DIR); if (d < 0) return;
  SceIoDirent e; size_t pl = strlen(prefix);
  memset(&e, 0, sizeof e);
  while (sceIoDread(d, &e) > 0 && n < 256) {
    /* "<prefixo>_AAAAMMDD_HHMMSS.txt": evita confundir "log" com "log_config" */
    if (!strncmp(e.d_name, prefix, pl) && e.d_name[pl] == '_' && e.d_name[pl + 1] >= '0' && e.d_name[pl + 1] <= '9' && strlen(e.d_name) < 63)
      strcpy(names[n++], e.d_name);
    memset(&e, 0, sizeof e);
  }
  sceIoDclose(d);
  if (n <= LOG_KEEP) return;
  qsort(names, n, sizeof names[0], cmp_name);
  for (int i = 0; i < n - LOG_KEEP; i++) { char p[160]; snprintf(p, sizeof p, LOG_DIR "/%s", names[i]); sceIoRemove(p); }
}

/* prefixo: "log" (jogo) ou "log_config" (tela de configuracoes). Arquivo: ux0:data/gof/logs/<prefixo>_AAAAMMDD_HHMMSS.txt */
void log_open(const char *prefix) {
  char path[200]; SceDateTime t; memset(&t, 0, sizeof t);
  sceIoMkdir("ux0:data/gof", 0777);
  sceIoMkdir(LOG_DIR, 0777);                          /* as capturas de tela (R+triangulo) tambem usam esta pasta */
  if (!config_peek_debug()) return;                    /* depuracao desligada: nenhum log e gravado */
  sceRtcGetCurrentClockLocalTime(&t);
  snprintf(path, sizeof path, LOG_DIR "/%s_%04d%02d%02d_%02d%02d%02d.txt", prefix, t.year, t.month, t.day, t.hour, t.minute, t.second);
  prune(prefix);
  lf = fopen(path, "w");
}
/* caminho de uma captura de tela: ux0:data/gof/screenshots/shot_AAAAMMDD_HHMMSS.bmp (sufixo _N se houver mais de uma no mesmo segundo) */
void log_shot_path(char *out, int n) {
  SceDateTime t; memset(&t, 0, sizeof t); sceRtcGetCurrentClockLocalTime(&t);
  sceIoMkdir("ux0:data/gof", 0777); sceIoMkdir("ux0:data/gof/screenshots", 0777);
  static char last[40]; static int rep;
  char stamp[40]; snprintf(stamp, sizeof stamp, "%04d%02d%02d_%02d%02d%02d", t.year, t.month, t.day, t.hour, t.minute, t.second);
  if (!strcmp(stamp, last)) rep++; else { rep = 0; strcpy(last, stamp); }
  if (rep) snprintf(out, n, "ux0:data/gof/screenshots/shot_%s_%d.bmp", stamp, rep);
  else snprintf(out, n, "ux0:data/gof/screenshots/shot_%s.bmp", stamp);
}

void log_printf(const char *fmt, ...) {
  if (!lf) return;
  char b[512];
  va_list a; va_start(a, fmt); vsnprintf(b, sizeof b, fmt, a); va_end(a);
  if (lf) { fputs(b, lf); fputc('\n', lf); fflush(lf); }
}
void log_close(void) { if (lf) { fclose(lf); lf = NULL; } }
