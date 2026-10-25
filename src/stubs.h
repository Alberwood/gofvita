#pragma once
#include <stdint.h>
#define STUB_SIZE 64
#define TRAMP_SIZE 112
void stubs_set_names(char **names, uint32_t n, uint32_t delta);
void stubs_build(uint8_t *out, uint32_t idx);   /* escreve STUB_SIZE bytes */
extern volatile int tramp_trace_on;
void tramp_build(uint8_t *out, uintptr_t target, const char *name);   /* trampolim ARM: alinha sp em 8 e copia 6 args de pilha */
