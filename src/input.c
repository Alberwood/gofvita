/* Entrada: botoes, analogico, toque e acelerometro do Vita convertidos em eventos de toque do jogo (coordenadas 480x320) e em chamadas ao motor.
   Esquema Zeebo mapeado sobre os botoes de tela do jogo (modo de controle "fisico"; no modo "toque" so a tela sensivel ao toque vale).
   MENU : direcional move o cursor; X = toque no cursor (a tela sensivel ao toque tambem funciona).
   VOO  : analogico esquerdo = direcional virtual (toque); X tiro; O turbo; quadrado missil;
          triangulo troca de arma; R botao extra; Start pausa.
   Troca MENU/VOO: mexer o analogico -> VOO; apertar o direcional -> MENU; Start no MENU -> VOO.
   Acelerometro: o movimento do Vita e entregue ao proprio jogo (como o UIAccelerometer do iOS); o jogo decide
   se usa toque ou acelerometro e se inverte o eixo, conforme as opcoes do jogo.
   R+Triangulo: captura de tela (so com a Depuracao ligada). L+R+SELECT: +50000 creditos (so com a Depuracao ligada). L+R+Start: sair. */
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <math.h>
#include <psp2/ctrl.h>
#include <psp2/touch.h>
#include <psp2/motion.h>
#include "input.h"
#include "gl_shims.h"
#include "config.h"
#include "log.h"
#include <kubridge.h>
#include <psp2/kernel/processmgr.h>
extern volatile int g_frame;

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
  {STICK_X, STICK_Y}, {436, 270}, {124, 290}, {380, 255}, {386, 296}, {448, 223}, {449, 29} };

static int inited, flip_x = 1;
static float cx = GW / 2, cy = GH / 2;
static int cross_down, prev_btn;
static int tlog, flog; static uint32_t g_am_cur;
extern int g_ios_v116;   /* 1.1.6 (armv6): rodape/opcoes/diagnosticos de missao nao mapeados; o resto usa a tabela V abaixo */
/* enderecos/offsets do jogo por versao (vptr = __ZTV+8 do binario original, + D = rebase) */
static struct { uint32_t vt_game, vt_title, vt_menu, st_off, mod_off, sw_weapon, cur_slot; } V;
static void vinit(void) {
  static int done; if (done) return; done = 1; const uint32_t D = 0x8FFFF000u;
  if (!g_ios_v116) { V.vt_game = 0x16bf04u + D; V.vt_title = 0x16c134u + D; V.vt_menu = 0x16c020u + D; V.st_off = 0x38; V.mod_off = 0x5c; V.sw_weapon = 0x54055u + D; V.cur_slot = 0x53c9fu + D; }
  else { V.vt_game = 0x35ecc8u + D; V.vt_title = 0x35ef18u + D; V.vt_menu = 0x35edf8u + D; V.st_off = 0x94; V.mod_off = 0xb8; V.sw_weapon = 0x90e3cu + D; V.cur_slot = 0x90e80u + D; }
}
/* diagnostico do rodape (botoes Voltar etc.): le o Layout do jogo (global em 0x16b0e0 -> ponteiro -> ponteiro) e mostra o retangulo */
static void footer_dump(int gx, int gy) {
  if (flog >= 120 || g_ios_v116) return;
  uint32_t a = 0x16b0e0u + 0x8FFFF000u; if (a < 0x90000000u || a > 0x90300000u) return;
  uint32_t p1 = *(volatile uint32_t *)(uintptr_t)a; if (p1 < 0x81000000u || p1 > 0xa0000000u) return;
  uint32_t p2 = *(volatile uint32_t *)(uintptr_t)p1; if (p2 < 0x81000000u || p2 > 0xa0000000u) return;
  volatile int32_t *L = (volatile int32_t *)(uintptr_t)p2; flog++;
  log_printf("[rodape] toque=(%d,%d) topo=%d altura=%d larg=%d x0=%d x1=%d xc=%d estado=%d", gx, gy, L[0x7c / 4], L[0x6c / 4], L[0x68 / 4], L[0x70 / 4], L[0x74 / 4], L[0x78 / 4], L[0x64 / 4]);
}
/* diagnostico do Voltar do Hangar: estado do jogo no fim do toque (MStation +0xb4 = MHangar, +0xb8 = Hangar ativo; MHangar +0x50 = botao do rodape apertado, +0x44 = tela) */
static void footer_end_dump(int gx, int gy) {
  static int n; if (n >= 150 || !g_am_cur || g_ios_v116) return;
  uint32_t mod = *(volatile uint32_t *)(uintptr_t)(g_am_cur + 0x5c); if (mod < 0x81000000u || mod > 0xa0000000u) return;
  uint32_t vt = *(volatile uint32_t *)(uintptr_t)mod; if (vt != 0x16c0d8u + 0x8FFFF000u) return;   /* MStation */
  uint32_t mh = *(volatile uint32_t *)(uintptr_t)(mod + 0xb4); if (mh < 0x81000000u || mh > 0xa0000000u) return;
  n++; log_printf("[rodape] fim (%d,%d) hangar=%u botao=%d tela=%d arrasto=%u/%u station_botao=%d", gx, gy, *(volatile uint8_t *)(uintptr_t)(mod + 0xb8), *(volatile int32_t *)(uintptr_t)(mh + 0x50),
    *(volatile int32_t *)(uintptr_t)(mh + 0x44), *(volatile uint8_t *)(uintptr_t)(mh + 0x60), *(volatile uint8_t *)(uintptr_t)(mh + 0x61), *(volatile int32_t *)(uintptr_t)(mod + 0x94));
}
static int flight;            /* 0 menu, 1 voo */
static int start_entered;     /* Start que entrou no voo nao pausa */
static const int zsign = 1; static int swap_mode = 1, g_inv, g_touch;  /* swap_mode: 0 = inversao nativa do jogo, 1 = trocar up/down quando Inverted Controls ligado */
static uint32_t g_eng; static unsigned g_motion_ticks; static int g_active = -1; static int g_inv_prev = -1, g_touch_prev = -1; static double facc[3]; static int mlog;
static int vt_down[VT_N], vt_x[VT_N], vt_y[VT_N];
static struct { int id, x, y, bx, by, drag; unsigned t0; int moves; } act[8]; static int nact;

