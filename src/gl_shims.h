#pragma once
#include <stdint.h>
uintptr_t gl_shim_lookup(const char *name);
void gl_set_rotation(int mode);          /* 0=CW 1=CCW 2=180 3=nenhuma */
void gl_draw_cursor(float gx, float gy); /* cursor em coordenadas do jogo (480x320) */
void gl_begin_frame(void);
int gl_is_stretched(void);               /* 1 = tela 2D esticada na largura (sem barras laterais) */
extern int g_full_enable;
void gl_trace_frame(int on);
void gl_experiment(int id);
void gl_screenshot(const char *path);
void gl_shot_scaled(const char *path, int sc);
void gl_film_start(void);
void gl_film_add(void);
extern volatile unsigned g_draws;
extern volatile int g_want_shot, g_want_trace, g_want_steps;
extern volatile int g_hud_phys;
