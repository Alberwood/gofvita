/* Fase 5a: entrada. Esquema Zeebo mapeado sobre os botoes de tela do jogo.
   MENU : direcional move o cursor; X = toque no cursor (a tela sensivel ao toque tambem funciona).
   VOO  : analogico esquerdo = direcional virtual (toque); X tiro; O turbo; quadrado missil;
          triangulo troca de arma; R botao extra; Start pausa.
   Troca MENU/VOO: mexer o analogico -> VOO; apertar o direcional -> MENU; Start no MENU -> VOO.
   Acelerometro: o movimento do Vita e entregue ao proprio jogo (como o UIAccelerometer do iOS); o jogo decide
   se usa toque ou acelerometro e se inverte o eixo, conforme as opcoes do jogo.
   L+SELECT: alterna a inversao do acelerometro entre corrigida (padrao) e nativa do jogo. R+Triangulo: captura de tela. L+R+Start: sair. */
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
#include <kubridge.h>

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
static const int zsign = 1; static int swap_mode = 1, g_inv, g_touch;  /* swap_mode: 0 = inversao nativa do jogo, 1 = trocar up/down quando Inverted Controls ligado */
static uint32_t g_eng; static unsigned g_motion_ticks; static int g_active = -1; static int g_inv_prev = -1, g_touch_prev = -1; static double facc[3]; static int mlog;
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
  fprintf(f, "1 %d\n", swap_mode); fclose(f);
}
static void cfg_load(void) {
  FILE *f = fopen(CFG_PATH, "r"); if (!f) return;
  int a = 0, m = 0; if (fscanf(f, "%d %d", &a, &m) >= 1) { (void)a; swap_mode = m ? 1 : 0; } fclose(f);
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


void input_set_engine(uint32_t eng) { g_eng = eng; }

/* entrega o acelerometro ao motor como o AppView faz no iOS: bruto em eng+0x44/0x4c/0x54 (doubles),
   filtrado (0,2*novo + 0,8*anterior) em eng+0x5c/0x64/0x6c, flag "tem acelerometro" em eng+0x78.
   Eixos iOS em paisagem (home a esquerda): x = -y_vita, y = x_vita, z = z_vita. Unidade: g. */
static void feed_accel(uint32_t am) {
  if (!g_eng) return;
  SceMotionState ms; memset(&ms, 0, sizeof ms);
  if (sceMotionGetState(&ms) < 0) return;
  double raw[3] = { -ms.acceleration.y, ms.acceleration.x, zsign * ms.acceleration.z };
  uint8_t *e = (uint8_t *)(uintptr_t)g_eng;
  /* opcoes do jogo: *(0x16b100) aponta para a estrutura (+4 = "Inverted Controls", +5 = "Enable Touch");
     a inversao no acelerometro e aplicada em input_post_update() */
  {
    uint32_t op = *(volatile uint32_t *)(uintptr_t)0x9016a100u;
    if (op > 0x80000000u && op < 0xa0000000u) {
      g_inv = *(volatile uint8_t *)(uintptr_t)(op + 4); g_touch = *(volatile uint8_t *)(uintptr_t)(op + 5);
      if (g_inv != g_inv_prev || g_touch != g_touch_prev) {
        g_inv_prev = g_inv; g_touch_prev = g_touch;
        log_printf("[opt] inverter=%d toque=%d modo=%d", g_inv, g_touch, swap_mode);
      }
    }
  }
  /* como o drawView do iOS: se o byte apontado por *(ApplicationManager) e nao nulo, filtro passa-baixa
     (0,05*novo + 0,95*anterior); senao o valor filtrado decai (x0,95) */
  int active = 0;
  { uint32_t p = am ? *(volatile uint32_t *)(uintptr_t)am : 0; if (p) active = *(volatile uint8_t *)(uintptr_t)p != 0; }
  if (active != g_active) { g_active = active; log_printf("[acc] sensor %s", active ? "ativo" : "inativo"); }
  for (int k = 0; k < 3; k++) {
    if (active) facc[k] = 0.05 * raw[k] + 0.95 * facc[k]; else facc[k] *= 0.95;
    memcpy(e + 0x44 + 8 * k, &raw[k], 8);
    memcpy(e + 0x5c + 8 * k, &facc[k], 8);
  }
  e[0x78] = 1;
  if (mlog < 20 && (g_motion_ticks++ % 120) == 0 && ++mlog)
    log_printf("[acc] vita=(%.2f,%.2f,%.2f) ios=(%.2f,%.2f,%.2f)", ms.acceleration.x, ms.acceleration.y, ms.acceleration.z, raw[0], raw[1], raw[2]);
}


/* Inversao de arfagem: no fim do tratamento de entrada de MGame::OnUpdate ha duas chamadas Thumb BL:
   PlayerEgo::down em 0x454f6 e PlayerEgo::up em 0x4551c (enderecos originais). Com Inverted Controls ligado
   (e acelerometro) os alvos sao trocados. DELTA_IMG = deslocamento do carregamento. */
#define DELTA_IMG 0x8ffff000u
static int g_alias = -1;
static void bl_encode(uint32_t at, uint32_t target, uint16_t out[2]) {
  int32_t off = (int32_t)(target - (at + 4));
  out[0] = (uint16_t)(0xF000 | ((off >> 12) & 0x7FF));
  out[1] = (uint16_t)(0xF800 | ((off >> 1) & 0x7FF));
}
static void set_alias(int on) {
  if (on == g_alias) return;
  g_alias = on;
  const uint32_t at_down = 0x454f6, at_up = 0x4551c, f_down = 0x53ef0, f_up = 0x53e2c;
  uint16_t a[2], b[2];
  bl_encode(at_down, on ? f_up : f_down, a);
  bl_encode(at_up, on ? f_down : f_up, b);
  kuKernelCpuUnrestrictedMemcpy((void *)(uintptr_t)(at_down + DELTA_IMG), a, 4);
  kuKernelCpuUnrestrictedMemcpy((void *)(uintptr_t)(at_up + DELTA_IMG), b, 4);
  kuKernelFlushCaches((void *)(uintptr_t)(at_down + DELTA_IMG), 4);
  kuKernelFlushCaches((void *)(uintptr_t)(at_up + DELTA_IMG), 4);
  uint16_t *pd = (uint16_t *)(uintptr_t)(at_down + DELTA_IMG), *pu = (uint16_t *)(uintptr_t)(at_up + DELTA_IMG);
  log_printf("[alias] troca up/down = %d down=%04x %04x (esperado %04x %04x) up=%04x %04x (esperado %04x %04x)", on, pd[0], pd[1], a[0], a[1], pu[0], pu[1], b[0], b[1]);
}

/* Depois de cada OnUpdate: aplica a troca conforme as opcoes e registra a arfagem real da nave
   (PlayerEgo+0xc0 = angulo de arfagem alterado por up/down; +0xc4 = o de left/right) para comparar ligado/desligado. */
static unsigned pl_tick; static int pl_log, mg_log;
void input_post_update(uint32_t am) {
  if (!am) return;
  set_alias(swap_mode && g_inv && !g_touch);
  uint32_t mod = *(volatile uint32_t *)(uintptr_t)(am + 0x5c);
  if (!mod) return;
  uint32_t vp = *(volatile uint32_t *)(uintptr_t)mod, mg_vptr = *(volatile uint32_t *)(uintptr_t)(0x90000000u + 0x43e58u - 0x1000u);
  if (vp != mg_vptr) { if (mg_log < 3 && (pl_tick++ % 300) == 0) { mg_log++; log_printf("[mod] modulo=%08x vptr=%08x nao e voo", mod, vp); } return; }
  uint32_t pe = *(volatile uint32_t *)(uintptr_t)(mod + 0x14);
  if (!pe || pl_log >= 150 || (pl_tick++ % 20) != 0) return;
  pl_log++;
  uint8_t *e = (uint8_t *)(uintptr_t)g_eng; double ex = 0, ey = 0, ez = 0; if (e) { memcpy(&ex, e + 0x44, 8); memcpy(&ey, e + 0x4c, 8); memcpy(&ez, e + 0x54, 8); }
  uint32_t op = *(volatile uint32_t *)(uintptr_t)0x9016a100u; float calx = 0, calz = 0;
  if (op > 0x80000000u && op < 0xa0000000u) { calx = *(volatile float *)(uintptr_t)(op + 0x10); calz = *(volatile float *)(uintptr_t)(op + 0x14); }
  log_printf("[pitch] arf=%d giro=%d dir=%d | x=%.2f y=%.2f z=%.2f calx=%.2f calz=%.2f | inv=%d toque=%d troca=%d",
             (int)*(volatile uint32_t *)(uintptr_t)(pe + 0xc0), (int)*(volatile uint32_t *)(uintptr_t)(pe + 0xc4), (int)*(volatile uint32_t *)(uintptr_t)(pe + 0x84),
             ex, ey, ez, (double)calx, (double)calz, g_inv, g_touch, g_alias);
}

int input_frame(uint32_t am, touch_fn begin, touch_fn move, touch_fn end) {
  if (!inited) {
    inited = 1;
    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG);
    sceTouchSetSamplingState(SCE_TOUCH_PORT_FRONT, SCE_TOUCH_SAMPLING_STATE_START);
    sceMotionStartSampling();
    gl_set_rotation(0);
    cfg_load();
    log_printf("[in] modo de inversao = %d", swap_mode);
  }
  SceCtrlData pad; memset(&pad, 0, sizeof pad);
  sceCtrlPeekBufferPositive(0, &pad, 1);
  unsigned b = pad.buttons;
  if ((b & (SCE_CTRL_LTRIGGER | SCE_CTRL_RTRIGGER | SCE_CTRL_START)) == (SCE_CTRL_LTRIGGER | SCE_CTRL_RTRIGGER | SCE_CTRL_START)) return 1;

  unsigned pressed = b & ~prev_btn; prev_btn = b;
  if ((pressed & SCE_CTRL_SELECT) && (b & SCE_CTRL_LTRIGGER)) { swap_mode = !swap_mode; cfg_save(); log_printf("[in] modo de inversao do acelerometro = %s", swap_mode ? "corrigido (segue Inverted Controls)" : "nativo do jogo"); }
  feed_accel(am);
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
  }

  if (flight) {
    float sx = 0, sy = 0;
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