/* toque mais tolerante nos botoes do rodape (Voltar etc.): o retangulo do jogo e pequeno e fica no canto da tela;
   perto dele (ate 22 px) o toque e levado para dentro do botao. So em telas de menu/hangar. */
static void footer_snap(int *gx, int *gy);
static void to_game(int tx, int ty, int *gx, int *gy) {
  float px = tx * 960.0f / 1920.0f, py = ty * 544.0f / 1088.0f;
  float x = gl_is_stretched() ? px * GW / 960.0f : (px - PX_OFF) * GW / PX_W, y = py * GH / 544.0f;
  if (y > 308) y = 308;   /* a borda inferior do toque nao acerta os botoes do canto (Voltar); aproxima da area util */
  if (x < 0) x = 0; if (x > GW - 1) x = GW - 1; if (y < 0) y = 0; if (y > GH - 1) y = GH - 1;
  *gx = (int)x; *gy = (int)y;
}
static void flipc(int *x, int *y) { (void)y; if (flip_x) *x = GW - 1 - *x; }

static int tbloq(int gx, int gy) { return gl_menu_blocked(gx, gy); }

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
    uint32_t op = *(volatile uint32_t *)(uintptr_t)(g_ios_v116 ? 0x90364498u : 0x9016a100u);   /* 1.1.6: global do RecordHandler (Globals::init, 0x3fcc4) */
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


/* Inverted Controls so vale no modo toque (analogico): no acelerometro o jogo original ignora a opcao (confirmado no
   binario e no emulador iOS), entao nada e alterado aqui. */
void input_post_update(uint32_t am) { (void)am; }


