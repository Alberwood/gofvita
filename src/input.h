#pragma once
#include <stdint.h>
typedef void (*touch_fn)(uint32_t am, int x, int y, uint32_t id);
/* Le toque frontal e botoes; injeta eventos de toque no jogo (coordenadas do jogo: 480x320, origem no canto superior esquerdo).
   Retorna 1 se o usuario pediu para sair (L+R+Start). */
int input_frame(uint32_t am, touch_fn begin, touch_fn move, touch_fn end);
uint32_t gcall(uint32_t fn, uint32_t a, uint32_t b, uint32_t c, uint32_t d);
void input_draw_cursor(void); /* desenha o cursor no quadro atual (antes do swap) */
void input_set_engine(uint32_t eng); /* objeto Engine (recebe o acelerometro) */
void input_post_update(uint32_t am); /* apos cada OnUpdate: inversao da arfagem do acelerometro */
