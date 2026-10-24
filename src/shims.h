#pragma once
#include <stdint.h>
/* Retorna o endereco do substituto para um simbolo importado, ou 0 se ainda nao existe. */
uintptr_t shim_lookup(const char *name);
