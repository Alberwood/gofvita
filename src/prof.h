#pragma once
#include <stdint.h>
#include <psp2/kernel/processmgr.h>
/* perfil de carregamento: tempo acumulado por categoria dentro do quadro atual (microssegundos) */
enum { P_TEX, P_READ, P_ZERO, P_DRAW, P_SWAP, P_PUMP, P_N };
extern volatile uint32_t g_prof_us[P_N];
extern volatile uint32_t g_prof_bytes;
#define PROF_BEGIN uint32_t _pf0 = sceKernelGetProcessTimeLow()
#define PROF_END(k) (g_prof_us[k] += sceKernelGetProcessTimeLow() - _pf0)