/* rodape (Voltar etc.): os botoes respondem so dentro do retangulo exato; aproxima toques que caem a poucos pixels fora dele */
static int footer_rect(int *top, int *h, int lo[3], int hi[3]) {
  if (g_ios_v116) return 0;
  uint32_t a = 0x16b0e0u + 0x8FFFF000u;
  uint32_t p1 = *(volatile uint32_t *)(uintptr_t)a; if (p1 < 0x81000000u || p1 > 0xa0000000u) return 0;
  uint32_t p2 = *(volatile uint32_t *)(uintptr_t)p1; if (p2 < 0x81000000u || p2 > 0xa0000000u) return 0;
  volatile int32_t *L = (volatile int32_t *)(uintptr_t)p2;
  int t = L[0x7c / 4], hh = L[0x6c / 4], w = L[0x68 / 4]; if (t < 200 || t > 400 || hh <= 0 || hh > 80 || w <= 0 || w > 300) return 0;
  *top = t; *h = hh; int n = 0;
  int xs[3] = { L[0x70 / 4], L[0x74 / 4], L[0x78 / 4] };
  for (int i = 0; i < 3; i++) {
    int x0 = xs[i], a0, a1;
    if (x0 < 0 || x0 > 480) continue;                    /* 0xffff = botao ausente */
    if (i < 2) { a0 = x0; a1 = x0 + w; } else { a0 = x0 - w / 2; a1 = x0 + w / 2; }
    lo[n] = 480 - a1; hi[n] = 480 - a0; n++;
  }
  return n;
}
static int game_screen(const char **why);
static int ui_module(const char **why) { const char *w; int r = game_screen(&w); if (why) *why = w; return r == 1; }
static void footer_snap(int *gx, int *gy) {
  if (!ui_module(NULL)) return;
  int top, h, lo[3], hi[3]; int n = footer_rect(&top, &h, lo, hi); if (!n) return;
  if (*gy < top - 14 || *gy > top + h + 6) return;
  const int M = 32; int best = -1, bd = 1000;
  for (int i = 0; i < n; i++) {
    int d = *gx < lo[i] ? lo[i] - *gx : (*gx > hi[i] ? *gx - hi[i] : 0);
    if (d <= M && d < bd) { bd = d; best = i; }
  }
  if (best < 0) return;
  int ox = *gx, oy = *gy;
  if (*gx < lo[best] + 3) *gx = lo[best] + 3; if (*gx > hi[best] - 3) *gx = hi[best] - 3;
  if (*gy < top + 3) *gy = top + 3; if (*gy > top + h - 3) *gy = top + h - 3;
  if (ox != *gx || oy != *gy) { static int sl; if (sl++ < 60) log_printf("[rodape] ajuste (%d,%d) -> (%d,%d)", ox, oy, *gx, *gy); }
}
extern volatile int g_frame;
extern int rt_mine_scan(uint32_t vtable, uint32_t *out, int max);
static int diag_t0;
/* Trocar de arma sem passar pelo toque: repete o que MGame::OnTouchBegin faz quando Hud::touchBegin devolve o elemento "arma" (bit 4):
   PlayerEgo::switchWeapon + MGame+0x68 = getCurrentSlot. Respeita as mesmas condicoes (pausa/tutorial, Hud::canSwitchWeapon, espera de 1000 ms). */
