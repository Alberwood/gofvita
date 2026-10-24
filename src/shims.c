#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include <time.h>
#include "shims.h"
/* Fase 1: so um punhado de funcoes simples, para testar o mecanismo.
   ATENCAO: o binario iOS usa softfp ABI para float; as funcoes que recebem/retornam
   float/double precisarao de adaptadores (Fase 2). */
typedef struct { const char *n; void *f; } shim_t;
static const shim_t tab[] = {
  {"_malloc", malloc}, {"_free", free}, {"_realloc", realloc}, {"_calloc", calloc},
  {"_memcpy", memcpy}, {"_memmove", memmove}, {"_memset", memset}, {"_memcmp", memcmp},
  {"_strlen", strlen}, {"_strcmp", strcmp}, {"_strncmp", strncmp}, {"_strcpy", strcpy},
  {"_strncpy", strncpy}, {"_strcat", strcat}, {"_strchr", strchr}, {"_strstr", strstr},
  {"_atoi", atoi}, {"_abort", abort}, {"_exit", exit},
  {"_time", time},
  {NULL, NULL}
};
uintptr_t shim_lookup(const char *name) {
  for (const shim_t *s = tab; s->n; s++) if (!strcmp(s->n, name)) return (uintptr_t)s->f;
  return 0;
}
