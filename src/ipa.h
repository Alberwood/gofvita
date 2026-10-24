#pragma once
#include <stdint.h>
/* Extrai Payload/<app>/GalaxyOnFire de um IPA (zip). Retorna buffer malloc ou NULL. */
int ipa_extract(const char *ipa, const char *destdir);
uint8_t *ipa_read_entry(const char *ipa, const char *suffix, uint32_t *out_size);