static void weapon_switch_direct(void) {

  vinit(); if (!g_am_cur) return;
  uint32_t mod = *(volatile uint32_t *)(uintptr_t)(g_am_cur + V.mod_off);
  if (mod < 0x81000000u || mod > 0xa0000000u) return;
  if (*(volatile uint32_t *)(uintptr_t)mod != V.vt_game) return;                  /* so no MGame */
  for (int o = 0x52; o <= 0x55; o++) if (*(volatile uint8_t *)(uintptr_t)(mod + o)) return;
  uint32_t pl = *(volatile uint32_t *)(uintptr_t)(mod + 0x14), hud = *(volatile uint32_t *)(uintptr_t)(mod + 0x1c);
  if (pl < 0x81000000u || pl > 0xa0000000u || hud < 0x81000000u || hud > 0xa0000000u) return;
  volatile uint8_t *can = (volatile uint8_t *)(uintptr_t)(hud + 0xfb); volatile int32_t *cd = (volatile int32_t *)(uintptr_t)(hud + 0x134);
  if (!*can || *cd > 0) { log_printf("[arma] ignorado: podeTrocar=%d espera=%d", *can, (int)*cd); return; }
  *cd = 1000;
  gcall(V.sw_weapon, pl, 0, 0, 0);                                                    /* PlayerEgo::switchWeapon */
  uint32_t slot = gcall(V.cur_slot, pl, 0, 0, 0);                                    /* PlayerEgo::getCurrentSlot */
  *(volatile uint32_t *)(uintptr_t)(mod + 0x68) = slot;
  log_printf("[arma] troca fisica: espaco atual=%u", slot);
}
/* diagnostico da missao: nivel (indice do switch de createCampaignMission) e minas (PlayerMine) existentes */
static void diag_mission(void) {
  const uint32_t D = 0x8FFFF000u; if (g_ios_v116) return;
  uint32_t slot = *(volatile uint32_t *)(uintptr_t)(0x16b0c0u + D);
  uint32_t lvl = 0xFFFFFFFFu, st = 0, ms = 0;
  if (slot >= 0x81000000u && slot < 0xa0000000u) st = *(volatile uint32_t *)(uintptr_t)slot;
  if (st >= 0x81000000u && st < 0xa0000000u) { ms = gcall(0x5df8fu + D, st, 0, 0, 0); if (ms >= 0x81000000u && ms < 0xa0000000u) lvl = gcall(0x47fe3u + D, ms, 0, 0, 0); }
  log_printf("[missao] quadro=%d status=%08x missao=%08x nivel=%d", g_frame, st, ms, (int)lvl);
  uint32_t o[64]; int n = rt_mine_scan(0x16c3b8u + D, o, 64);
  log_printf("[minas] encontradas=%d", n);
  for (int i = 0; i < n && i < 6; i++) {
    volatile uint32_t *w = (volatile uint32_t *)(uintptr_t)o[i];
    log_printf("[minas] #%d obj=%08x +18=%08x pos(+70)=%d,%d,%d +5c=%08x +88=%08x", i, o[i], w[6], (int)w[0x1c], (int)w[0x1d], (int)w[0x1e], w[0x17], w[0x22]);
  }
}
int input_frame(uint32_t am, touch_fn begin, touch_fn move, touch_fn end) {
  g_am_cur = am;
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
  feed_accel(am);
  if ((b & SCE_CTRL_RTRIGGER) && (pressed & SCE_CTRL_TRIANGLE)) g_want_shot = 1;
  /* ajuda de teste (so com a Depuracao ligada): L+R+SELECT soma 50000 creditos (Status::changeCredits) */
  if (g_cfg.debug && (b & SCE_CTRL_LTRIGGER) && (b & SCE_CTRL_RTRIGGER) && (pressed & SCE_CTRL_SELECT)) {
    const uint32_t D = 0x8FFFF000u;
    uint32_t st = 0;
    if (g_ios_v116) { st = *(volatile uint32_t *)(uintptr_t)(0x36446cu + D); /* 1.1.6: global do Status (Globals::init, 0x3fbd8); creditos em +0 */
      if (st >= 0x81000000u && st < 0xa0000000u && !(st & 3)) {
        int before = *(volatile int *)(uintptr_t)st;
        if (before >= 0 && before < 900000000) { *(volatile int *)(uintptr_t)st = before + 50000; log_printf("[cheat] 1.1.6 creditos %d -> %d (Status=%08x)", before, *(volatile int *)(uintptr_t)st, st); }
        else log_printf("[cheat] 1.1.6 valor implausivel %d em %08x: ignorado", before, st);
      } else log_printf("[cheat] 1.1.6 Status indisponivel (%08x)", st);
    } else {
      uint32_t slot = *(volatile uint32_t *)(uintptr_t)(0x16b0c0u + D);
      if (slot >= 0x81000000u && slot < 0xa0000000u) st = *(volatile uint32_t *)(uintptr_t)slot;
      if (st >= 0x81000000u && st < 0xa0000000u) {
        int before = *(volatile int *)(uintptr_t)st;
        gcall(0x5e09bu + D, st, 50000, 0, 0);
        log_printf("[cheat] creditos %d -> %d", before, *(volatile int *)(uintptr_t)st);
      } else log_printf("[cheat] Status indisponivel (slot=%08x)", slot);
    }
  }

  float ax = (pad.lx - 128) / 128.0f, ay = (pad.ly - 128) / 128.0f;
  int stick_on = (ax > 0.2f || ax < -0.2f || ay > 0.2f || ay < -0.2f);
  { const char *w1; if (game_screen(&w1) == 1) stick_on = 0; }   /* em telas de menu o analogico nao gera toque (selecionava o save automatico) */
  int dpad = (b & (SCE_CTRL_LEFT | SCE_CTRL_RIGHT | SCE_CTRL_UP | SCE_CTRL_DOWN)) != 0;
  int newflight = flight;
  if (stick_on) newflight = 1;
  else if (dpad) newflight = 0;
  else if ((pressed & SCE_CTRL_START) && !flight) { newflight = 1; start_entered = 1; }
  if (!(b & SCE_CTRL_START)) start_entered = 0;
  { /* ao entrar no gameplay, botoes fisicos passam a valer (turbo etc.) */
    static int prev_scr = -1; const char *w0; int scr = game_screen(&w0);
    if (scr == 2 && prev_scr != 2 && !dpad) newflight = 1;
    if (scr == 2 && prev_scr != 2) diag_t0 = g_frame;
    prev_scr = scr;
    g_hud_phys = (g_cfg.ctrl && scr == 2) ? 1 : 0;
    if (scr == 2 && diag_t0 && (g_frame - diag_t0 == 30 || g_frame - diag_t0 == 600 || g_frame - diag_t0 == 1800)) diag_mission();
  }
  if (newflight != flight) {
    if (flight && !newflight) vt_release_all(am, begin, move, end);
    if (cross_down) { gcall((uint32_t)(uintptr_t)end, am, (int)cx, (int)cy, 100); cross_down = 0; }
    flight = newflight; log_printf("[in] modo = %s", flight ? "voo" : "menu");
  }

  if (flight) {
    float sx = 0, sy = 0;
    if (stick_on) { sx = ax; sy = ay;
      /* o analogico do Vita tem limite quadrado (diagonal ate 1,41): fora do circulo do direcional virtual (raio 38) o toque chegava a ~21 px do botao
         Turbo (124,290) e o jogo o acionava (visto uma vez na missao 2). Limita ao circulo e afasta o ponto de toque do Turbo. */
      float m = sqrtf(sx * sx + sy * sy); if (m > 1.0f) { sx /= m; sy /= m; }
      for (int it = 0; it < 12; it++) {
        float px = STICK_X + sx * STICK_R - btn_pos[VT_TURBO][0], py = STICK_Y + sy * STICK_R - btn_pos[VT_TURBO][1];
        if (px * px + py * py >= 44.0f * 44.0f) break;
        sx *= 0.92f; sy *= 0.92f;
      }
    }
    int on = (sx != 0 || sy != 0);
    vt_set(VT_STICK, on, STICK_X + (int)(sx * STICK_R), STICK_Y + (int)(sy * STICK_R), am, begin, move, end);
    vt_set(VT_FIRE,    (b & SCE_CTRL_CROSS) != 0,    btn_pos[VT_FIRE][0],    btn_pos[VT_FIRE][1],    am, begin, move, end);
    vt_set(VT_TURBO,   (b & SCE_CTRL_CIRCLE) != 0,   btn_pos[VT_TURBO][0],   btn_pos[VT_TURBO][1],   am, begin, move, end);
    vt_set(VT_MISSILE, (b & SCE_CTRL_SQUARE) != 0,   btn_pos[VT_MISSILE][0], btn_pos[VT_MISSILE][1], am, begin, move, end);
    if ((pressed & SCE_CTRL_TRIANGLE) && !(b & SCE_CTRL_RTRIGGER)) weapon_switch_direct();
    vt_set(VT_EXTRA,   (b & SCE_CTRL_RTRIGGER) != 0 && !(b & SCE_CTRL_TRIANGLE), btn_pos[VT_EXTRA][0], btn_pos[VT_EXTRA][1], am, begin, move, end);
    vt_set(VT_PAUSE,   (b & SCE_CTRL_START) != 0 && !start_entered, btn_pos[VT_PAUSE][0], btn_pos[VT_PAUSE][1], am, begin, move, end);
  } else {
    /* menu: cursor pelo direcional, X = toque */
    float dx = 0, dy = 0;
    if (b & SCE_CTRL_LEFT) dx -= 3; if (b & SCE_CTRL_RIGHT) dx += 3; if (b & SCE_CTRL_UP) dy -= 3; if (b & SCE_CTRL_DOWN) dy += 3;
    cx += dx; cy += dy; if (cx < 0) cx = 0; if (cx > GW - 1) cx = GW - 1; if (cy < 0) cy = 0; if (cy > GH - 1) cy = GH - 1;
    int down = (b & SCE_CTRL_CROSS) != 0 && !tbloq((int)cx, (int)cy);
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
      int id = td.report[i].id, gx, gy; to_game(td.report[i].x, td.report[i].y, &gx, &gy); if (tbloq(gx, gy)) continue; flipc(&gx, &gy); footer_snap(&gx, &gy);
      seen[nseen++] = id;
      int k; for (k = 0; k < nact; k++) if (act[k].id == id) break;
      if (k == nact && nact < 8) { act[nact].id = id; act[nact].x = gx; act[nact].y = gy; act[nact].bx = gx; act[nact].by = gy; act[nact].drag = 0; act[nact].t0 = sceKernelGetProcessTimeLow(); act[nact].moves = 0; nact++; gcall((uint32_t)(uintptr_t)begin, am, gx, gy, 200 + id);
        if (gy >= 270) footer_dump(gx, gy);
        if (tlog++ < 400) log_printf("[in] toque inicio q=%d id=%d jogo=(%d,%d) voo=%d", g_frame, id, gx, gy, flight); }
      else if (k < nact && (act[k].x != gx || act[k].y != gy)) {
        /* telas de menu/hangar: o dedo sempre desliza 1-3 px durante um toque e o jogo trata esse movimento como arrasto (o Voltar do Hangar falhava
           so nos toques com movimento; com o cursor, que nao se move, nunca falhava). Dentro de uma folga de 8 px o toque continua parado no ponto inicial. */
        if (!act[k].drag && ui_module(NULL)) {
          int dx = gx - act[k].bx, dy = gy - act[k].by; if (dx < 0) dx = -dx; if (dy < 0) dy = -dy;
          if (dx <= 8 && dy <= 8) continue;
        }
        act[k].drag = 1; act[k].x = gx; act[k].y = gy; act[k].moves++; gcall((uint32_t)(uintptr_t)move, am, gx, gy, 200 + id); }
    }
    for (int k = nact - 1; k >= 0; k--) {
      int f = 0; for (int j = 0; j < nseen; j++) if (seen[j] == act[k].id) f = 1;
      if (!f) { if (act[k].y >= 270) footer_end_dump(act[k].x, act[k].y);
        gcall((uint32_t)(uintptr_t)end, am, act[k].x, act[k].y, 200 + act[k].id);
        if (tlog < 800) { tlog++; log_printf("[in] toque fim q=%d id=%d jogo=(%d,%d) dur=%ums moves=%d", g_frame, act[k].id, act[k].x, act[k].y, (sceKernelGetProcessTimeLow() - act[k].t0) / 1000, act[k].moves); } act[k] = act[nact - 1]; nact--; }
    }
  }
  return 0;
}

