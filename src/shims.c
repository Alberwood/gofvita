#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include <time.h>
#include "shims.h"
#include "gl_shims.h"
/* Tabela de substitutos (shims) das funcoes importadas pelo binario iOS: libc basica (malloc, funcoes de memoria e de string, time, exit), objc_msgSend, rotinas
   aritmeticas softfp (__addsf3vfp etc.), runtime C++ (operadores new/delete, std::string/list/_Rb_tree, throws) e SjLj. As implementacoes ficam
   em rt_shims.c; as funcoes de GL e de audio vem de gl_shims.c e audio.c (shim_lookup consulta essas duas primeiro). Imports sem substituto
   vao para os stubs de rastreio (stubs.c). ATENCAO: o binario iOS usa a ABI softfp da Apple (floats em registradores inteiros): as funcoes
   que recebem/retornam float/double precisam de adaptadores (pcs("aapcs") em rt_shims.c). */
extern char s_list_hook, s_list_unhook, s_throw_fatal;
extern char rb_insert __asm__("_ZSt29_Rb_tree_insert_and_rebalancebPSt18_Rb_tree_node_baseS0_RS_") __attribute__((weak));
extern char rb_decrement __asm__("_ZSt18_Rb_tree_decrementPSt18_Rb_tree_node_base") __attribute__((weak));
extern char str_assign __asm__("_ZNSs6assignEPKcj") __attribute__((weak));
extern char s_objc_msgSend;
extern char s_addsf;
extern char s_subsf;
extern char s_mulsf;
extern char s_divsf;
extern char s_adddf;
extern char s_subdf;
extern char s_muldf;
extern char s_divdf;
extern char s_eqsf;
extern char s_nesf;
extern char s_gesf;
extern char s_gtsf;
extern char s_lesf;
extern char s_ltsf;
extern char s_unordsf;
extern char s_eqdf;
extern char s_nedf;
extern char s_gedf;
extern char s_gtdf;
extern char s_ledf;
extern char s_ltdf;
extern char s_unorddf;
extern char s_floatsisf;
extern char s_floatunssisf;
extern char s_floatsidf;
extern char s_floatunssidf;
extern char s_fixsfsi;
extern char s_fixdfsi;
extern char s_fixunsdfsi;
extern char s_extendsfdf;
extern char s_truncdfsf;
extern char s_fixsfdi;
extern char s_floatdidf;
extern char s_divsi3;
extern char s_modsi3;
extern char s_udivsi3;
extern char s_umodsi3;
extern char s_divdi3;
extern char s_moddi3;
extern char s_muldi3;
extern char s_udivdi3;
extern char s_umoddi3;
extern char s_ceil;
extern char s_ceilf;
extern char s_floorf;
extern char s_roundf;
extern char s_lround;
extern char s_sin;
extern char s_cos;
extern char s_sqrt;
extern char s_sinf;
extern char s_cosf;
extern char s_bzero;
extern char s_error;
extern char s_toupper;
extern char s_gettimeofday;
extern char s_CFAbsoluteTimeGetCurrent;
extern char s_assert_rtn;
extern char s_new;
extern char s_new;
extern char s_delete;
extern char s_delete;
extern char s_cxa_atexit;
extern char s_guard_acquire;
extern char s_guard_release;
extern char s_sjlj_register;
extern char s_sjlj_unregister;
extern char s_sjlj_resume;
void *g_malloc(size_t); void *g_calloc(size_t, size_t); void *g_realloc(void *, size_t);
#include "audio.h"
typedef struct { const char *n; void *f; } shim_t;
static const shim_t tab[] = {
  {"_malloc", g_malloc}, {"_free", free}, {"_realloc", g_realloc}, {"_calloc", g_calloc},
  {"_memcpy", memcpy}, {"_memmove", memmove}, {"_memset", memset}, {"_memcmp", memcmp},
  {"_strlen", strlen}, {"_strcmp", strcmp}, {"_strncmp", strncmp}, {"_strcpy", strcpy},
  {"_strncpy", strncpy}, {"_strcat", strcat}, {"_strchr", strchr}, {"_strstr", strstr},
  {"_atoi", atoi}, {"_abort", abort},
  {"_time", time},
  {"_objc_msgSend", &s_objc_msgSend},
  {"__ZNSt15_List_node_base4hookEPS_", &s_list_hook}, {"__ZNSt15_List_node_base6unhookEv", &s_list_unhook},
  {"__ZSt17__throw_bad_allocv", &s_throw_fatal}, {"__ZSt20__throw_length_errorPKc", &s_throw_fatal}, {"__ZSt20__throw_out_of_rangePKc", &s_throw_fatal},
  {"__ZSt29_Rb_tree_insert_and_rebalancebPSt18_Rb_tree_node_baseS0_RS_", &rb_insert},
  {"__ZSt18_Rb_tree_decrementPSt18_Rb_tree_node_base", &rb_decrement},
  {"__ZNSs6assignEPKcm", &str_assign}, {"_exit", exit},
  {"___addsf3vfp", &s_addsf},
  {"___subsf3vfp", &s_subsf},
  {"___mulsf3vfp", &s_mulsf},
  {"___divsf3vfp", &s_divsf},
  {"___adddf3vfp", &s_adddf},
  {"___subdf3vfp", &s_subdf},
  {"___muldf3vfp", &s_muldf},
  {"___divdf3vfp", &s_divdf},
  {"___eqsf2vfp", &s_eqsf},
  {"___nesf2vfp", &s_nesf},
  {"___gesf2vfp", &s_gesf},
  {"___gtsf2vfp", &s_gtsf},
  {"___lesf2vfp", &s_lesf},
  {"___ltsf2vfp", &s_ltsf},
  {"___unordsf2vfp", &s_unordsf},
  {"___eqdf2vfp", &s_eqdf},
  {"___nedf2vfp", &s_nedf},
  {"___gedf2vfp", &s_gedf},
  {"___gtdf2vfp", &s_gtdf},
  {"___ledf2vfp", &s_ledf},
  {"___ltdf2vfp", &s_ltdf},
  {"___unorddf2vfp", &s_unorddf},
  {"___floatsisfvfp", &s_floatsisf},
  {"___floatunssisfvfp", &s_floatunssisf},
  {"___floatsidfvfp", &s_floatsidf},
  {"___floatunssidfvfp", &s_floatunssidf},
  {"___fixsfsivfp", &s_fixsfsi},
  {"___fixdfsivfp", &s_fixdfsi},
  {"___fixunsdfsivfp", &s_fixunsdfsi},
  {"___extendsfdf2vfp", &s_extendsfdf},
  {"___truncdfsf2vfp", &s_truncdfsf},
  {"___fixsfdi", &s_fixsfdi},
  {"___floatdidf", &s_floatdidf},
  {"___divsi3", &s_divsi3},
  {"___modsi3", &s_modsi3},
  {"___udivsi3", &s_udivsi3},
  {"___umodsi3", &s_umodsi3},
  {"___divdi3", &s_divdi3},
  {"___moddi3", &s_moddi3},
  {"___muldi3", &s_muldi3},
  {"___udivdi3", &s_udivdi3},
  {"___umoddi3", &s_umoddi3},
  {"_ceil", &s_ceil},
  {"_ceilf", &s_ceilf},
  {"_floorf", &s_floorf},
  {"_roundf", &s_roundf},
  {"_lround", &s_lround},
  {"_sin", &s_sin},
  {"_cos", &s_cos},
  {"_sqrt", &s_sqrt},
  {"_sinf", &s_sinf},
  {"_cosf", &s_cosf},
  {"_bzero", &s_bzero},
  {"___error", &s_error},
  {"___toupper", &s_toupper},
  {"_gettimeofday", &s_gettimeofday},
  {"_CFAbsoluteTimeGetCurrent", &s_CFAbsoluteTimeGetCurrent},
  {"___assert_rtn", &s_assert_rtn},
  {"__Znwm", &s_new},
  {"__Znam", &s_new},
  {"__ZdlPv", &s_delete},
  {"__ZdaPv", &s_delete},
  {"___cxa_atexit", &s_cxa_atexit},
  {"___cxa_guard_acquire", &s_guard_acquire},
  {"___cxa_guard_release", &s_guard_release},
  {"__Unwind_SjLj_Register", &s_sjlj_register},
  {"__Unwind_SjLj_Unregister", &s_sjlj_unregister},
  {"__Unwind_SjLj_Resume", &s_sjlj_resume},
  {NULL, NULL}
};
uintptr_t shim_lookup(const char *name) {
  { uintptr_t g = gl_shim_lookup(name); if (g) return g; }
  { uintptr_t g = audio_shim_lookup(name); if (g) return g; }
  for (const shim_t *s = tab; s->n; s++) if (s->f && !strcmp(s->n, name)) return (uintptr_t)s->f;
  return 0;
}
