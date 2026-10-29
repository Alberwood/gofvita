/* Fase 4: entrada. Toque frontal -> OnTouch*; direcional/analogico movem um cursor; Cruz = toque no cursor.
   SELECT: troca a rotacao da imagem (CW, CCW, 180, nenhuma). L+SELECT: inverte (180) as coordenadas de toque. */
#include <string.h>
#include <stdlib.h>
#include <psp2/ctrl.h>
#include <psp2/touch.h>
#include "input.h"
#include "gl_shims.h"
#include "log.h"

#define GW 480
#define GH 320
#define PX_OFF 72      /* faixa preta lateral (pixels de tela) */
#define PX_W 816

static int inited, flip_touch = 1;   /* 0 nenhuma, 1 so X (padrao), 2 so Y, 3 X e Y */
static float cx = GW / 2, cy = GH / 2;
static int cross_down, prev_btn, rot_mode;
static int tlog;
static struct { int id, x, y; } act[8]; static int nact;

static void to_game(int tx, int ty, int *gx, int *gy) {
  float px = tx * 960.0f / 1920.0f, py = ty * 544.0f / 1088.0f;
  float x = (px - PX_OFF) * GW / PX_W, y = py * GH / 544.0f;
  if (x < 0) x = 0; if (x > GW - 1) x = GW - 1; if (y < 0) y = 0; if (y > GH - 1) y = GH - 1;
  *gx = (int)x; *gy = (int)y;
}
static void flipc(int *x, int *y) { if (flip_touch & 1) *x = GW - 1 - *x; if (flip_touch & 2) *y = GH - 4 - *y; }

int input_frame(uint32_t am, touch_fn begin, touch_fn move, touch_fn end) {
  if (!inited) {
    inited = 1;
    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG);
    sceTouchSetSamplingState(SCE_TOUCH_PORT_FRONT, SCE_TOUCH_SAMPLING_STATE_START);
    gl_set_rotation(0);
  }
  SceCtrlData pad; memset(&pad, 0, sizeof pad);
  sceCtrlPeekBufferPositive(0, &pad, 1);
  unsigned b = pad.buttons;
  if ((b & (SCE_CTRL_LTRIGGER | SCE_CTRL_RTRIGGER | SCE_CTRL_START)) == (SCE_CTRL_LTRIGGER | SCE_CTRL_RTRIGGER | SCE_CTRL_START)) return 1;

  unsigned pressed = b & ~prev_btn; prev_btn = b;
  if (pressed & SCE_CTRL_SELECT) {
    if (b & SCE_CTRL_LTRIGGER) { flip_touch = (flip_touch + 1) & 3; log_printf("[in] inversao de toque = %d (0=nenhuma 1=X 2=Y 3=XY)", flip_touch); }
    else { rot_mode = (rot_mode + 1) & 3; gl_set_rotation(rot_mode); log_printf("[in] rotacao = %d (0=CW 1=CCW 2=180 3=nenhuma)", rot_mode); }
  }

  if (b & SCE_CTRL_LTRIGGER) {
    if (pressed & SCE_CTRL_SQUARE) gl_experiment(0);
    if (pressed & SCE_CTRL_CIRCLE) gl_experiment(1);
    if (pressed & SCE_CTRL_TRIANGLE) gl_experiment(2);
  }
  if (b & SCE_CTRL_RTRIGGER) {
    if (pressed & SCE_CTRL_TRIANGLE) g_want_shot = 1;
    if (pressed & SCE_CTRL_CIRCLE) { g_want_trace = 1; g_want_steps = 1; log_printf("[in] passos pedidos"); }
    if (pressed & SCE_CTRL_SQUARE) { g_want_trace = 1; log_printf("[in] rastro pedido"); }
  }
  /* cursor: direcional e analogico esquerdo */
  float dx = 0, dy = 0;
  if (b & SCE_CTRL_LEFT) dx -= 3; if (b & SCE_CTRL_RIGHT) dx += 3; if (b & SCE_CTRL_UP) dy -= 3; if (b & SCE_CTRL_DOWN) dy += 3;
  float ax = (pad.lx - 128) / 128.0f, ay = (pad.ly - 128) / 128.0f;
  if (ax > 0.2f || ax < -0.2f) dx += ax * 5; if (ay > 0.2f || ay < -0.2f) dy += ay * 5;
  cx += dx; cy += dy; if (cx < 0) cx = 0; if (cx > GW - 1) cx = GW - 1; if (cy < 0) cy = 0; if (cy > GH - 1) cy = GH - 1;

  int down = (b & SCE_CTRL_CROSS) != 0;
  int ix = (int)cx, iy = (int)cy; flipc(&ix, &iy);
  if (down && !cross_down) {  gcall((uint32_t)(uintptr_t)begin, am, ix, iy, 100); }
  else if (down && (dx != 0 || dy != 0)) gcall((uint32_t)(uintptr_t)move, am, ix, iy, 100);
  else if (!down && cross_down) gcall((uint32_t)(uintptr_t)end, am, ix, iy, 100);
  cross_down = down;

  /* toque frontal */
  SceTouchData td; memset(&td, 0, sizeof td);
  if (sceTouchPeek(SCE_TOUCH_PORT_FRONT, &td, 1) > 0) {
    int seen[8]; int nseen = 0;
    for (int i = 0; i < td.reportNum && i < 6; i++) {
      int id = td.report[i].id, gx, gy; to_game(td.report[i].x, td.report[i].y, &gx, &gy); flipc(&gx, &gy);
      seen[nseen++] = id;
      int k; for (k = 0; k < nact; k++) if (act[k].id == id) break;
      if (k == nact && nact < 8) { act[nact].id = id; act[nact].x = gx; act[nact].y = gy; nact++; {  } gcall((uint32_t)(uintptr_t)begin, am, gx, gy, 200 + id);
        if (tlog++ < 20) log_printf("[in] toque %d raw=(%d,%d) jogo=(%d,%d)", id, td.report[i].x, td.report[i].y, gx, gy); }
      else if (k < nact && (act[k].x != gx || act[k].y != gy)) { act[k].x = gx; act[k].y = gy; gcall((uint32_t)(uintptr_t)move, am, gx, gy, 200 + id); }
    }
    for (int k = nact - 1; k >= 0; k--) {
      int f = 0; for (int j = 0; j < nseen; j++) if (seen[j] == act[k].id) f = 1;
      if (!f) { gcall((uint32_t)(uintptr_t)end, am, act[k].x, act[k].y, 200 + act[k].id); act[k] = act[nact - 1]; nact--; }
    }
  }
  return 0;
}

void input_draw_cursor(void) { gl_draw_cursor(cx, cy); }
