#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <psp2/io/stat.h>
#include <psp2/io/fcntl.h>
#include "log.h"
static FILE *lf;
volatile int g_ctrace, g_after_touch;
void log_open(const char *path) {
  sceIoMkdir("ux0:data/gof", 0777);
  { char old[256]; snprintf(old, sizeof old, "%s", path); char *dot = strrchr(old, '.'); if (dot) strcpy(dot, "_anterior.txt"); sceIoRemove(old); sceIoRename(path, old); }
  lf = fopen(path, "w");
}
void log_printf(const char *fmt, ...) {
  char b[512];
  va_list a; va_start(a, fmt); vsnprintf(b, sizeof b, fmt, a); va_end(a);
  if (lf) { fputs(b, lf); fputc('\n', lf); fflush(lf); }
}
void log_close(void) { if (lf) { fclose(lf); lf = NULL; } }
