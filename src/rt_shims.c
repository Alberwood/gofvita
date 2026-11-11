/* Substitutos de runtime para o binario iOS (ABI softfp da Apple, funcoes libgcc "vfp",
   libm, C++ runtime, SjLj).
   Funcoes com float/double usam pcs("aapcs") = floats nos registradores inteiros,
   que e como o codigo do jogo as chama. */
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <sys/time.h>
#include "log.h"
#include "prof.h"

#define A __attribute__((pcs("aapcs")))

/* ---- float ---- */
float  A s_addsf(float a, float b) { return a + b; }
float  A s_subsf(float a, float b) { return a - b; }
float  A s_mulsf(float a, float b) { return a * b; }
float  A s_divsf(float a, float b) { return a / b; }
double A s_adddf(double a, double b) { return a + b; }
double A s_subdf(double a, double b) { return a - b; }
double A s_muldf(double a, double b) { return a * b; }
double A s_divdf(double a, double b) { return a / b; }
/* comparacoes (compiler-rt/Apple): retornam 1 se verdadeiro, 0 caso contrario  [?] confirmar no hardware */
int A s_eqsf(float a, float b) { return a == b; }
int A s_nesf(float a, float b) { return a != b; }
int A s_gesf(float a, float b) { return a >= b; }
int A s_gtsf(float a, float b) { return a > b; }
int A s_lesf(float a, float b) { return a <= b; }
int A s_ltsf(float a, float b) { return a < b; }
int A s_unordsf(float a, float b) { return isnan(a) || isnan(b); }
int A s_eqdf(double a, double b) { return a == b; }
int A s_nedf(double a, double b) { return a != b; }
int A s_gedf(double a, double b) { return a >= b; }
int A s_gtdf(double a, double b) { return a > b; }
int A s_ledf(double a, double b) { return a <= b; }
int A s_ltdf(double a, double b) { return a < b; }
int A s_unorddf(double a, double b) { return isnan(a) || isnan(b); }
/* conversoes */
float  A s_floatsisf(int x) { return (float)x; }
float  A s_floatunssisf(unsigned x) { return (float)x; }
double A s_floatsidf(int x) { return (double)x; }
double A s_floatunssidf(unsigned x) { return (double)x; }
int    A s_fixsfsi(float x) { return (int)x; }
int    A s_fixdfsi(double x) { return (int)x; }
unsigned A s_fixunsdfsi(double x) { return (unsigned)x; }
double A s_extendsfdf(float x) { return (double)x; }
float  A s_truncdfsf(double x) { return (float)x; }
long long A s_fixsfdi(float x) { return (long long)x; }
double A s_floatdidf(long long x) { return (double)x; }
/* inteiros */
int s_divsi3(int a, int b) { return a / b; }
int s_modsi3(int a, int b) { return a % b; }
unsigned s_udivsi3(unsigned a, unsigned b) { return a / b; }
unsigned s_umodsi3(unsigned a, unsigned b) { return a % b; }
long long s_divdi3(long long a, long long b) { return a / b; }
long long s_moddi3(long long a, long long b) { return a % b; }
long long s_muldi3(long long a, long long b) { return a * b; }
unsigned long long s_udivdi3(unsigned long long a, unsigned long long b) { return a / b; }
unsigned long long s_umoddi3(unsigned long long a, unsigned long long b) { return a % b; }
/* libm */
double A s_ceil(double x) { return ceil(x); }
float  A s_ceilf(float x) { return ceilf(x); }
float  A s_floorf(float x) { return floorf(x); }
float  A s_roundf(float x) { return roundf(x); }
long   A s_lround(double x) { return lround(x); }
double A s_sin(double x) { return sin(x); }
double A s_cos(double x) { return cos(x); }
double A s_sqrt(double x) { return sqrt(x); }
float  A s_sinf(float x) { return sinf(x); }
float  A s_cosf(float x) { return cosf(x); }
/* libc */
void  s_bzero(void *p, size_t n) { memset(p, 0, n); }
int  *s_error(void) { return &errno; }
int   s_toupper(int c) { return (c < 0 || c > 255) ? c : toupper(c); }     /* o jogo passa unidades UTF-16: toupper() da libc le fora da tabela para c > 255 e estragava o texto arabe */
double A s_CFAbsoluteTimeGetCurrent(void) { struct timeval tv; gettimeofday(&tv, NULL); return (double)tv.tv_sec - 978307200.0 + tv.tv_usec / 1e6; }
int   s_gettimeofday(struct timeval *tv, void *tz) { return gettimeofday(tv, NULL); }
void  s_assert_rtn(const char *fn, const char *file, int line, const char *expr) {
  log_printf("ASSERT: %s (%s:%d) em %s", expr, file, line, fn); abort();
}
/* C++ */
#include <malloc.h>
#include "log.h"
static int mem_fail_n;
static void mem_fail(const char *w, size_t n) { if (mem_fail_n++ < 20) { struct mallinfo mi = mallinfo(); log_printf("[mem] %s(%u) FALHOU  arena=%d usado=%d livre=%d", w, (unsigned)n, mi.arena, mi.uordblks, mi.fordblks); } }
static int big_n;
static void big_log(const char *w, size_t n, void *p) {
  if (n < 512 * 1024 || big_n >= 80) return;
  big_n++;
  uint32_t *fp = (uint32_t *)__builtin_frame_address(0); uint32_t c[4]; int k = 0;
  for (int i = 0; i < 200 && k < 4; i++) { uint32_t v = fp[i]; if ((v & 1) && v >= 0x90000000u && v < 0x9016a000u) c[k++] = (v & ~1u) - 0x8FFFF000u; }
  struct mallinfo mi = mallinfo();
  log_printf("[big] %s(%u)=%08x usado=%d  de: %08x %08x %08x %08x", w, (unsigned)n, (unsigned)(uintptr_t)p, mi.uordblks, k > 0 ? c[0] : 0, k > 1 ? c[1] : 0, k > 2 ? c[2] : 0, k > 3 ? c[3] : 0);
}
void *g_malloc(size_t n) { void *p = malloc(n); if (!p && n) mem_fail("malloc", n); else { if (p) { PROF_BEGIN; memset(p, 0, n); if (n >= 65536) PROF_END(P_ZERO); } big_log("malloc", n, p); } return p; } /* zera: o iOS entrega paginas zeradas e o jogo pode depender disso */
void *g_calloc(size_t a, size_t b) { void *p = calloc(a, b); if (!p && a && b) mem_fail("calloc", a * b); else big_log("calloc", a * b, p); return p; }
void *g_realloc(void *q, size_t n) { void *p = realloc(q, n); if (!p && n) mem_fail("realloc", n); else big_log("realloc", n, p); return p; }
void log_mem(const char *tag) { struct mallinfo mi = mallinfo(); log_printf("[mem] %s: arena=%d usado=%d livre=%d", tag, mi.arena, mi.uordblks, mi.fordblks); }
/* diagnostico: rastreia alocacoes de 0x8c bytes (tamanho de PlayerMine) para contar minas existentes */
static uint32_t mine_allocs[512]; static int mine_n;
void *s_new(size_t n) { void *p = g_malloc(n ? n : 1); if (n == 0x8c && p) mine_allocs[mine_n++ & 511] = (uint32_t)(uintptr_t)p; return p; }
int rt_mine_scan(uint32_t vtable, uint32_t *out, int max) {
  int k = 0, tot = mine_n < 512 ? mine_n : 512;
  for (int i = 0; i < tot && k < max; i++) if (*(volatile uint32_t *)(uintptr_t)mine_allocs[i] == vtable) out[k++] = mine_allocs[i];
  return k;
}
void  s_delete(void *p) { free(p); }
int   s_cxa_atexit(void (*f)(void *), void *a, void *d) { return 0; }
int   s_guard_acquire(volatile uint8_t *g) { return *g ? 0 : 1; }
void  s_guard_release(volatile uint8_t *g) { *g = 1; }
/* SjLj: lista encadeada de contextos (prev e' o 1o campo do SjLj_Function_Context) */
static void *sjlj_top;
void s_sjlj_register(void *ctx) { *(void **)ctx = sjlj_top; sjlj_top = ctx; }
void s_sjlj_unregister(void *ctx) { sjlj_top = *(void **)ctx; }
void s_sjlj_resume(void *exc) { log_printf("SjLj_Resume chamado (excecao) - nao suportado ainda"); abort(); }

/* std::list (libstdc++ antigo): _List_node_base { next, prev } */
typedef struct LN { struct LN *next, *prev; } LN;
void s_list_hook(LN *self, LN *pos) { self->next = pos; self->prev = pos->prev; pos->prev->next = self; pos->prev = self; }
void s_list_unhook(LN *self) { LN *n = self->next, *p = self->prev; p->next = n; n->prev = p; }
void s_throw_fatal(void) { log_printf("__throw_* chamado (excecao C++) - nao suportado"); abort(); }
