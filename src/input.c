/* Fase 5a: entrada. Esquema Zeebo mapeado sobre os botoes de tela do jogo.
   MENU : direcional move o cursor; X = toque no cursor (a tela sensivel ao toque tambem funciona).
   VOO  : analogico esquerdo (ou inclinacao do Vita) = direcional virtual; X tiro; O turbo; quadrado missil;
          triangulo troca de arma; R botao extra; Start pausa.
   Troca MENU/VOO: mexer o analogico -> VOO; apertar o direcional -> MENU; Start no MENU -> VOO.
   SELECT: alterna controle "toque" (analogico) / "acelerometro" (movimento). L+SELECT: recalibra o neutro.
   R+SELECT: inverte o eixo vertical da inclinacao. R+Triangulo: captura de tela. L+R+Start: sair. */
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <math.h>
#include <psp2/ctrl.h>
#include <psp2/touch.h>
#include <psp2/motion.h>
#include "input.h"
#include "gl_shims.h"
#include "log.h"

#define GW 480
#define GH 320
#define PX_OFF 72      /* faixa preta lateral (pixels de tela) */
#define PX_W 816
#define CFG_PATH "ux0:data/gof/config.txt"

/* posicoes dos controles de tela, em coordenadas do jogo como vistas na tela (480x320) */
#define STICK_X 65
#define STICK_Y 249
#define STICK_R 38
enum { VT_STICK, VT_FIRE, VT_TURBO, VT_MISSILE, VT_WEAPON, VT_EXTRA, VT_PAUSE, VT_N };
static const int btn_pos[VT_N][2] = {
  {STICK_X, STICK_Y}, {436, 270}, {124, 290}, {380, 255}, {371, 292}, {448, 223}, {449, 29} };

static int inited, flip_x = 1;
static float cx = GW / 2, cy = GH / 2;
static int cross_down, prev_btn;
static int tlog;
static int flight;            /* 0 menu, 1 voo */
static int start_entered;     /* Start que entrou no voo nao pausa */
static int accel_mode, invert_y;
static float neu_roll, neu_pitch; static int have_neutral;
static int vt_down[VT_N], vt_x[VT_N], vt_y[VT_N];
static struct { int id, x, y; } act[8]; static int nact;

static void to_game(int tx, int ty, int *gx, int *gy) {
  float px = tx * 960.0f / 1920.0f, py = ty * 544.0f / 1088.0f;
  float x = (px - PX_OFF) * GW / PX_W, y = py * GH / 544.0f;
  if (x < 0) x = 0; if (x > GW - 1) x = GW - 1; if (y < 0) y = 0; if (y > GH - 1) y = GH - 1;
  *gx = (int)x; *gy = (int)y;
}
static void flipc(int *x, int *y) { (void)y; if (flip_x) *x = GW - 1 - *x; }

static void cfg_save(void) {
  FILE *f = fopen(CFG_PATH, "w"); if (!f) return;
  fprintf(f, "%d %d\n", accel_mode, invert_y); fclose(f);
}
static void cfg_load(void) {
  FILE *f = fopen(CFG_PATH, "r"); if (!f) return;
  int a = 0, b = 0; if (fscanf(f, "%d %d", &a, &b) == 2) { accel_mode = a != 0; invert_y = b != 0; } fclose(f);
}

/* toque virtual: slot -> evento begin/move/end no jogo */
static void vt_set(int s, int want, int x, int y, uint32_t am, touch_fn begin, touch_fn move, touch_fn end) {
  int ix = x, iy = y; flipc(&ix, &iy);
  uint32_t id = 110 + s;
  if (want && !vt_down[s]) { vt_down[s] = 1; vt_x[s] = ix; vt_y[s] = iy; gcall((uint32_t)(uintptr_t)begin, am, ix, iy, id); }
  else if (want && (vt_x[s] != ix || vt_y[s] != iy)) { vt_x[s] = ix; vt_y[s] = iy; gcall((uint32_t)(uintptr_t)move, am, ix, iy, id); }
  else if (!want && vt_down[s]) { vt_down[s] = 0; gcall((uint32_t)(uintptr_t)end, am, vt_x[s], vt_y[s], id); }
}
static void vt_release_all(uint32_t am, touch_fn begin, touch_fn move, touch_fn end) {
  for (int s = 0; s < VT_N; s++) vt_set(s, 0, 0, 0, am, begin, move, end);
}