/* tela atual do jogo: 0 = carregando/sem modulo, 1 = menu/hangar/pausa, 2 = voo */
static int game_screen(const char **why) {
  /* Modulos reconhecidos pela identidade da vtable (endereco do __ZTV+8 no binario original). A versao anterior varria 48 palavras
     da vtable procurando OnUpdate e confundia o Hangar (MStation) com o MTitle, cuja vtable vem logo depois na memoria. */
  vinit(); const uint32_t VT_GAME = V.vt_game, VT_TITLE = V.vt_title, VT_MENU = V.vt_menu;   /* MMainMenu */
  *why = "?"; g_main_menu = 0; g_menu_root = 0;
  if (!g_am_cur) return 0;
  uint32_t st = *(volatile uint32_t *)(uintptr_t)(g_am_cur + V.st_off);          /* 6 = executando; outros = iniciando/carregando */
  if (st != 6) { *why = "carregando"; return 0; }
  uint32_t mod = *(volatile uint32_t *)(uintptr_t)(g_am_cur + V.mod_off);
  if (mod < 0x81000000u || mod > 0xa0000000u) { *why = "sem modulo"; return 0; }
  uint32_t vt = *(volatile uint32_t *)(uintptr_t)mod;
  if (vt < 0x81000000u || vt > 0x90400000u) { *why = "sem vtable"; return 0; }
  g_main_menu = (vt != VT_GAME);              /* selo GoF2 e icone OpenFeint: filtro vale em qualquer modulo fora do voo (ao voltar do Hangar o modulo do menu pode ser outro) */
  if (vt == VT_MENU) {   /* MMainMenu: +0x14 = MenuWindow, MenuWindow+0x24 = menu atual (0 = inicial; Opcoes, Ajuda etc. usam outros numeros) */
    uint32_t mw = *(volatile uint32_t *)(uintptr_t)(mod + 0x14);
    if (mw >= 0x81000000u && mw < 0xa0000000u) {
      uint32_t mn = *(volatile uint32_t *)(uintptr_t)(mw + 0x24); g_menu_root = (mn == 0);   /* layout confirmado nas duas versoes (1.1.6: log mostra 0 no menu inicial) */
      static uint32_t lmn = 0xFFFFFFFFu; if (mn != lmn) { lmn = mn; log_printf("[menu] tela atual do menu = %u%s", mn, mn == 0 ? " (inicial)" : ""); }
    }
  }
  { static uint32_t lvt; if (vt != lvt) { lvt = vt; log_printf("[modulo] vtable=%08x (menu=%08x titulo=%08x voo=%08x)", vt, VT_MENU, VT_TITLE, VT_GAME); } }
  if (vt == VT_GAME) {
    if (*(volatile uint8_t *)(uintptr_t)(mod + 0x52)) { *why = "pausa"; return 1; }
    *why = "voo"; return 2;
  }
  if (vt == VT_TITLE) {
    /* MTitle: +0x2c = etapa (0 = escolha "audio ligado/desligado"; depois as telas de logos Fishlabs/Abyss); +0x14 = janela de escolha ativa */
    uint32_t etapa = *(volatile uint32_t *)(uintptr_t)(mod + 0x2c); uint32_t jan = *(volatile uint8_t *)(uintptr_t)(mod + 0x14);
    static uint32_t le = 0xFFFFFFFFu, lj = 0xFFFFFFFFu;
    if (etapa != le || jan != lj) { le = etapa; lj = jan; log_printf("[titulo] etapa=%u janela=%u", etapa, jan); }
    if (etapa == 0 || jan) { *why = "titulo: escolha"; return 1; }
    *why = "logos"; return 0;
  }
  *why = "menu/hangar"; return 1;
}
/* o cursor so aparece em telas de menu, hangar e pausa: nunca no carregamento nem no voo */
static int ui_screen(void) {
  static int last = -1; const char *why; int show = game_screen(&why) == 1;
  static const char *lw = 0;
  if (show != last || (why != lw && strcmp(why, lw ? lw : ""))) { last = show; lw = why; log_printf("[cursor] %s (%s)", show ? "visivel" : "oculto", why); }
  return show;
}
void input_draw_cursor(void) { if (!flight && ui_screen()) gl_draw_cursor(cx, cy); }
