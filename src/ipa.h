#pragma once
#include <stdint.h>
/* Extrai Payload/<app>/GalaxyOnFire de um IPA (zip). Retorna buffer malloc ou NULL. */
uint8_t *ipa_read_entry(const char *ipa, const char *suffix, uint32_t *out_size);