static int read_tilt(float *sx, float *sy) {
  SceMotionState ms; memset(&ms, 0, sizeof ms);
  if (sceMotionGetState(&ms) < 0) return 0;
  float ax = ms.acceleration.x, ay = ms.acceleration.y, az = ms.acceleration.z;
  float roll = atan2f(ax, -ay), pitch = atan2f(az, -ay);
  if (!have_neutral) { neu_roll = roll; neu_pitch = pitch; have_neutral = 1; log_printf("[in] neutro calibrado roll=%.2f pitch=%.2f", roll, pitch); }
  float r = (roll - neu_roll), p = (pitch - neu_pitch);
  const float full = 0.45f, dead = 0.05f;   /* ~26 graus = deflexao total; ~3 graus de zona morta */
  r /= full; p /= full;
  if (fabsf(r) < dead / full) r = 0; if (fabsf(p) < dead / full) p = 0;
  if (r > 1) r = 1; if (r < -1) r = -1; if (p > 1) p = 1; if (p < -1) p = -1;
  *sx = r; *sy = invert_y ? -p : p; return 1;
}

int input_frame(uint32_t am, touch_fn begin, touch_fn move, touch_fn end) {
  if (!inited) {
    inited = 1;
    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG);
    sceTouchSetSamplingState(SCE_TOUCH_PORT_FRONT, SCE_TOUCH_SAMPLING_STATE_START);
    sceMotionStartSampling();
    gl_set_rotation(0);
    cfg_load();
    log_printf("[in] controle = %s, inverter vertical = %d", accel_mode ? "acelerometro" : "toque (analogico)", invert_y);
  }
  SceCtrlData pad; memset(&pad, 0, sizeof pad);
  sceCtrlPeekBufferPositive(0, &pad, 1);
  unsigned b = pad.buttons;
  if ((b & (SCE_CTRL_LTRIGGER | SCE_CTRL_RTRIGGER | SCE_CTRL_START)) == (SCE_CTRL_LTRIGGER | SCE_CTRL_RTRIGGER | SCE_CTRL_START)) return 1;

  unsigned pressed = b & ~prev_btn; prev_btn = b;
  if (pressed & SCE_CTRL_SELECT) {
    if (b & SCE_CTRL_LTRIGGER) { have_neutral = 0; log_printf("[in] recalibrando neutro"); }
    else if (b & SCE_CTRL_RTRIGGER) { invert_y = !invert_y; cfg_save(); log_printf("[in] inverter vertical = %d", invert_y); }
    else { accel_mode = !accel_mode; have_neutral = 0; cfg_save(); log_printf("[in] controle = %s", accel_mode ? "acelerometro" : "toque (analogico)"); }
  }
  if ((b & SCE_CTRL_RTRIGGER) && (pressed & SCE_CTRL_TRIANGLE)) g_want_shot = 1;

  float ax = (pad.lx - 128) / 128.0f, ay = (pad.ly - 128) / 128.0f;
  int stick_on = (ax > 0.2f || ax < -0.2f || ay > 0.2f || ay < -0.2f);
  int dpad = (b & (SCE_CTRL_LEFT | SCE_CTRL_RIGHT | SCE_CTRL_UP | SCE_CTRL_DOWN)) != 0;
  int newflight = flight;
  if (stick_on) newflight = 1;
  else if (dpad) newflight = 0;
  else if ((pressed & SCE_CTRL_START) && !flight) { newflight = 1; start_entered = 1; }
  if (!(b & SCE_CTRL_START)) start_entered = 0;
  if (newflight != flight) {
    if (flight && !newflight) vt_release_all(am, begin, move, end);
    if (cross_down) { gcall((uint32_t)(uintptr_t)end, am, (int)cx, (int)cy, 100); cross_down = 0; }
    flight = newflight; log_printf("[in] modo = %s", flight ? "voo" : "menu");
    if (flight && accel_mode) have_neutral = 0;
  }

  if (flight) {
    float sx = 0, sy = 0;
    if (accel_mode) { if (!read_tilt(&sx, &sy)) sx = sy = 0; }
    if (stick_on) { sx = ax; sy = ay; }
    int on = (sx != 0 || sy != 0);
    vt_set(VT_STICK, on, STICK_X + (int)(sx * STICK_R), STICK_Y + (int)(sy * STICK_R), am, begin, move, end);
    vt_set(VT_FIRE,    (b & SCE_CTRL_CROSS) != 0,    btn_pos[VT_FIRE][0],    btn_pos[VT_FIRE][1],    am, begin, move, end);
    vt_set(VT_TURBO,   (b & SCE_CTRL_CIRCLE) != 0,   btn_pos[VT_TURBO][0],   btn_pos[VT_TURBO][1],   am, begin, move, end);
    vt_set(VT_MISSILE, (b & SCE_CTRL_SQUARE) != 0,   btn_pos[VT_MISSILE][0], btn_pos[VT_MISSILE][1], am, begin, move, end);
    vt_set(VT_WEAPON,  (b & SCE_CTRL_TRIANGLE) != 0 && !(b & SCE_CTRL_RTRIGGER), btn_pos[VT_WEAPON][0], btn_pos[VT_WEAPON][1], am, begin, move, end);
    vt_set(VT_EXTRA,   (b & SCE_CTRL_RTRIGGER) != 0 && !(b & SCE_CTRL_TRIANGLE), btn_pos[VT_EXTRA][0], btn_pos[VT_EXTRA][1], am, begin, move, end);
    vt_set(VT_PAUSE,   (b & SCE_CTRL_START) != 0 && !start_entered, btn_pos[VT_PAUSE][0], btn_pos[VT_PAUSE][1], am, begin, move, end);
  } else {
    /* menu: cursor pelo direcional, X = toque */
    float dx = 0, dy = 0;
    if (b & SCE_CTRL_LEFT) dx -= 3; if (b & SCE_CTRL_RIGHT) dx += 3; if (b & SCE_CTRL_UP) dy -= 3; if (b & SCE_CTRL_DOWN) dy += 3;
    cx += dx; cy += dy; if (cx < 0) cx = 0; if (cx > GW - 1) cx = GW - 1; if (cy < 0) cy = 0; if (cy > GH - 1) cy = GH - 1;
    int down = (b & SCE_CTRL_CROSS) != 0;
    int ix = (int)cx, iy = (int)cy; flipc(&ix, &iy);
    if (down && !cross_down) gcall((uint32_t)(uintptr_t)begin, am, ix, iy, 100);
    else if (down && (dx != 0 || dy != 0)) gcall((uint32_t)(uintptr_t)move, am, ix, iy, 100);
    else if (!down && cross_down) gcall((uint32_t)(uintptr_t)end, am, ix, iy, 100);
    cross_down = down;
  }

  /* toque frontal (sempre ativo) */
  SceTouchData td; memset(&td, 0, sizeof td);
  if (sceTouchPeek(SCE_TOUCH_PORT_FRONT, &td, 1) > 0) {
    int seen[8]; int nseen = 0;
    for (int i = 0; i < td.reportNum && i < 6; i++) {
      int id = td.report[i].id, gx, gy; to_game(td.report[i].x, td.report[i].y, &gx, &gy); flipc(&gx, &gy);
      seen[nseen++] = id;
      int k; for (k = 0; k < nact; k++) if (act[k].id == id) break;
      if (k == nact && nact < 8) { act[nact].id = id; act[nact].x = gx; act[nact].y = gy; nact++; gcall((uint32_t)(uintptr_t)begin, am, gx, gy, 200 + id);
        if (tlog++ < 10) log_printf("[in] toque %d jogo=(%d,%d)", id, gx, gy); }
      else if (k < nact && (act[k].x != gx || act[k].y != gy)) { act[k].x = gx; act[k].y = gy; gcall((uint32_t)(uintptr_t)move, am, gx, gy, 200 + id); }
    }
    for (int k = nact - 1; k >= 0; k--) {
      int f = 0; for (int j = 0; j < nseen; j++) if (seen[j] == act[k].id) f = 1;
      if (!f) { gcall((uint32_t)(uintptr_t)end, am, act[k].x, act[k].y, 200 + act[k].id); act[k] = act[nact - 1]; nact--; }
    }
  }
  return 0;
}

void input_draw_cursor(void) { if (!flight) gl_draw_cursor(cx, cy); }
