#pragma once
#include <stdint.h>
/* Arabe: o motor do iOS nao liga letras nem inverte a direcao. A funcao devolve a ordem visual (da esquerda para a
   direita) com as formas de apresentacao (isolada/inicial/medial/final), como o motor Symbian faz ao desenhar. */
int arabic_has(const uint16_t *s, int n);                                  /* 1 se houver letra arabe */
int arabic_visual(const uint16_t *in, int n, uint16_t *out);               /* out com n posicoes; devolve n */
extern uint32_t g_ar_orig_w3, g_ar_orig_w4;
uint32_t ar_hook_getwidth3(uint32_t font, const uint16_t *s, uint32_t len);
uint32_t ar_hook_getwidth4(uint32_t font, const uint16_t *s, uint32_t start, uint32_t cnt);
extern uint32_t g_ar_orig;                                                 /* trampolim para ImageFontDrawString original */
void ar_hook_drawstring(uint32_t font, const uint16_t *s, uint32_t len, uint32_t x, uint32_t y, uint32_t canvas, uint32_t eng, uint32_t flag);
