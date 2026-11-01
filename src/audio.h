#pragma once
#include <stdint.h>
void audio_init(void);   /* abre a saida de audio e as threads (mixer + decodificador MP3) */
void audio_pump(void);   /* thread principal, uma vez por quadro: chama os callbacks das filas de audio */
uintptr_t audio_shim_lookup(const char *name);
void audio_trace_dump(void);
