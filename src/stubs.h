#pragma once
#include <stdint.h>
#define STUB_SIZE 48
void stubs_set_names(char **names, uint32_t n, uint32_t delta);
void stubs_build(uint8_t *out, uint32_t idx);   /* escreve STUB_SIZE bytes */
