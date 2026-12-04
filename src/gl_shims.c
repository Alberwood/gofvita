/* GL ES 1.1 (ponto fixo) do jogo -> vitaGL: estado, matrizes, texturas, desenho, cursor do menu, HUD do modo fisico e filtros 2D
   (escala 1,7x com laterais pretas, recuo de meio texel nas emendas das molduras, da barra de loading e do fundo do mapa estelar).
   Todos os parametros sao inteiros/ponteiros (as variantes *x recebem GLfixed), entao nao ha problema de ABI softfp;
   o trampolim ja alinha a pilha e copia os argumentos de pilha (glTexImage2D tem 9). */
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <vitaGL.h>
#include "gl_shims.h"
#include "log.h"
#include "config.h"
#include "prof.h"

static void s_glViewport(GLint x, GLint y, GLsizei w, GLsizei h);
#define SCR_W 960
#define SCR_H 544
#define GAME_W 480
#define GAME_H 320
/* 480x320 -> escala 1.7 -> 816x544, centralizado (barras laterais de 72 px) */
#define SC_NUM 17
#define SC_DEN 10
#define OFF_X ((SCR_W - GAME_W * SC_NUM / SC_DEN) / 2)
/* telas 2D (introducao, carregamento): esticadas para a largura toda (480 -> 960); o jogo 3D mantem a proporcao */
static int g_stretch, f_3d, f_draws;
int g_full_enable = 0;
int gl_is_stretched(void) { return g_stretch; }
#define VX(x) (g_stretch ? (x) * 2 : OFF_X + (x) * SC_NUM / SC_DEN)
#define VW(w) (g_stretch ? (w) * 2 : (w) * SC_NUM / SC_DEN)

/* diagnostico: erros GL e parametros das primeiras texturas */
static int gerr_n, tex_n, gen_n, tpar_n;
static GLuint cur_tex;
static GLenum s_glGetError(void) { GLenum e = glGetError(); if (e && gerr_n++ < 30) log_printf("[glerr] 0x%04x", e); return e; }
static void tex_dump(int n, int w, int h, const uint8_t *px) {
  if (!g_cfg.debug) return;
  /* estatistica + miniatura BMP (ate 256 px) para ver se o conteudo da textura chegou certo */
  unsigned long sr = 0, sg = 0, sb = 0, sa = 0, cnt = 0, white = 0;
  int step = (w * h > 65536) ? 7 : 1;
  for (long i = 0; i < (long)w * h; i += step) { const uint8_t *q = px + i * 4; sr += q[0]; sg += q[1]; sb += q[2]; sa += q[3]; cnt++; if (q[0] == 255 && q[1] == 255 && q[2] == 255) white++; }
  if (!cnt) return;
  log_printf("[texstat] #%d %dx%d media rgba=(%lu %lu %lu %lu) branco=%lu%%", n, w, h, sr / cnt, sg / cnt, sb / cnt, sa / cnt, white * 100 / cnt);
  int sc = w / 256; if (sc < 1) sc = 1;
  int ow = w / sc, oh = h / sc;
  char path[64]; snprintf(path, sizeof path, "ux0:data/gof/logs/tex_%02d.bmp", n);
  FILE *f = fopen(path, "wb"); if (!f) return;
  uint32_t sz = 54 + ow * oh * 3; uint8_t hd[54] = {0};
  hd[0] = 'B'; hd[1] = 'M'; memcpy(hd + 2, &sz, 4); hd[10] = 54; hd[14] = 40; memcpy(hd + 18, &ow, 4); memcpy(hd + 22, &oh, 4); hd[26] = 1; hd[28] = 24;
  fwrite(hd, 1, 54, f);
  uint8_t *row = (uint8_t *)malloc(ow * 3 + 4);
  for (int y = oh - 1; y >= 0; y--) {
    for (int x = 0; x < ow; x++) { const uint8_t *q = px + ((long)(y * sc) * w + x * sc) * 4; uint8_t a = q[3];
      /* composicao sobre cinza medio para enxergar o alfa */
      row[x*3] = (q[2] * a + 128 * (255 - a)) / 255; row[x*3+1] = (q[1] * a + 128 * (255 - a)) / 255; row[x*3+2] = (q[0] * a + 128 * (255 - a)) / 255; }
    int rl = ow * 3; fwrite(row, 1, rl, f);
    int pad = (4 - rl % 4) % 4; if (pad) fwrite("\0\0\0", 1, pad, f);
  }
  free(row); fclose(f);
}
/* dimensoes de cada textura (por id) para validar a matriz de textura: o jogo usa texcoords GL_SHORT em texels e conta com
   matriz = 1/largura, 1/altura da textura ligada */
static int cur_frame_n;
#define TDIM_N 4096
static struct { uint16_t w, h; } tdim[TDIM_N];
/* nomes de textura "do jogo" (sequencia igual a do iOS: menor nome livre) -> ids reais do vitaGL.
   O jogo guarda o nome da textura da fonte e o reutiliza depois de recarregar os recursos; com a delecao adiada o vitaGL
   entregava ids diferentes e a fonte passava a apontar para outra textura (texto vira blocos cinza). */
static GLuint vmap[TDIM_N]; static uint8_t vused[TDIM_N];
static GLuint v2r(GLuint v) { return (v && v < TDIM_N && vused[v]) ? vmap[v] : v; }
static void s_glTexImage2D(GLenum t, GLint lv, GLint ifmt, GLsizei w, GLsizei h, GLint b, GLenum f, GLenum ty, const void *px) {
  { GLuint id = cur_tex; if (lv == 0 && id < TDIM_N) { tdim[id].w = (uint16_t)w; tdim[id].h = (uint16_t)h; } }
  if (tex_n >= 40 && tex_n < 600 && lv == 0) log_printf("[tex+] q=%d id=%u #%d %dx%d fmt=%x type=%x", cur_frame_n, cur_tex, tex_n + 1, w, h, f, ty);
  if (tex_n++ < 40) {
    log_printf("[tex] id=%u #%d target=%x lv=%d ifmt=%x %dx%d fmt=%x type=%x px=%08x", cur_tex, tex_n, t, lv, ifmt, w, h, f, ty, (unsigned)(uintptr_t)px);
    if (px && f == 0x1908 && ty == 0x1401 && lv == 0) tex_dump(tex_n, w, h, (const uint8_t *)px);
  }
  size_t m0[5] = {0}, m1[5] = {0};
  if (tex_n <= 40) for (int k = 0; k < 5; k++) m0[k] = vglMemFree((vglMemType)k);
  { uint8_t *dil = NULL;
    /* texels transparentes vem com RGB preto (0,0,0,0): o filtro bilinear mistura esse preto com a cor da borda das pecas e gera as linhas escuras
       nas bordas arredondadas. Dilata o RGB dos texels de alpha 0 com a cor dos vizinhos opacos (alpha continua 0): sem recuo de coordenadas, nada se desloca. */
    if (px && f == 0x1908 && ty == 0x1401 && lv == 0 && w >= 4 && h >= 4 && w <= 2048 && h <= 2048 && (dil = (uint8_t *)malloc((size_t)w * h * 4))) {
      memcpy(dil, px, (size_t)w * h * 4);
      const uint8_t *src = (const uint8_t *)px; uint32_t nfix = 0;
      for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { const uint8_t *p0 = src + ((size_t)y * w + x) * 4; if (p0[3]) continue;
        unsigned r = 0, g = 0, bl = 0, c = 0, wt = 0;
        for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) { int xx = x + dx, yy = y + dy; if ((dx | dy) == 0 || xx < 0 || yy < 0 || xx >= w || yy >= h) continue;
          const uint8_t *q = src + ((size_t)yy * w + xx) * 4; if (!q[3]) continue; r += q[0] * q[3]; g += q[1] * q[3]; bl += q[2] * q[3]; wt += q[3]; c++; }
        if (c) { uint8_t *o = dil + ((size_t)y * w + x) * 4; o[0] = (uint8_t)(r / wt); o[1] = (uint8_t)(g / wt); o[2] = (uint8_t)(bl / wt); nfix++; } }
      if (nfix) { static int dn; if (dn++ < 40) log_printf("[patch] textura id=%u %dx%d: RGB de %u texels transparentes dilatado (bordas sem linha escura)", cur_tex, w, h, nfix); px = dil; } }
    PROF_BEGIN; glTexImage2D(t, lv, ifmt, w, h, b, f, ty, px); PROF_END(P_TEX); if (dil) free(dil); }
  if (tex_n <= 40) {
    for (int k = 0; k < 5; k++) m1[k] = vglMemFree((vglMemType)k);
    log_printf("[vmem] id=%u livre antes/depois KB: vram %u/%u ram %u/%u phy %u/%u budget %u/%u ext %u/%u", cur_tex,
      (unsigned)(m0[0]>>10), (unsigned)(m1[0]>>10), (unsigned)(m0[1]>>10), (unsigned)(m1[1]>>10), (unsigned)(m0[2]>>10), (unsigned)(m1[2]>>10),
      (unsigned)(m0[3]>>10), (unsigned)(m1[3]>>10), (unsigned)(m0[4]>>10), (unsigned)(m1[4]>>10));
  }
}
/* vitaGL so aceita UNPACK_ROW_LENGTH; o jogo usa UNPACK_ALIGNMENT=1 (irrelevante para RGBA8) e trata o erro como falha */
static void s_glPixelStorei(GLenum pname, GLint param) { if (pname == 0x0CF5 /* GL_UNPACK_ALIGNMENT */) return; glPixelStorei(pname, param); }
/* ---- rotacao da imagem: o jogo desenha de lado (o UIKit girava a vista no iOS) ---- */
static GLenum cur_mode = 0x1700;
static int rot_mode = 0;
static const GLfloat ROT[4][16] = {
  { 0,-1,0,0,  1,0,0,0,  0,0,1,0,  0,0,0,1 },   /* CW  : (x,y)->(y,-x) */
  { 0, 1,0,0, -1,0,0,0,  0,0,1,0,  0,0,0,1 },   /* CCW : (x,y)->(-y,x) */
  {-1, 0,0,0,  0,-1,0,0, 0,0,1,0,  0,0,0,1 },   /* 180 */
  { 1, 0,0,0,  0,1,0,0,  0,0,1,0,  0,0,0,1 },   /* nenhuma */
};
void gl_set_rotation(int m) { rot_mode = m & 3; }
static int mtr; 
static void s_glMatrixMode(GLenum m) { cur_mode = m; if (mtr) log_printf("[m] MatrixMode %x", m); glMatrixMode(m); }
static void s_glLoadIdentity(void) { if (mtr) log_printf("[m] LoadIdentity (modo %x)", (unsigned)cur_mode); if (cur_mode == 0x1701) glLoadMatrixf(ROT[rot_mode]); else glLoadIdentity(); }
static void s_glLoadMatrixx(const GLfixed *m) { if (mtr) log_printf("[m] LoadMatrixx modo=%x m0=%d m5=%d m12=%d m13=%d", (unsigned)cur_mode, m[0], m[5], m[12], m[13]); if (cur_mode == 0x1701) { glLoadMatrixf(ROT[rot_mode]); glMultMatrixx(m); } else glLoadMatrixx(m); }

/* cursor desenhado por cima do quadro (espaco de tela) */
static void restore_game_state(void);
static GLint g_vp[4] = {0, 0, GAME_W, GAME_H};
void gl_draw_cursor(float gx, float gy) {
  float sx = g_stretch ? gx * 2 : OFF_X + gx * SC_NUM / SC_DEN, sy = gy * SC_NUM / SC_DEN;
  GLfloat v[8 * 2] = { sx - 7, sy - 1, sx + 7, sy - 1, sx + 7, sy + 1, sx - 7, sy + 1,
                       sx - 1, sy - 7, sx + 1, sy - 7, sx + 1, sy + 7, sx - 1, sy + 7 };
  glViewport(0, 0, SCR_W, SCR_H);
  glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); glOrthof(0, SCR_W, SCR_H, 0, -1, 1);
  glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
  glDisable(GL_TEXTURE_2D); glDisable(GL_DEPTH_TEST); glDisable(GL_LIGHTING); glDisable(GL_CULL_FACE);
  glDisableClientState(GL_TEXTURE_COORD_ARRAY); glDisableClientState(GL_COLOR_ARRAY); glDisableClientState(GL_NORMAL_ARRAY);
  glEnableClientState(GL_VERTEX_ARRAY);
  glVertexPointer(2, GL_FLOAT, 0, v);
  glColor4f(1.0f, 0.9f, 0.1f, 1.0f);
  glDrawArrays(GL_TRIANGLE_FAN, 0, 4); glDrawArrays(GL_TRIANGLE_FAN, 4, 4);
  glMatrixMode(GL_PROJECTION); glPopMatrix(); glMatrixMode(GL_MODELVIEW); glPopMatrix();
  glMatrixMode(cur_mode);
  restore_game_state();
  s_glViewport(g_vp[0], g_vp[1], g_vp[2], g_vp[3]);
}

static GLfixed g_cc[4];
static int arr_vtx, arr_tc, arr_col, arr_nrm; static GLenum np_t; static GLsizei np_st; static const void *np_p;
static GLfixed cur_col[4]; static GLenum bf_s, bf_d; static int dmask = 1, cap_b71, cap_be2, cap_b44, cap_b50, cap_de1;

static void s_glClearColorx(GLfixed r, GLfixed g, GLfixed b, GLfixed a) { g_cc[0]=r; g_cc[1]=g; g_cc[2]=b; g_cc[3]=a; glClearColorx(r, g, b, a); }
/* limpa a tela inteira (inclusive as bordas fora do viewport do jogo) para evitar piscar entre buffers */
/* delecao de texturas adiada: evita que o vitaGL reaproveite/limpe ids recem-recriados pelo jogo */
#define DQN 256
static struct { GLuint id; int fr; } dq[DQN]; static int dq_n, cur_frame_n;
static void dq_flush(int force) {
  int j = 0;
  for (int i = 0; i < dq_n; i++) {
    if (force || cur_frame_n - dq[i].fr >= 240) { GLuint id = dq[i].id; glDeleteTextures(1, &id); }
    else dq[j++] = dq[i];
  }
  dq_n = j;
}
/* diagnostico do fundo do menu: assinatura estrutural dos desenhos de cada quadro (textura, mistura, profundidade, modo; sem cores nem posicoes).
   Se a assinatura muda de um quadro para o outro, grava a lista de desenhos do quadro anterior e do atual em [bg] (no maximo 10 eventos, 48 desenhos cada). */
typedef struct { uint16_t tex; uint8_t flg, m; uint16_t bs, bd; uint8_t ca; uint16_t n; } bgrec_t;
static bgrec_t bg_cur[48], bg_prev[48]; static int bg_nc, bg_np, bg_ncur_total, bg_nprev_total, bg_events; static unsigned bg_sig, bg_psig;
static void bg_add(GLenum m, GLsizei n) {
  if (cur_tex == 1) return;   /* textura 1 = atlas da interface (botoes e texto): muda a cada tela e nao interessa para o fundo */
  unsigned f = (cap_be2 ? 1u : 0) | (cap_b71 ? 2u : 0) | (dmask ? 4u : 0) | (cap_de1 ? 8u : 0) | (cap_b44 ? 16u : 0);
  bg_sig = bg_sig * 31u + cur_tex * 7u + f * 13u + bf_s * 5u + bf_d * 3u + (unsigned)m; bg_ncur_total++;
  if (bg_nc < 48) { bgrec_t *r = &bg_cur[bg_nc++]; r->tex = (uint16_t)cur_tex; r->flg = (uint8_t)f; r->m = (uint8_t)m; r->bs = (uint16_t)bf_s; r->bd = (uint16_t)bf_d; r->ca = (uint8_t)(cur_col[3] >> 8); r->n = (uint16_t)n; }
}
static void bg_dump(const char *t, bgrec_t *a, int n, int tot) {
  log_printf("[bg] %s: %d desenhos", t, tot);
  for (int i = 0; i < n; i++) log_printf("[bg]  #%d tex=%u fl=%02x modo=%x mist=%x/%x alfa=%u n=%u", i, a[i].tex, a[i].flg, a[i].m, a[i].bs, a[i].bd, a[i].ca, a[i].n);
}
static void bg_end_frame(void) {
  if (g_main_menu && bg_ncur_total > 0 && bg_psig && bg_sig != bg_psig && bg_events < 10) {
    bg_events++; log_printf("[bg] q=%d: assinatura dos desenhos mudou (%08x -> %08x)", cur_frame_n, bg_psig, bg_sig);
    bg_dump("quadro anterior", bg_prev, bg_np, bg_nprev_total); bg_dump("quadro atual", bg_cur, bg_nc, bg_ncur_total);
  }
  if (bg_ncur_total > 0) { memcpy(bg_prev, bg_cur, sizeof bg_cur); bg_np = bg_nc; bg_nprev_total = bg_ncur_total; bg_psig = bg_sig; }
  bg_nc = 0; bg_ncur_total = 0; bg_sig = 0;
}
void gl_begin_frame(void) {
  cur_frame_n++; dq_flush(0); bg_end_frame();
  if (f_draws > 0) {
    int want = g_full_enable && !f_3d;
    if (want != g_stretch) { g_stretch = want; log_printf("[tela] q=%d %s", cur_frame_n, want ? "2D: esticada na largura" : "3D: proporcao original"); }
  }
  f_draws = 0; f_3d = 0;
  glViewport(0, 0, SCR_W, SCR_H);
  glClearColor(0.f, 0.f, 0.f, 1.f);
  glClear(GL_COLOR_BUFFER_BIT);
  glClearColorx(g_cc[0], g_cc[1], g_cc[2], g_cc[3]);
  s_glViewport(g_vp[0], g_vp[1], g_vp[2], g_vp[3]);
}
static void s_glViewport(GLint x, GLint y, GLsizei w, GLsizei h) {
  g_vp[0]=x; g_vp[1]=y; g_vp[2]=w; g_vp[3]=h;
  glViewport(VX(x), y * SC_NUM / SC_DEN, VW(w), h * SC_NUM / SC_DEN);
}
/* FBO "OES": o jogo so os usa dentro do AppView (ObjC), que nao executamos; basta responder "completo". */
static void s_genobj(GLsizei n, GLuint *p) { for (GLsizei i = 0; i < n; i++) p[i] = 1 + i; }
static void s_nop3(GLenum a, GLuint b) { (void)a; (void)b; }
static void s_nop_del(GLsizei n, const GLuint *p) { (void)n; (void)p; }
static void s_fbrb(GLenum a, GLenum b, GLenum c, GLuint d) { (void)a; (void)b; (void)c; (void)d; }
static GLenum s_fbstatus(GLenum t) { (void)t; return 0x8CD5; }
static void s_rbstorage(GLenum t, GLenum f, GLsizei w, GLsizei h) { (void)t; (void)f; (void)w; (void)h; }
static void s_rbparam(GLenum t, GLenum p, GLint *v) { (void)t; *v = (p == 0x8D42) ? GAME_W : GAME_H; }

static int gi_n;

/* ---- diagnostico: rastro de chamadas GL em quadros escolhidos (gl_trace_frame) ---- */
volatile int g_want_shot, g_want_trace, g_want_steps;
static int step_active;
static int gl_trace, gtn, dtn;
void gl_trace_frame(int on) { mtr = on; gl_trace = on; gtn = 0; dtn = 0; step_active = on && g_want_steps; g_want_steps = 0; }
#define TR(...) do { if (gl_trace && gtn < 120) { gtn++; log_printf(__VA_ARGS__); } } while (0)
static void d_glClear(GLbitfield m) { TR("[s] Clear %x cor=%.2f,%.2f,%.2f,%.2f", m, g_cc[0]/65536.f, g_cc[1]/65536.f, g_cc[2]/65536.f, g_cc[3]/65536.f); glClear(m);
  if ((m & 0x4000) && !g_stretch && OFF_X > 0) {   /* a cor de limpeza do jogo (ex.: branco nos logos) nao pode vazar nas faixas laterais */
    GLint sb[4]; GLboolean was = glIsEnabled(0x0C11); glGetIntegerv(0x0C10, sb);
    glEnable(0x0C11); glClearColor(0.f, 0.f, 0.f, 1.f);
    glScissor(0, 0, OFF_X, SCR_H); glClear(GL_COLOR_BUFFER_BIT);
    glScissor(SCR_W - OFF_X, 0, OFF_X, SCR_H); glClear(GL_COLOR_BUFFER_BIT);
    glScissor(sb[0], sb[1], sb[2], sb[3]); if (!was) glDisable(0x0C11);
    glClearColorx(g_cc[0], g_cc[1], g_cc[2], g_cc[3]);
  } }
static GLint tp_sz; static GLenum tp_t; static GLsizei tp_st; static const void *tp_p;
static GLint vp_sz; static GLenum vp_t; static GLsizei vp_st; static const void *vp_p;
static GLint cp_sz; static GLenum cp_t; static GLsizei cp_st; static const void *cp_p;
/* O cursor (e qualquer desenho nosso) altera o estado GL real; o jogo guarda o estado em cache e nao o reenvia.
   Depois de desenhar o cursor devolvemos exatamente o estado que o jogo pediu. */
static void restore_game_state(void) {
  glColor4x(cur_col[0], cur_col[1], cur_col[2], cur_col[3]);
  if (cap_b71) glEnable(0xb71); else glDisable(0xb71);
  if (cap_be2) glEnable(0xbe2); else glDisable(0xbe2);
  if (cap_b44) glEnable(0xb44); else glDisable(0xb44);
  if (cap_b50) glEnable(0xb50); else glDisable(0xb50);
  if (cap_de1) glEnable(0xde1); else glDisable(0xde1);
  if (vp_p) glVertexPointer(vp_sz, vp_t, vp_st, vp_p);
  if (tp_p) glTexCoordPointer(tp_sz, tp_t, tp_st, tp_p);
  if (np_p) glNormalPointer(np_t, np_st, np_p);
  if (cp_p) glColorPointer(cp_sz, cp_t, cp_st, cp_p);
  if (arr_vtx) glEnableClientState(0x8074); else glDisableClientState(0x8074);
  if (arr_tc) glEnableClientState(0x8078); else glDisableClientState(0x8078);
  if (arr_col) glEnableClientState(0x8076); else glDisableClientState(0x8076);
  if (arr_nrm) glEnableClientState(0x8075); else glDisableClientState(0x8075);
}

static void mat_mul_vec(const float *m, const float *v, float *o) { for (int r = 0; r < 4; r++) o[r] = m[r] * v[0] + m[4 + r] * v[1] + m[8 + r] * v[2] + m[12 + r] * v[3]; }
static void draw_diag(GLenum mode, GLsizei n, GLenum ity, const void *idx) {
  if (!gl_trace || dtn >= 150) return;
  dtn++;
  float mv[16] = {0}, pr[16] = {0};
  glGetFloatv(0x0BA6, mv); glGetFloatv(0x0BA7, pr);
  float mn[3] = {1e30f, 1e30f, 1e30f}, mx[3] = {-1e30f, -1e30f, -1e30f};
  int nn = n > 3000 ? 3000 : n, ok = 0;
  if (vp_p && (vp_t == 0x140c || vp_t == 0x1406) && (ity == 0x1403 || ity == 0x1401) && idx) {
    int stride = vp_st ? vp_st : vp_sz * 4;
    for (int i = 0; i < nn; i++) {
      unsigned ix = ity == 0x1403 ? ((const uint16_t *)idx)[i] : ((const uint8_t *)idx)[i];
      const uint8_t *v = (const uint8_t *)vp_p + ix * stride;
      for (int k = 0; k < 3 && k < vp_sz; k++) {
        float f = vp_t == 0x140c ? ((const int32_t *)v)[k] / 65536.0f : ((const float *)v)[k];
        if (f < mn[k]) mn[k] = f; if (f > mx[k]) mx[k] = f;
      }
      ok = 1;
    }
  }
  { float um[2] = {1e30f, 1e30f}, ux[2] = {-1e30f, -1e30f}; float tm[16] = {0};
    if (tp_p && tp_t == 0x1402 && (ity == 0x1403 || ity == 0x1401) && idx) {
      int tst = tp_st ? tp_st : tp_sz * 2;
      for (int i = 0; i < nn; i++) { unsigned ix = ity == 0x1403 ? ((const uint16_t *)idx)[i] : ((const uint8_t *)idx)[i];
        const int16_t *u = (const int16_t *)((const uint8_t *)tp_p + ix * tst);
        for (int k = 0; k < 2; k++) { if (u[k] < um[k]) um[k] = u[k]; if (u[k] > ux[k]) ux[k] = u[k]; } }
      glGetFloatv(0x0BA8, tm);
      log_printf("[UV] tipo=%x uv=(%.0f %.0f)-(%.0f %.0f) texmat diag=(%.5f %.5f) trans=(%.3f %.3f)", tp_t, um[0], um[1], ux[0], ux[1], tm[0], tm[5], tm[12], tm[13]);
    } else log_printf("[UV] tipo=%x ptr=%d (sem calculo)", tp_t, tp_p != 0); }
  float c[4] = {(mn[0] + mx[0]) / 2, (mn[1] + mx[1]) / 2, (mn[2] + mx[2]) / 2, 1}, e[4], q[4];
  if (!ok) { c[0] = c[1] = c[2] = 0; }
  mat_mul_vec(mv, c, e); mat_mul_vec(pr, e, q);
  log_printf("[D] tex=%u cor=%.2f,%.2f,%.2f,%.2f depth=%d blend=%d(%x,%x) cull=%d luz=%d tex2d=%d dmask=%d", cur_tex, cur_col[0]/65536.f, cur_col[1]/65536.f, cur_col[2]/65536.f, cur_col[3]/65536.f, cap_b71, cap_be2, bf_s, bf_d, cap_b44, cap_b50, cap_de1, dmask);
  log_printf("[D] estado REAL: tex2d=%d depth=%d cull=%d luz=%d blend=%d (jogo pediu tex2d=%d)", glIsEnabled(0xde1), glIsEnabled(0xb71), glIsEnabled(0xb44), glIsEnabled(0xb50), glIsEnabled(0xbe2), cap_de1);
  log_printf("[D] arrays vtx=%d tc=%d col=%d nrm=%d normal(tipo=%x stride=%d) vtx(tipo=%x tam=%d stride=%d) tc(tipo=%x tam=%d stride=%d)", arr_vtx, arr_tc, arr_col, arr_nrm, np_t, np_st, vp_t, vp_sz, vp_st, tp_t, tp_sz, tp_st);
  log_printf("[D] #%d mode=%x n=%d bbox=(%.3f %.3f %.3f)-(%.3f %.3f %.3f) olho=(%.3f %.3f %.3f) clip=(%.2f %.2f %.2f w=%.2f)",
             dtn, mode, n, mn[0], mn[1], mn[2], mx[0], mx[1], mx[2], e[0], e[1], e[2], q[0], q[1], q[2], q[3]);
  if (tp_p && tp_t == 0x1402 && (ity == 0x1403) && idx) {
    int tst = tp_st ? tp_st : tp_sz * 2; int tmn[2] = {32767, 32767}, tmx[2] = {-32768, -32768};
    for (int i = 0; i < nn; i++) { unsigned ix = ((const uint16_t *)idx)[i]; const int16_t *tv = (const int16_t *)((const uint8_t *)tp_p + ix * tst);
      for (int k = 0; k < 2; k++) { if (tv[k] < tmn[k]) tmn[k] = tv[k]; if (tv[k] > tmx[k]) tmx[k] = tv[k]; } }
    float tm[16] = {0}; glGetFloatv(0x0BA8, tm);
    log_printf("[T] texcoord s=[%d..%d] t=[%d..%d] stride=%d | matriz textura: sx=%.6f sy=%.6f tx=%.3f ty=%.3f", tmn[0], tmx[0], tmn[1], tmx[1], tst, tm[0], tm[5], tm[12], tm[13]);
  }
  if (dtn == 1) log_printf("[PR] %.3f %.3f %.3f %.3f | %.3f %.3f %.3f %.3f | %.3f %.3f %.3f %.3f | %.3f %.3f %.3f %.3f", pr[0], pr[1], pr[2], pr[3], pr[4], pr[5], pr[6], pr[7], pr[8], pr[9], pr[10], pr[11], pr[12], pr[13], pr[14], pr[15]);
}
void gl_shot_scaled(const char *path, int sc);
static int exp_on[3] = {0, 1, 0};
static float *tc_buf; 
/* experimento 2: aplica a matriz de textura (escala/inversao) na CPU e entrega floats ja normalizados ao vitaGL */
static int cpu_texcoords(GLsizei n, GLenum ity, const void *idx) {
  if (!tp_p || tp_t != 0x1402 || ity != 0x1403 || !idx || n <= 0 || n > 20000) return 0;
  if (!tc_buf) tc_buf = (float *)malloc(65536 * 2 * sizeof(float)); if (!tc_buf) return 0;
  float tm[16] = {0}; glGetFloatv(0x0BA8, tm);
  float sx = tm[0], sy = tm[5], tx = tm[12], ty = tm[13];
  if (sx == 0.0f && sy == 0.0f) return 0;
  unsigned mx = 0; const uint16_t *ix = (const uint16_t *)idx;
  for (int i = 0; i < n; i++) if (ix[i] > mx) mx = ix[i];
  if (mx >= 65535) return 0;
  int st = tp_st ? tp_st : tp_sz * 2;
  float smin = 1e30f, tmin = 1e30f;
  for (int i = 0; i < n; i++) { const int16_t *v = (const int16_t *)((const uint8_t *)tp_p + ix[i] * st); float a = v[0] * sx + tx, b = v[1] * sy + ty; if (a < smin) smin = a; if (b < tmin) tmin = b; }
  float ds = -floorf(smin + 1e-4f), dt = -floorf(tmin + 1e-4f);
  for (unsigned i = 0; i <= mx; i++) { const int16_t *v = (const int16_t *)((const uint8_t *)tp_p + i * st); tc_buf[i*2] = v[0] * sx + tx + ds; tc_buf[i*2+1] = v[1] * sy + ty + dt; }
  glMatrixMode(GL_TEXTURE); glPushMatrix(); glLoadIdentity();
  glTexCoordPointer(2, GL_FLOAT, 0, tc_buf);
  return 1;
}
static void cpu_texcoords_end(void) {
  glMatrixMode(GL_TEXTURE); glPopMatrix(); glMatrixMode(cur_mode);
  glTexCoordPointer(tp_sz, tp_t, tp_st, tp_p);
}
volatile unsigned g_draws;
static int guard_n;
static struct { GLenum m, t; GLsizei n; const void *i; const void *vp, *np, *tp, *cp; GLsizei vst; GLint vsz; GLenum vty; uint32_t maxidx; int skipped; } ld;
static int addr_ok(uintptr_t a) { return (a >= 0x81000000u && a < 0x8f000000u) || (a >= 0x90000000u && a < 0x901b0000u); }
void gl_last_draw_dump(void) {
  log_printf("[gl] ultimo desenho: mode=%x n=%d type=%x idx=%p maxidx=%u skip=%d  vert=%p(sz=%d t=%x st=%d) nrm=%p tex=%p col=%p", ld.m, ld.n, ld.t, ld.i, ld.maxidx, ld.skipped, ld.vp, ld.vsz, ld.vty, ld.vst, ld.np, ld.tp, ld.cp);
}
/* a matriz de textura NAO e corrigida: o jogo usa 1/1024 tambem em texturas de 512 (a 6z "corrigiu" e quebrou tudo).
   Diagnostico: confere se a textura realmente ligada no vitaGL e a que o jogo pediu (glBindTexture) e religa se diferir */
static int bind_log_n; static unsigned bind_fix_total;
static int texmat_fix_begin(void) {
  if (!cap_de1 || !cur_tex) return 0;
  GLint b = (GLint)v2r(cur_tex); glGetIntegerv(0x8069, &b);
  if ((GLuint)b == v2r(cur_tex)) return 0;
  bind_fix_total++;
  if (bind_log_n < 100 || (bind_fix_total % 2000) == 0) { bind_log_n++; log_printf("[bind] q=%d real=%d jogo=%u (%ux%u) -> religada (total %u)", cur_frame_n, b, cur_tex, cur_tex < TDIM_N ? tdim[cur_tex].w : 0, cur_tex < TDIM_N ? tdim[cur_tex].h : 0, bind_fix_total); }
  glBindTexture(GL_TEXTURE_2D, v2r(cur_tex));
  return 0;
}
static void texmat_fix_end(int f) { (void)f; }

/* modo de controles fisicos: esconde os controles de tela (direcional, tiro, trocar arma, extra) e leva turbo e missil para o
   canto inferior direito como indicadores. Atua sobre os quadros 2D do HUD (matriz com escala 1/256, translacao = pixel). */
volatile int g_hud_phys;
volatile int g_main_menu;
volatile int g_menu_root;
/* menu inicial: icone/rotulo do OpenFeint (canto inferior esquerdo) e o selo "Galaxy on Fire 2 Out Now!" (canto superior direito); coords do jogo 480x320 */
static const struct { int x0, y0, x1, y1; } mb[] = { { 12, 236, 104, 306 }, { 346, 14, 472, 86 } };
static int menu_root_frame = -1000;   /* ultimo quadro em que o logotipo do menu inicial foi desenhado (so a tela inicial o desenha) */
/* caixas dos desenhos que o filtro acabou de esconder (selo e icone do OpenFeint): o toque nessas areas e ignorado enquanto o desenho for escondido, em qualquer tela
   do menu (ex.: menu aberto ao voltar do Hangar). Telas sem esses desenhos (Voltar no canto do icone) nao sao afetadas. */
static int hid_fb = -1000, hid_fo = -1000, hid_b[4], hid_o[4];
int gl_menu_blocked(int gx, int gy) {
  if (g_main_menu) {
    if (cur_frame_n - hid_fb <= 20 && gx >= hid_b[0] && gx <= hid_b[2] && gy >= hid_b[1] && gy <= hid_b[3]) return 1;
    if (cur_frame_n - hid_fo <= 20 && gx >= hid_o[0] && gx <= hid_o[2] && gy >= hid_o[1] && gy <= hid_o[3]) return 1;
  }
  if (!g_main_menu || !g_menu_root || cur_frame_n - menu_root_frame > 30) return 0;   /* so no menu 0: em Opcoes etc. o logotipo tambem aparece e o Voltar fica sobre a area do icone */
  for (unsigned i = 0; i < sizeof mb / sizeof *mb; i++) if (gx >= mb[i].x0 && gx <= mb[i].x1 && gy >= mb[i].y0 && gy <= mb[i].y1) return 1;
  return 0;
}
static const struct { int x, y, r, mode, nx, ny; const char *nm; } hz[] = {
  { 65, 249, 64, 0, 0, 0, "direcional" }, { 436, 270, 46, 0, 0, 0, "tiro" }, { 371, 292, 32, 2, 0, 0, "arma" }, { 448, 223, 32, 0, 0, 0, "extra" },
  { 124, 290, 36, 1, 36, 288, "turbo" }, { 380, 255, 34, 1, 36, 240, "missil" } };
static int hud_log_n;
static int panel_frame = -1000;

/* painel (fundo) do nome/icone da arma em modo fisico: desenhado por nos, arredondado nas duas pontas, junto da borda direita */
#define PN_X0 328.f
#define PN_X1 466.f
#define PN_Y0 280.f
#define PN_Y1 306.f
#define PN_DX 30.f   /* deslocamento do icone e do nome da arma */
static void hud_draw_panel(void) {
  enum { SEG = 10, NP = 2 * (SEG + 1) };
  float r = (PN_Y1 - PN_Y0) / 2.f, cy = (PN_Y0 + PN_Y1) / 2.f; float pts[NP * 2]; int k = 0;
  for (int s = 0; s <= SEG; s++) { float a = -1.5707963f + 3.1415926f * s / SEG; pts[k++] = PN_X1 - r + r * cosf(a); pts[k++] = cy + r * sinf(a); }
  for (int s = 0; s <= SEG; s++) { float a = 1.5707963f + 3.1415926f * s / SEG; pts[k++] = PN_X0 + r + r * cosf(a); pts[k++] = cy + r * sinf(a); }
  float v[(NP + 2) * 2]; v[0] = VX((PN_X0 + PN_X1) / 2.f); v[1] = cy * SC_NUM / SC_DEN;
  for (int i = 0; i < NP; i++) { v[2 + i * 2] = VX(pts[i * 2]); v[3 + i * 2] = pts[i * 2 + 1] * SC_NUM / SC_DEN; }
  v[2 + NP * 2] = v[2]; v[3 + NP * 2] = v[3];
  glViewport(0, 0, SCR_W, SCR_H);
  glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); glOrthof(0, SCR_W, SCR_H, 0, -1, 1);
  glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
  glDisable(GL_TEXTURE_2D); glDisable(GL_DEPTH_TEST); glDisable(GL_LIGHTING); glDisable(GL_CULL_FACE);
  glDisableClientState(GL_TEXTURE_COORD_ARRAY); glDisableClientState(GL_COLOR_ARRAY); glDisableClientState(GL_NORMAL_ARRAY);
  glEnableClientState(GL_VERTEX_ARRAY); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  glVertexPointer(2, GL_FLOAT, 0, v);
  glColor4f(0.03f, 0.16f, 0.20f, 0.60f); glDrawArrays(GL_TRIANGLE_FAN, 0, NP + 2);
  glLineWidth(2.f); glColor4f(0.25f, 0.80f, 0.85f, 0.95f); glVertexPointer(2, GL_FLOAT, 0, v + 2); glDrawArrays(GL_LINE_LOOP, 0, NP);
  glMatrixMode(GL_PROJECTION); glPopMatrix(); glMatrixMode(GL_MODELVIEW); glPopMatrix(); glMatrixMode(cur_mode);
  if (bf_s) glBlendFunc(bf_s, bf_d);
  restore_game_state();
  s_glViewport(g_vp[0], g_vp[1], g_vp[2], g_vp[3]);
}
/* retorna 1 = nao desenhar; 2 = desenhar deslocado (preenche dx,dy em pixels); 0 = normal */
static int hud_filter(GLenum m, GLsizei n, GLenum t, const void *i, float *dx, float *dy) {
  if ((!g_hud_phys && !g_main_menu) || cap_b71 || m != 4 || n != 6 || t != 0x1403 || !i || vp_t != 0x140C || !vp_p || vp_sz < 2) return 0;
  float mv[16]; glGetFloatv(0x0BA6, mv);
  if (fabsf(mv[0] * 65536.f - 256.f) > 2.f || fabsf(mv[5] * 65536.f - 256.f) > 2.f) return 0;
  const uint16_t *ix = (const uint16_t *)i; int st = vp_st ? vp_st : vp_sz * 4;
  float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
  for (int k = 0; k < 6; k++) { const int32_t *v = (const int32_t *)((const uint8_t *)vp_p + ix[k] * st); float vx = v[0] / 65536.f, vy = v[1] / 65536.f;
    if (vx < x0) x0 = vx; if (vx > x1) x1 = vx; if (vy < y0) y0 = vy; if (vy > y1) y1 = vy; }
  float cx2 = mv[12] * 65536.f + (x0 + x1) * 128.f, cy2 = mv[13] * 65536.f + (y0 + y1) * 128.f;
  float qw = (x1 - x0) * 256.f, qh = (y1 - y0) * 256.f;
  if (g_main_menu) {
    /* o fundo do menu tem uma sobreposicao de linhas feita de ladrilhos 16x16 e fios finos de moldura: so esses ficam. Esconde o resto nas duas areas. */
    int tile = fabsf(qw - 16.f) < 1.5f && fabsf(qh - 16.f) < 1.5f;
    if (fabsf(qw - 298.f) < 4.f && fabsf(qh - 106.f) < 4.f) menu_root_frame = cur_frame_n;      /* logotipo: so existe na tela inicial */
    int badge = fabsf(qw - 156.f) < 3.f && fabsf(qh - 114.f) < 3.f;                              /* selo "Galaxy on Fire 2 Out Now!" (156x114) */
    int ofico = fabsf(qw - 63.f) < 3.f && fabsf(qh - 63.f) < 3.f && fabsf(cx2 - 56.f) < 8.f && fabsf(cy2 - 260.f) < 8.f;   /* icone do OpenFeint */
    int hide = badge || ofico;
    if (badge) { hid_fb = cur_frame_n; hid_b[0] = (int)(cx2 - qw / 2 - 4); hid_b[1] = (int)(cy2 - qh / 2 - 4); hid_b[2] = (int)(cx2 + qw / 2 + 4); hid_b[3] = (int)(cy2 + qh / 2 + 4); }
    if (ofico) { hid_fo = cur_frame_n; hid_o[0] = (int)(cx2 - qw / 2 - 4); hid_o[1] = (int)(cy2 - qh / 2 - 4); hid_o[2] = (int)(cx2 + qw / 2 + 4); hid_o[3] = (int)(cy2 + qh / 2 + 4); }
    static int menu_log_n, menu_last_frame; if (cur_frame_n - menu_last_frame > 120) menu_log_n = 0; menu_last_frame = cur_frame_n;   /* o limite vale por visita ao menu */
    if (!tile && menu_log_n < 90) { menu_log_n++; log_printf("[menu] q=%d centro=(%.0f,%.0f) tam=(%.0fx%.0f) tex=%u (%ux%u) -> %s", cur_frame_n, cx2, cy2, qw, qh, cur_tex, cur_tex < TDIM_N ? tdim[cur_tex].w : 0, cur_tex < TDIM_N ? tdim[cur_tex].h : 0, hide ? "oculto" : "mantido"); }
    return hide ? 1 : 0;
  }
  /* painel da arma + botao de tiro e um unico desenho (172x81): corta a parte do botao de tiro (x > 402) */
  if (qw > 150.f && qw < 200.f && qh > 65.f && qh < 100.f && cx2 > 340.f && cx2 < 440.f && cy2 > 250.f) {
    if (hud_log_n < 160) { hud_log_n++; log_printf("[hud] painel da arma substituido centro=(%.0f,%.0f)", cx2, cy2); }
    panel_frame = cur_frame_n;
    return 3;
  }
  /* icone e nome da arma: so existem com o painel desenhado neste quadro ou no anterior (fora disso nada e deslocado) */
  if (qw < 34.f && qh < 24.f && cy2 > 284.f && cy2 < 302.f && cx2 > 316.f && cx2 < 425.f && cur_frame_n - panel_frame <= 1) { *dx = PN_DX; *dy = 0; return 2; }
  int best = -1; float bq = 1e9f;
  for (int b = 0; b < 6; b++) { float ddx = cx2 - hz[b].x, ddy = cy2 - hz[b].y, q = sqrtf(ddx * ddx + ddy * ddy) / hz[b].r; if (q < 1.f && q < bq) { bq = q; best = b; } }
  if (hud_log_n < 160) { hud_log_n++; log_printf("[hud] q=%d centro=(%.0f,%.0f) tam=(%.0fx%.0f) tex=%u -> %s", cur_frame_n, cx2, cy2, (x1 - x0) * 256.f, (y1 - y0) * 256.f, cur_tex, best < 0 ? "mantido" : (hz[best].mode ? "indicador" : "oculto")); }
  if (best < 0) return 0;
  /* so os desenhos grandes dos botoes (63x63, 75x75, 101x106): numeros, colchetes e marcadores que passam pela area ficam */
  if (hz[best].mode == 2) return (qw >= 40.f && qh >= 40.f) ? 1 : 0;
  if (qw < 55.f || qh < 55.f) return 0;
  if (!hz[best].mode) return 1;
  *dx = (float)(hz[best].nx - hz[best].x); *dy = (float)(hz[best].ny - hz[best].y);
  return 2;
}
/* 1.1.6: a faixa de moldura (480x62, uma peca na 1.1.5) vem em 4 pedacos de 120 px do atlas. Com a tela ampliada (~1,7x) o filtro bilinear das bordas
   mistura o texel vizinho do atlas (fora do pedaco) e aparece uma linha escura de ~2 px entre os pedacos. Recuamos meio texel nas bordas U dos pedacos
   de largura ~120 (so desenhos 2D, quadrados de 6 indices, coordenadas GL_SHORT). */
extern int g_ios_v116;
static int16_t seam_tc[256 * 4]; static float seam_tcf[256 * 2]; static GLint seam_sz; static GLenum seam_t; static GLsizei seam_st; static const void *seam_p; static int seam_on; static int seam_log_n;
/* m/n: modo e contagem; arrays=1 -> glDrawArrays (vertices first..first+n-1), arrays=0 -> glDrawElements com indices ix (GL_UNSIGNED_SHORT).
   Aceita quadrados de 6 indices, 6 vertices (triangulos) e tiras de 4 vertices; escala da matriz +-1 (os desenhos espelhados da faixa superior usam -1). */
static int seam_tex_begin(GLenum m, GLsizei n, int arrays, int first, const uint16_t *ix) {
  seam_on = 0;
  if (cap_b71 || !cap_de1 || !arr_tc || !((m == 4 && n == 6) || (m == 5 && n == 4)) || vp_t != 0x140C || !vp_p || vp_sz < 2 || !tp_p || tp_t != 0x1402 || tp_sz != 2 || cur_tex >= TDIM_N || !tdim[cur_tex].w) return 0;
  if (!arrays && !ix) return 0;
  uint32_t vn[6]; uint32_t mx = 0;
  for (int k = 0; k < n; k++) { vn[k] = arrays ? (uint32_t)(first + k) : ix[k]; if (vn[k] > mx) mx = vn[k]; }
  if (!arrays && mx >= 256) return 0;
  float mv[16]; glGetFloatv(0x0BA6, mv);
  int sx_ok = fabsf(fabsf(mv[0] * 65536.f) - 256.f) <= 2.f, sy_ok = fabsf(fabsf(mv[5] * 65536.f) - 256.f) <= 2.f;
  int st = vp_st ? vp_st : vp_sz * 4, tst = tp_st ? tp_st : 4;
  float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
  for (int k = 0; k < n; k++) { const int32_t *v = (const int32_t *)((const uint8_t *)vp_p + vn[k] * st); float vx = v[0] / 65536.f, vy = v[1] / 65536.f; if (vx < x0) x0 = vx; if (vx > x1) x1 = vx; if (vy < y0) y0 = vy; if (vy > y1) y1 = vy; }
  float qw = (x1 - x0) * 256.f, qh = (y1 - y0) * 256.f;
  int umin = 32767, umax = -32768, vmin = 32767, vmax = -32768;
  for (int k = 0; k < n; k++) { const int16_t *u = (const int16_t *)((const uint8_t *)tp_p + vn[k] * tst); if (u[0] < umin) umin = u[0]; if (u[0] > umax) umax = u[0]; if (u[1] < vmin) vmin = u[1]; if (u[1] > vmax) vmax = u[1]; }
  if (g_cfg.debug && qw >= 40.f) { /* diagnostico: desenhos 2D com textura >= 40 px, sem repetir (sem a esfera de 62x62 que se move) */
    static uint32_t seen[256]; static int nseen;
    float cx2 = mv[12] * 65536.f + (x0 + x1) * 128.f, cy2 = mv[13] * 65536.f + (y0 + y1) * 128.f;
    uint32_t h = cur_tex * 2654435761u ^ (uint32_t)(int)qw * 40503u ^ (uint32_t)(int)qh * 9973u ^ (uint32_t)(int)(cx2 / 8) * 31u ^ (uint32_t)(int)(cy2 / 8) * 7u ^ (uint32_t)arrays * 5u ^ (uint32_t)(sx_ok * 2 + sy_ok);
    int dup = 0; for (int k = 0; k < nseen; k++) if (seen[k] == h) { dup = 1; break; }
    if (!dup && nseen < 256) { seen[nseen++] = h;
      log_printf("[2d] q=%d %s m=%x n=%d tex=%u (%ux%u) centro=(%.0f,%.0f) tam=(%.0fx%.0f) mv=(%.2f,%.2f) u=%d..%d v=%d..%d", cur_frame_n, arrays ? "arr" : "elem", m, (int)n, cur_tex, tdim[cur_tex].w, tdim[cur_tex].h, cx2, cy2, qw, qh, mv[0], mv[5], umin, umax, vmin, vmax); }
  }
  /* barra de carregamento (as duas versoes): moldura em duas pecas lado a lado (tex 2: 200x62 e 89x62, encontro em x=285) - linha escura no encontro */
  /* os ids de textura mudam entre sessoes/versoes (1.1.6: 2 ou 3): identificar pelo tamanho da textura (512x512) e pela area do atlas (u=12..412 / 12..190) */
  int loadbar = tdim[cur_tex].w == 512 && tdim[cur_tex].h == 512 && umin == 12 && qh >= 60.f && qh <= 64.f && ((qw >= 198.f && qw <= 202.f && umax == 412) || (qw >= 87.f && qw <= 91.f && umax == 190));
  /* fundo do mapa estelar (as duas versoes): 480x320 em quatro pecas de 240x160 do atlas 1024x1024 (as de baixo espelhadas): linhas em x=240 e y=160 */
  int starbg = tdim[cur_tex].w == 1024 && tdim[cur_tex].h == 1024 && qw >= 238.f && qw <= 242.f && qh >= 158.f && qh <= 162.f && vmin == 1 && vmax == 161 && ((umin == 1 && umax == 241) || (umin == 243 && umax == 483));
  if (!sx_ok || !sy_ok) return 0;
  if (!(loadbar || starbg || (g_ios_v116 && qw >= 112.f && qw <= 128.f))) return 0;   /* as demais pecas 2D: clamp_quad_draw() */
  float tm[16]; glGetFloatv(0x0BA8, tm); if (tm[0] <= 0.f) return 0;
  int half = (int)(0.5f / (tm[0] * tdim[cur_tex].w) + 0.5f); if (half < 1) half = 1;
  int halfv = (starbg && tm[5] > 0.f) ? (int)(0.5f / (tm[5] * tdim[cur_tex].h) + 0.5f) : 0; if (starbg && halfv < 1) halfv = 1;   /* o fundo do mapa tambem recua em V (emenda horizontal) */
  if (umax - umin < 4 * half) return 0;
  uint32_t base = arrays ? (uint32_t)first : 0, cnt = arrays ? (uint32_t)n : mx + 1;
  for (uint32_t k = 0; k < cnt; k++) { const int16_t *u = (const int16_t *)((const uint8_t *)tp_p + (base + k) * tst); seam_tc[k * 2] = u[0]; seam_tc[k * 2 + 1] = u[1]; }
  for (int k = 0; k < n; k++) { int16_t *u = &seam_tc[(vn[k] - base) * 2]; const int16_t *o = (const int16_t *)((const uint8_t *)tp_p + vn[k] * tst); if (o[0] == umin) u[0] = (int16_t)(umin + half); else if (o[0] == umax) u[0] = (int16_t)(umax - half);
    if (halfv) { if (o[1] == vmin) u[1] = (int16_t)(vmin + halfv); else if (o[1] == vmax) u[1] = (int16_t)(vmax - halfv); } }
  seam_sz = tp_sz; seam_t = tp_t; seam_st = tp_st; seam_p = tp_p;
  glTexCoordPointer(2, 0x1402, 4, (const uint8_t *)seam_tc - base * 4);
  if (starbg) { static int sbn; if (sbn++ < 6) log_printf("[seam] fundo do mapa estelar %s tex=%u u=%d..%d v=%d..%d recuo u=%d v=%d (tm %.6f,%.6f)", arrays ? "arr" : "elem", cur_tex, umin, umax, vmin, vmax, half, halfv, tm[0], tm[5]); }
  if (seam_log_n++ < 8) log_printf("[seam] %s tex=%u largura=%.0f u=%d..%d recuo=%d", arrays ? "arr" : "elem", cur_tex, qw, umin, umax, half);
  seam_on = 1; return 1;
}
/* Emulacao exata de clamp-to-edge nas pecas 2D (v01.01rc11). O atlas nao tem margem replicada: nos pixels de borda de cada peca o filtro bilinear mistura o texel
   transparente vizinho (alpha cai, aparece uma linha escura onde duas pecas translucidas se encontram; o RGB preto ja foi tratado pela dilatacao). Recuar as
   coordenadas desloca o conteudo. Aqui o quad vira 3x3 sub-quads: no miolo o mapeamento e o original (linear, sem deslocamento) e nas faixas de meio texel das
   bordas o U/V fica constante no centro do texel de borda, que e exatamente o que o clamp faria. So para quads 2D alinhados aos eixos, cor constante, sem
   recorte nem espelho de textura em um eixo so (U e V sao conferidos vertice a vertice). Retorna 1 se desenhou. */
static int clamp_why;
#define CLR(k) do { clamp_why = (k); return 0; } while (0)
static int clamp_quad_draw(GLenum m, GLsizei n, int arrays, int first, const uint16_t *ix) {
  if (cap_b71 || cap_b50 || !cap_de1 || !arr_tc || arr_col || !((m == 4 && n == 6) || (m == 5 && n == 4)) || vp_t != 0x140C || !vp_p || vp_sz < 2 || !tp_p || tp_t != 0x1402 || tp_sz != 2 || cur_tex >= TDIM_N || !tdim[cur_tex].w) CLR(1);
  if (!arrays && !ix) CLR(2);
  uint32_t vn[6], mx = 0;
  for (int k = 0; k < n; k++) { vn[k] = arrays ? (uint32_t)(first + k) : ix[k]; if (vn[k] > mx) mx = vn[k]; }
  if (!arrays && mx >= 256) CLR(3);
  float mv[16]; glGetFloatv(0x0BA6, mv);
  if (fabsf(fabsf(mv[0] * 65536.f) - 256.f) > 2.f || fabsf(fabsf(mv[5] * 65536.f) - 256.f) > 2.f || fabsf(mv[1] * 65536.f) > 2.f || fabsf(mv[4] * 65536.f) > 2.f) CLR(4);
  int st = vp_st ? vp_st : vp_sz * 4, tst = tp_st ? tp_st : 4;
  int32_t X[6], Y[6]; int U[6], V[6];
  int32_t x0 = 0x7fffffff, x1 = -0x7fffffff, y0 = 0x7fffffff, y1 = -0x7fffffff;
  for (int k = 0; k < n; k++) { const int32_t *v = (const int32_t *)((const uint8_t *)vp_p + vn[k] * st); const int16_t *t = (const int16_t *)((const uint8_t *)tp_p + vn[k] * tst);
    X[k] = v[0]; Y[k] = v[1]; U[k] = t[0]; V[k] = t[1]; if (X[k] < x0) x0 = X[k]; if (X[k] > x1) x1 = X[k]; if (Y[k] < y0) y0 = Y[k]; if (Y[k] > y1) y1 = Y[k]; }
  float qw = (x1 - x0) / 256.f, qh = (y1 - y0) / 256.f;
  /* linhas finas (faixas retas das bordas: 1..5 px de um lado, >= 20 px do outro) tambem entram: sem o clamp elas ficavam 1 px fora da peca de canto */
  int thin = (qw >= 20.f && qh >= 1.f && qh < 6.f) || (qh >= 20.f && qw >= 1.f && qw < 6.f);
  if ((!thin && (qw < 6.f || qh < 6.f)) || qw > 700.f || qh > 500.f || (qh >= 13.5f && qh <= 14.5f && qw <= 20.f)) CLR(5);
  int umin = 32767, umax = -32768, vmin = 32767, vmax = -32768;
  for (int k = 0; k < n; k++) { if (U[k] < umin) umin = U[k]; if (U[k] > umax) umax = U[k]; if (V[k] < vmin) vmin = V[k]; if (V[k] > vmax) vmax = V[k]; }
  if (umax == umin || vmax == vmin) CLR(6);
  /* quads das regras especificas (seam_tex_begin) ficam como estao */
  int loadbar = tdim[cur_tex].w == 512 && tdim[cur_tex].h == 512 && umin == 12 && qh >= 60.f && qh <= 64.f && ((qw >= 198.f && qw <= 202.f && umax == 412) || (qw >= 87.f && qw <= 91.f && umax == 190));
  int starbg = tdim[cur_tex].w == 1024 && tdim[cur_tex].h == 1024 && qw >= 238.f && qw <= 242.f && qh >= 158.f && qh <= 162.f && vmin == 1 && vmax == 161 && ((umin == 1 && umax == 241) || (umin == 243 && umax == 483));
  if (loadbar || starbg || (g_ios_v116 && qw >= 112.f && qw <= 128.f)) CLR(7);
  /* U depende so de X e V so de Y; descobre U/V nas duas bordas */
  int U0 = 0, U1 = 0, V0 = 0, V1 = 0, hu0 = 0, hu1 = 0, hv0 = 0, hv1 = 0;
  for (int k = 0; k < n; k++) {
    if (X[k] == x0) { if (hu0 && U[k] != U0) CLR(8); U0 = U[k]; hu0 = 1; } else if (X[k] == x1) { if (hu1 && U[k] != U1) CLR(9); U1 = U[k]; hu1 = 1; } else CLR(10);
    if (Y[k] == y0) { if (hv0 && V[k] != V0) CLR(11); V0 = V[k]; hv0 = 1; } else if (Y[k] == y1) { if (hv1 && V[k] != V1) CLR(12); V1 = V[k]; hv1 = 1; } else CLR(13); }
  if (!hu0 || !hu1 || !hv0 || !hv1 || (U0 == U1 && V0 == V1)) CLR(14);
  float tg[16]; glGetFloatv(0x0BA8, tg);
  float su = fabsf(tg[0]) * (float)tdim[cur_tex].w, sv = fabsf(tg[5]) * (float)tdim[cur_tex].h;
  if (su <= 0.f || sv <= 0.f || fabsf(tg[1]) > 1e-6f || fabsf(tg[4]) > 1e-6f) CLR(15);
  float spu = fabsf((float)(U1 - U0)) * su, spv = fabsf((float)(V1 - V0)) * sv;   /* texels cobertos (0 = U/V constante) */
  int cu = (U0 == U1), cv = (V0 == V1);
  if ((!cu && spu < 0.9f) || (!cv && spv < 0.9f)) CLR(16);
  /* pecas esticadas (faixas retas das bordas, ex. 398x23 com 11 texels) tambem valem; so sai quem usa coordenadas fora da textura (repeticao/mosaico) */
  { float nu0 = (float)(U0 < U1 ? U0 : U1) * fabsf(tg[0]), nu1 = (float)(U0 < U1 ? U1 : U0) * fabsf(tg[0]), nv0 = (float)(V0 < V1 ? V0 : V1) * fabsf(tg[5]), nv1 = (float)(V0 < V1 ? V1 : V0) * fabsf(tg[5]);
    if (nu0 < 0.f || nv0 < 0.f || nu1 > 1.0001f || nv1 > 1.0001f) CLR(17); }
  float hu = 0.5f / su, hv = 0.5f / sv;                       /* meio texel em unidades de coordenada */
  float du = U1 > U0 ? hu : -hu, dv = V1 > V0 ? hv : -hv;
  float bx = cu ? 0.f : 0.5f * (float)(x1 - x0) / spu, by = cv ? 0.f : 0.5f * (float)(y1 - y0) / spv;   /* meio texel em unidades de vertice */
  int32_t PX[4] = { x0, (int32_t)lroundf((float)x0 + bx), (int32_t)lroundf((float)x1 - bx), x1 }, PY[4] = { y0, (int32_t)lroundf((float)y0 + by), (int32_t)lroundf((float)y1 - by), y1 };
  float TU[4] = { (float)U0 + du, (float)U0 + du, (float)U1 - du, (float)U1 - du }, TV[4] = { (float)V0 + dv, (float)V0 + dv, (float)V1 - dv, (float)V1 - dv };
  if (cu) TU[0] = TU[1] = TU[2] = TU[3] = (float)U0;
  if (cv) TV[0] = TV[1] = TV[2] = TV[3] = (float)V0;
  if (spu <= 1.05f && !cu) TU[0] = TU[1] = TU[2] = TU[3] = 0.5f * ((float)U0 + (float)U1);   /* um texel so: tudo no centro dele */
  if (spv <= 1.05f && !cv) TV[0] = TV[1] = TV[2] = TV[3] = 0.5f * ((float)V0 + (float)V1);
  /* orientacao do desenho original (cull ligado): area do primeiro triangulo em coordenadas do vertice */
  float area = (float)(X[1] - X[0]) * (float)(Y[2] - Y[0]) - (float)(X[2] - X[0]) * (float)(Y[1] - Y[0]);
  if (area == 0.f) CLR(18);
  static int32_t vb[16][2]; static float tb[16][2]; static uint16_t ib[54], ibn[54]; static int ib_ok;
  for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) { vb[j * 4 + i][0] = PX[i]; vb[j * 4 + i][1] = PY[j]; tb[j * 4 + i][0] = TU[i]; tb[j * 4 + i][1] = TV[j]; }
  if (!ib_ok) { int c = 0; for (int j = 0; j < 3; j++) for (int i = 0; i < 3; i++) { uint16_t a = (uint16_t)(j * 4 + i), b = a + 1, d = a + 4, e = d + 1; ib[c] = a; ib[c + 1] = b; ib[c + 2] = d; ib[c + 3] = b; ib[c + 4] = e; ib[c + 5] = d; ibn[c] = a; ibn[c + 1] = d; ibn[c + 2] = b; ibn[c + 3] = b; ibn[c + 4] = d; ibn[c + 5] = e; c += 6; } ib_ok = 1; }
  /* ib: sentido de area > 0 em coordenadas do vertice; ibn: o oposto (igual ao do desenho original) */
  glVertexPointer(2, 0x140C, 8, vb); glTexCoordPointer(2, 0x1406, 8, tb);
  { PROF_BEGIN; glDrawElements(4, 54, 0x1403, area > 0.f ? ib : ibn); PROF_END(P_DRAW); }
  glVertexPointer(vp_sz, vp_t, vp_st, vp_p); glTexCoordPointer(tp_sz, tp_t, tp_st, tp_p);
  { static uint32_t seen[400]; static int ns; float sxm = mv[0] > 0.f ? 1.f : -1.f, sym = mv[5] > 0.f ? 1.f : -1.f, tx = mv[12] * 65536.f, ty = mv[13] * 65536.f;
    float gxa = tx + sxm * (x0 / 256.f), gxb = tx + sxm * (x1 / 256.f), gya = ty + sym * (y0 / 256.f), gyb = ty + sym * (y1 / 256.f);
    uint32_t h = cur_tex * 2654435761u ^ (uint32_t)(int)qw * 40503u ^ (uint32_t)(int)qh * 9973u ^ (uint32_t)(umin * 31 + vmin * 7 + umax * 3 + vmax) ^ (uint32_t)(int)(gxa * 4.f) * 77u ^ (uint32_t)(int)(gya * 4.f) * 131u;
    int dup = 0; for (int k = 0; k < ns; k++) if (seen[k] == h) { dup = 1; break; }
    if (!dup && ns < 400 && !(qw > 15.5f && qw < 16.5f && qh > 15.5f && qh < 16.5f)) { seen[ns++] = h; if (g_cfg.debug) log_printf("[clamp] %stex=%u (%ux%u) tam=(%.0fx%.0f) u=%d..%d v=%d..%d pos x=%.2f..%.2f y=%.2f..%.2f espelho=%d,%d", thin ? "fina " : "", cur_tex, tdim[cur_tex].w, tdim[cur_tex].h, qw, qh, U0, U1, V0, V1, gxa < gxb ? gxa : gxb, gxa < gxb ? gxb : gxa, gya < gyb ? gya : gyb, gya < gyb ? gyb : gya, sxm < 0.f, sym < 0.f); } }
  return 1;
}
/* diagnostico (so Depuracao): quads 2D grandes ou finos que o clamp nao tratou, com o motivo provavel */
static void clamp_reject_log(GLenum m, GLsizei n, int arrays, int first, const uint16_t *ix) {
  if (!g_cfg.debug || !((m == 4 && n == 6) || (m == 5 && n == 4)) || vp_t != 0x140C || !vp_p || vp_sz < 2 || !tp_p || tp_t != 0x1402 || tp_sz != 2 || cur_tex >= TDIM_N || !tdim[cur_tex].w || (!arrays && !ix)) return;
  uint32_t vn[6], mx = 0; for (int k = 0; k < n; k++) { vn[k] = arrays ? (uint32_t)(first + k) : ix[k]; if (vn[k] > mx) mx = vn[k]; }
  if (!arrays && mx >= 256) return;
  float mv[16]; glGetFloatv(0x0BA6, mv);
  if (fabsf(fabsf(mv[0] * 65536.f) - 256.f) > 2.f || fabsf(fabsf(mv[5] * 65536.f) - 256.f) > 2.f) return;
  int st = vp_st ? vp_st : vp_sz * 4, tst = tp_st ? tp_st : 4;
  int32_t x0 = 0x7fffffff, x1 = -0x7fffffff, y0 = 0x7fffffff, y1 = -0x7fffffff; int um = 32767, uM = -32768, vm = 32767, vM = -32768;
  for (int k = 0; k < n; k++) { const int32_t *v = (const int32_t *)((const uint8_t *)vp_p + vn[k] * st); const int16_t *t = (const int16_t *)((const uint8_t *)tp_p + vn[k] * tst);
    if (v[0] < x0) x0 = v[0]; if (v[0] > x1) x1 = v[0]; if (v[1] < y0) y0 = v[1]; if (v[1] > y1) y1 = v[1]; if (t[0] < um) um = t[0]; if (t[0] > uM) uM = t[0]; if (t[1] < vm) vm = t[1]; if (t[1] > vM) vM = t[1]; }
  float qw = (x1 - x0) / 256.f, qh = (y1 - y0) / 256.f;
  if ((qw < 20.f && qh < 20.f) || (qw > 15.5f && qw < 16.5f && qh > 15.5f && qh < 16.5f)) return;
  static uint32_t seen[150]; static int ns; uint32_t h = cur_tex * 2654435761u ^ (uint32_t)(int)qw * 40503u ^ (uint32_t)(int)qh * 9973u ^ (uint32_t)(um * 31 + vm * 7 + uM * 3 + vM) ^ (uint32_t)(int)(((mv[12] * 65536.f) + x0 / 256.f) * 4.f) * 77u ^ (uint32_t)(int)(((mv[13] * 65536.f) + y0 / 256.f) * 4.f) * 131u;
  for (int k = 0; k < ns; k++) if (seen[k] == h) return;
  if (ns >= 150) return; seen[ns++] = h;
  log_printf("[clamp-nao] motivo=%d pos=(%.2f,%.2f) cor=%.2f,%.2f,%.2f,%.2f tex=%u (%ux%u) m=%x n=%d tam=(%.0fx%.0f) u=%d..%d v=%d..%d cor=%d cull=%d luz=%d depth=%d tex2d=%d", clamp_why, mv[12] * 65536.f + (mv[0] > 0 ? x0 : -x1) / 256.f, mv[13] * 65536.f + (mv[5] > 0 ? y0 : -y1) / 256.f, cur_col[0] / 65536.f, cur_col[1] / 65536.f, cur_col[2] / 65536.f, cur_col[3] / 65536.f, cur_tex, tdim[cur_tex].w, tdim[cur_tex].h, m, (int)n, qw, qh, um, uM, vm, vM, arr_col, cap_b44, cap_b50, cap_b71, cap_de1);
}
/* Linhas GL 2D alinhadas aos eixos (bordas dos paineis, caixas, barras) viram quads de 1 pixel do jogo (v01.01rc19). O jogo desenha essas linhas com GL_LINES de 1 px em
   coordenadas inteiras, e a regra de rasterizacao do iOS escolhe: linha horizontal em Y -> linha de pixels Y-1, colunas [x1,x2); linha vertical em X -> coluna X, linhas
   [y1,y2) (confere com as pecas de canto 11x23, cuja linha de borda fica nas linhas 48/284 e colunas 30/449). Na Vita a linha de 1 px de tela, em fronteira de pixel
   a 1,7x, caia 1 px fora do arco; como quad de 1 pixel do jogo ela cobre exatamente a mesma faixa do arco. GL_LINES (n=2) e GL_LINE_LOOP (n=4, retangulo). */
static int line_as_quad(GLenum m, GLsizei n, int arrays, int first, const uint16_t *ix) {
  if (!((m == 1 && n == 2) || (m == 2 && n == 4)) || cap_b71 || cap_de1 || arr_col || vp_t != 0x140C || !vp_p || vp_sz < 2 || (!arrays && !ix)) return 0;
  float mv[16]; glGetFloatv(0x0BA6, mv);
  if (fabsf(fabsf(mv[0] * 65536.f) - 256.f) > 2.f || fabsf(fabsf(mv[5] * 65536.f) - 256.f) > 2.f || fabsf(mv[1] * 65536.f) > 2.f || fabsf(mv[4] * 65536.f) > 2.f) return 0;
  float sx = mv[0] > 0.f ? 1.f : -1.f, sy = mv[5] > 0.f ? 1.f : -1.f, tx = mv[12] * 65536.f, ty = mv[13] * 65536.f;
  int st = vp_st ? vp_st : vp_sz * 4; float gx[4], gy[4];
  for (int k = 0; k < n; k++) { uint32_t vi = arrays ? (uint32_t)(first + k) : ix[k]; if (!arrays && vi >= 4096) return 0; const int32_t *v = (const int32_t *)((const uint8_t *)vp_p + vi * st);
    gx[k] = tx + sx * (v[0] / 256.f); gy[k] = ty + sy * (v[1] / 256.f); if (fabsf(gx[k] - floorf(gx[k] + 0.5f)) > 0.01f || fabsf(gy[k] - floorf(gy[k] + 0.5f)) > 0.01f) return 0; }
  int ne = (m == 1) ? 1 : 4; float rx0[4], rx1[4], ry0[4], ry1[4];
  for (int e = 0; e < ne; e++) { int a = e, b = (m == 1) ? 1 : (e + 1) % 4; float xa = floorf(gx[a] + 0.5f), xb = floorf(gx[b] + 0.5f), ya = floorf(gy[a] + 0.5f), yb = floorf(gy[b] + 0.5f);
    if (ya == yb && xa != xb) { rx0[e] = xa < xb ? xa : xb; rx1[e] = xa < xb ? xb : xa; ry0[e] = ya - 1.f; ry1[e] = ya; }
    else if (xa == xb && ya != yb) { rx0[e] = xa; rx1[e] = xa + 1.f; ry0[e] = ya < yb ? ya : yb; ry1[e] = ya < yb ? yb : ya; }
    else return 0; }
  static int32_t vb[24][2]; int nv = 0;
  for (int e = 0; e < ne; e++) { int32_t X0 = (int32_t)lroundf((rx0[e] - tx) * sx * 256.f), X1 = (int32_t)lroundf((rx1[e] - tx) * sx * 256.f), Y0 = (int32_t)lroundf((ry0[e] - ty) * sy * 256.f), Y1 = (int32_t)lroundf((ry1[e] - ty) * sy * 256.f);
    int32_t q[6][2] = { {X0, Y0}, {X1, Y0}, {X0, Y1}, {X1, Y0}, {X1, Y1}, {X0, Y1} }; for (int k = 0; k < 6; k++) { vb[nv][0] = q[k][0]; vb[nv][1] = q[k][1]; nv++; } }
  if (cap_b44) glDisable(0xb44);
  if (arr_tc) glDisableClientState(0x8078);
  glVertexPointer(2, 0x140C, 8, vb);
  glDrawArrays(4, 0, nv);
  glVertexPointer(vp_sz, vp_t, vp_st, vp_p);
  if (arr_tc) glEnableClientState(0x8078);
  if (cap_b44) glEnable(0xb44);
  { static int ln; if (ln++ < 4) log_printf("[patch] linhas GL 2D desenhadas como quads de 1 pixel do jogo (bordas alinhadas com as pecas de canto): modo=%x n=%d", m, (int)n); }
  return 1;
}
/* diagnostico (so Depuracao): desenhos que nao sao triangulos (linhas/pontos), com a geometria em pixels do jogo */
static void prim_log(GLenum m, GLsizei n, int arrays, int first, const uint16_t *ix) {
  if (!g_cfg.debug || m == 4 || m == 5 || m == 6 || !vp_p) return;
  static int cnt; static uint32_t seen[80]; static int ns; if (cnt > 400) return;
  float mv[16]; glGetFloatv(0x0BA6, mv);
  float tx = mv[12] * 65536.f, ty = mv[13] * 65536.f, sx = mv[0] * 65536.f / 256.f, sy = mv[5] * 65536.f / 256.f;
  int st = vp_st ? vp_st : (vp_t == 0x140C ? 4 : vp_t == 0x1406 ? 4 : 2) * vp_sz; int k = n < 4 ? n : 4; float gx[4], gy[4]; uint32_t h = m * 131u + (uint32_t)n;
  for (int i = 0; i < k; i++) { uint32_t vi = arrays ? (uint32_t)(first + i) : (ix ? ix[i] : (uint32_t)i); const uint8_t *q = (const uint8_t *)vp_p + vi * st; float a, b;
    if (vp_t == 0x140C) { a = ((const int32_t *)q)[0] / 256.f; b = ((const int32_t *)q)[1] / 256.f; } else if (vp_t == 0x1406) { a = ((const float *)q)[0]; b = ((const float *)q)[1]; } else { a = ((const int16_t *)q)[0]; b = ((const int16_t *)q)[1]; }
    gx[i] = tx + sx * a; gy[i] = ty + sy * b; h = h * 31u + (uint32_t)(int)(gx[i] * 2.f) * 7u + (uint32_t)(int)(gy[i] * 2.f); }
  for (int i = 0; i < ns; i++) if (seen[i] == h) return;
  if (ns < 80) seen[ns++] = h; cnt++;
  log_printf("[prim] modo=%x n=%d tex=%u tex2d=%d tipo=%x cor=%.2f,%.2f,%.2f,%.2f v=(%.2f,%.2f)(%.2f,%.2f)(%.2f,%.2f)(%.2f,%.2f)", m, (int)n, cur_tex, cap_de1, vp_t, cur_col[0] / 65536.f, cur_col[1] / 65536.f, cur_col[2] / 65536.f, cur_col[3] / 65536.f, gx[0], gy[0], k > 1 ? gx[1] : 0.f, k > 1 ? gy[1] : 0.f, k > 2 ? gx[2] : 0.f, k > 2 ? gy[2] : 0.f, k > 3 ? gx[3] : 0.f, k > 3 ? gy[3] : 0.f);
}
static int seam_begin(GLenum m, GLsizei n, int arrays, int first, const uint16_t *ix) { prim_log(m, n, arrays, first, ix); return seam_tex_begin(m, n, arrays, first, ix); }
static void seam_end(void) { if (seam_on) { glTexCoordPointer(seam_sz, seam_t, seam_st, seam_p); seam_on = 0; } }
static void d_glDrawElements(GLenum m, GLsizei n, GLenum t, const void *i) { f_draws++; if (cap_b71) f_3d = 1;
  g_draws++; bg_add(m, n);
  ld.m = m; ld.n = n; ld.t = t; ld.i = i; ld.vp = vp_p; ld.np = np_p; ld.tp = tp_p; ld.cp = cp_p; ld.vst = vp_st; ld.vsz = vp_sz; ld.vty = vp_t; ld.skipped = 0; ld.maxidx = 0;
  if (n > 0 && i && (t == 0x1403 || t == 0x1401)) {          /* guarda: indices/ponteiros invalidos derrubavam o jogo dentro do vitaGL */
    uint32_t mx = 0;
    if (addr_ok((uintptr_t)i) && addr_ok((uintptr_t)i + n * (t == 0x1403 ? 2 : 1) - 1)) {
      for (int k = 0; k < n; k++) { uint32_t v = t == 0x1403 ? ((const uint16_t *)i)[k] : ((const uint8_t *)i)[k]; if (v > mx) mx = v; }
      ld.maxidx = mx;
      uintptr_t vend = (uintptr_t)vp_p + (uintptr_t)mx * (vp_st ? (uintptr_t)vp_st : 12u) + 12u;
      if (!addr_ok((uintptr_t)vp_p) || !addr_ok(vend)) ld.skipped = 1;
    } else ld.skipped = 1;
    if (ld.skipped) { if (guard_n++ < 30) log_printf("[guard] desenho ignorado: n=%d t=%x idx=%p maxidx=%u vert=%p st=%d", n, t, i, mx, vp_p, vp_st); return; }
  }
  float hdx = 0, hdy = 0; int hf = hud_filter(m, n, t, i, &hdx, &hdy);
  if (hf == 1) return;
  if (hf == 2) { float mv[16]; glGetFloatv(0x0BA6, mv); mv[12] += hdx / 65536.f; mv[13] += hdy / 65536.f; glPushMatrix(); glLoadMatrixf(mv); }
  if (hf == 3) { hud_draw_panel(); return; }
  if (hf == 2) { /* matriz ja ajustada acima */ }
  draw_diag(m, n, t, i);
  int cpu = exp_on[2] ? cpu_texcoords(n, t, i) : 0;
  int nrm_off = (!exp_on[1]) && arr_nrm && !cap_b50;
  if (nrm_off) glDisableClientState(0x8075);
  int tmf = texmat_fix_begin();
  if (!line_as_quad(m, n, 0, 0, (t == 0x1403) ? (const uint16_t *)i : 0) && !clamp_quad_draw(m, n, 0, 0, (t == 0x1403) ? (const uint16_t *)i : 0)) {
    clamp_reject_log(m, n, 0, 0, (t == 0x1403) ? (const uint16_t *)i : 0);
    seam_begin(m, n, 0, 0, (t == 0x1403) ? (const uint16_t *)i : 0);
    { PROF_BEGIN; glDrawElements(m, n, t, i); PROF_END(P_DRAW); }
    seam_end();
  }
  texmat_fix_end(tmf);
  if (hf == 2) glPopMatrix();
  if (nrm_off) glEnableClientState(0x8075);
  if (cpu) cpu_texcoords_end();
  if (step_active && dtn >= 1 && dtn <= 12) { char pth[64]; snprintf(pth, sizeof pth, "ux0:data/gof/logs/step_%02d.bmp", dtn); gl_shot_scaled(pth, 2); }
}
static void d_glDrawArrays(GLenum m, GLint f, GLsizei n) { g_draws++; bg_add(m, n); f_draws++; if (cap_b71) f_3d = 1; TR("[d] DrawArrays mode=%x first=%d n=%d", m, f, n); if (!line_as_quad(m, n, 1, f, 0) && !clamp_quad_draw(m, n, 1, f, 0)) { clamp_reject_log(m, n, 1, f, 0); seam_begin(m, n, 1, f, 0); glDrawArrays(m, f, n); seam_end(); } }
void gl_experiment(int id) { if (id >= 0 && id < 3) { exp_on[id] ^= 1; log_printf("[in] experimento %d (0=depth-always 1=PARAR-de-desligar-normais-sem-luz 2=texcoords-na-CPU) = %d", id, exp_on[id]); } }
static void d_glEnable(GLenum c) {
  TR("[s] Enable %x", c); if (c==0xb71) cap_b71=1; if (c==0xbe2) cap_be2=1; if (c==0xb44) cap_b44=1; if (c==0xb50) cap_b50=1; if (c==0xde1) cap_de1=1;
  if (c == 0xb71 && exp_on[0]) glDepthFunc(GL_LEQUAL);
  glEnable(c);
}
static void d_glDisable(GLenum c) {
  TR("[s] Disable %x", c); if (c==0xb71) cap_b71=0; if (c==0xbe2) cap_be2=0; if (c==0xb44) cap_b44=0; if (c==0xb50) cap_b50=0; if (c==0xde1) cap_de1=0;
  if (c == 0xb71 && exp_on[0]) { glEnable(0xb71); glDepthFunc(GL_ALWAYS); return; }
  glDisable(c);
}
static void d_glEnableClientState(GLenum c) { if (c==0x8074) arr_vtx=1; if (c==0x8078) arr_tc=1; if (c==0x8076) arr_col=1; if (c==0x8075) arr_nrm=1; glEnableClientState(c); }
static void d_glNormalPointer(GLenum t, GLsizei st, const void *p) { np_t = t; np_st = st; np_p = p; glNormalPointer(t, st, p); }
static void d_glDisableClientState(GLenum c) { if (c==0x8074) arr_vtx=0; if (c==0x8078) arr_tc=0; if (c==0x8076) arr_col=0; if (c==0x8075) arr_nrm=0; glDisableClientState(c); }
static void d_glBindTexture(GLenum t, GLuint id) { TR("[s] BindTexture %u", id); cur_tex = id; glBindTexture(t, v2r(id)); }
static void d_glColor4x(GLfixed r, GLfixed g, GLfixed b, GLfixed a) { cur_col[0]=r; cur_col[1]=g; cur_col[2]=b; cur_col[3]=a; glColor4x(r, g, b, a); }
static void d_glColor4ub(GLubyte r, GLubyte g, GLubyte b, GLubyte a) { cur_col[0]=r*257; cur_col[1]=g*257; cur_col[2]=b*257; cur_col[3]=a*257; glColor4ub(r, g, b, a); }
static void d_glBlendFunc(GLenum a, GLenum b) { TR("[s] BlendFunc %x %x", a, b); bf_s = a; bf_d = b; glBlendFunc(a, b); }
static void d_glCullFace(GLenum m) { TR("[s] CullFace %x", m); glCullFace(m); }
static void d_glTexParameterx(GLenum t, GLenum p, GLfixed v) { TR("[s] TexParam %x %x", p, v); if (tpar_n++ < 120) log_printf("[tp] id=%u %x=%x", cur_tex, p, v); glTexParameterx(t, p, v); }
static void d_glDepthMask(GLboolean f) { TR("[s] DepthMask %d", f); dmask = f; glDepthMask(f); }
static void d_glTexEnvx(GLenum t, GLenum p, GLfixed v) { TR("[s] TexEnvx %x %x %x", t, p, v); glTexEnvx(t, p, v); }
static void d_glVertexPointer(GLint sz, GLenum t, GLsizei st, const void *p) { vp_sz=sz; vp_t=t; vp_st=st; vp_p=p; glVertexPointer(sz, t, st, p); }
static GLint tp_sz; static GLenum tp_t; static GLsizei tp_st; static const void *tp_p;
static void d_glTexCoordPointer(GLint sz, GLenum t, GLsizei st, const void *p) { tp_sz = sz; tp_t = t; tp_st = st; tp_p = p; tp_sz=sz; tp_t=t; tp_st=st; tp_p=p; glTexCoordPointer(sz, t, st, p); }
static void d_glGenTextures(GLsizei n, GLuint *ids) {
  for (GLsizei i = 0; i < n; i++) {
    GLuint v = 1; while (v < TDIM_N && vused[v]) v++;
    GLuint r = 0; glGenTextures(1, &r);
    if (v >= TDIM_N) { ids[i] = r; continue; }
    vused[v] = 1; vmap[v] = r; tdim[v].w = tdim[v].h = 0; ids[i] = v;
  }
  if (gen_n++ < 80) log_printf("[gen] n=%d -> %u (real %u)", n, n > 0 ? ids[0] : 0, n > 0 ? v2r(ids[0]) : 0);
}
volatile int g_fontx_dead; unsigned g_fontx_watch;      /* textura da fonte propria (chines/arabe): avisa o loader se o jogo a apagar */
static void d_glDeleteTextures(GLsizei n, const GLuint *ids) {
  if (gen_n++ < 80) log_printf("[del] n=%d id=%u", n, n > 0 ? ids[0] : 0);
  for (int i = 0; i < n; i++) {
    GLuint v = ids[i], r = v2r(v);
    if (g_fontx_watch && v == g_fontx_watch) continue;     /* a textura da fonte propria sobrevive ao recarregamento de recursos (evita um quadro com o id de outra textura) */
    if (v && v < TDIM_N && vused[v]) { vused[v] = 0; vmap[v] = 0; tdim[v].w = tdim[v].h = 0; }
    if (!r) continue;
    if (dq_n >= DQN) { GLuint o = dq[0].id; glDeleteTextures(1, &o); memmove(dq, dq + 1, (DQN - 1) * sizeof dq[0]); dq_n--; }
    dq[dq_n].id = r; dq[dq_n].fr = cur_frame_n; dq_n++;
  }
}
static void d_glColorPointer(GLint sz, GLenum t, GLsizei st, const void *p) { TR("[p] Color size=%d type=%x stride=%d", sz, t, st); cp_sz = sz; cp_t = t; cp_st = st; cp_p = p; glColorPointer(sz, t, st, p); }
static void d_glMultMatrixx(const GLfixed *m) { TR("[m] MultMatrixx modo=%x m0=%d m5=%d m10=%d m12=%d m13=%d m14=%d", (unsigned)cur_mode, m[0], m[5], m[10], m[12], m[13], m[14]); glMultMatrixx(m); }
static void d_glScalex(GLfixed x, GLfixed y, GLfixed z) { TR("[m] Scalex modo=%x %d %d %d", (unsigned)cur_mode, x, y, z); glScalex(x, y, z); }
static void d_glGetIntegerv(GLenum p, GLint *v) { glGetIntegerv(p, v); if (gi_n++ < 20) log_printf("[gi] GetIntegerv %x -> %d", p, v ? *v : -1); }
typedef struct { const char *n; void *f; } glshim_t;
#define S(x) {"_" #x, (void *)x}
static const glshim_t gtab[] = {
  {"_glBindTexture", (void *)d_glBindTexture}, {"_glBlendFunc", (void *)d_glBlendFunc}, {"_glClear", (void *)d_glClear}, {"_glClearColorx", (void *)s_glClearColorx}, {"_glColor4ub", (void *)d_glColor4ub}, {"_glColor4x", (void *)d_glColor4x}, {"_glColorPointer", (void *)d_glColorPointer},
  {"_glCullFace", (void *)d_glCullFace}, {"_glDeleteTextures", (void *)d_glDeleteTextures}, {"_glDepthMask", (void *)d_glDepthMask}, {"_glDisable", (void *)d_glDisable}, {"_glDisableClientState", (void *)d_glDisableClientState}, {"_glDrawArrays", (void *)d_glDrawArrays},
  {"_glDrawElements", (void *)d_glDrawElements}, {"_glEnable", (void *)d_glEnable}, {"_glEnableClientState", (void *)d_glEnableClientState}, {"_glGenTextures", (void *)d_glGenTextures}, {"_glGetIntegerv", (void *)d_glGetIntegerv},
  S(glHint), S(glLightfv), S(glMaterialfv), {"_glMultMatrixx", (void *)d_glMultMatrixx},
  {"_glNormalPointer", (void *)d_glNormalPointer}, {"_glScalex", (void *)d_glScalex}, S(glShadeModel), {"_glTexCoordPointer", (void *)d_glTexCoordPointer}, {"_glTexEnvx", (void *)d_glTexEnvx},
  {"_glTexParameterx", (void *)d_glTexParameterx}, {"_glVertexPointer", (void *)d_glVertexPointer},
  {"_glViewport", (void *)s_glViewport}, {"_glMatrixMode", (void *)s_glMatrixMode}, {"_glLoadIdentity", (void *)s_glLoadIdentity}, {"_glLoadMatrixx", (void *)s_glLoadMatrixx}, {"_glPixelStorei", (void *)s_glPixelStorei}, {"_glGetError", (void *)s_glGetError}, {"_glTexImage2D", (void *)s_glTexImage2D},
  {"_glBindFramebufferOES", (void *)s_nop3}, {"_glBindRenderbufferOES", (void *)s_nop3},
  {"_glCheckFramebufferStatusOES", (void *)s_fbstatus},
  {"_glDeleteFramebuffersOES", (void *)s_nop_del}, {"_glDeleteRenderbuffersOES", (void *)s_nop_del},
  {"_glFramebufferRenderbufferOES", (void *)s_fbrb},
  {"_glGenFramebuffersOES", (void *)s_genobj}, {"_glGenRenderbuffersOES", (void *)s_genobj},
  {"_glGetRenderbufferParameterivOES", (void *)s_rbparam}, {"_glRenderbufferStorageOES", (void *)s_rbstorage},
  {NULL, NULL}
};

uintptr_t gl_shim_lookup(const char *name) {
  for (const glshim_t *s = gtab; s->n; s++) if (!strcmp(s->n, name)) return (uintptr_t)s->f;
  return 0;
}

#include <stdio.h>
void gl_screenshot(const char *path) {
  const int W = SCR_W, H = SCR_H;
  uint8_t *px = (uint8_t *)malloc(W * H * 4);
  if (!px) return;
  glReadPixels(0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, px);
  FILE *f = fopen(path, "wb");
  if (f) {
    uint32_t sz = 54 + W * H * 3; uint8_t h[54] = {0};
    h[0] = 'B'; h[1] = 'M'; memcpy(h + 2, &sz, 4); h[10] = 54; h[14] = 40;
    memcpy(h + 18, &W, 4); memcpy(h + 22, &H, 4); h[26] = 1; h[28] = 24;
    fwrite(h, 1, 54, f);
    uint8_t *row = (uint8_t *)malloc(W * 3);
    for (int y = 0; y < H; y++) { const uint8_t *r = px + y * W * 4; for (int x = 0; x < W; x++) { row[x*3] = r[x*4+2]; row[x*3+1] = r[x*4+1]; row[x*3+2] = r[x*4]; } fwrite(row, 1, W * 3, f); }
    free(row); fclose(f); log_printf("[in] captura salva: %s", path);
  }
  free(px);
}

void gl_shot_scaled(const char *path, int sc) {
  const int W = SCR_W, H = SCR_H, ow = W / sc, oh = H / sc;
  uint8_t *px = (uint8_t *)malloc(W * H * 4); if (!px) return;
  glReadPixels(0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, px);
  FILE *f = fopen(path, "wb");
  if (f) {
    uint32_t sz = 54 + ow * oh * 3; uint8_t h[54] = {0};
    h[0] = 'B'; h[1] = 'M'; memcpy(h + 2, &sz, 4); h[10] = 54; h[14] = 40; memcpy(h + 18, &ow, 4); memcpy(h + 22, &oh, 4); h[26] = 1; h[28] = 24;
    fwrite(h, 1, 54, f);
    uint8_t *row = (uint8_t *)malloc(ow * 3);
    for (int y = 0; y < oh; y++) { const uint8_t *r = px + (long)(y * sc) * W * 4; for (int x = 0; x < ow; x++) { row[x*3] = r[x*sc*4+2]; row[x*3+1] = r[x*sc*4+1]; row[x*3+2] = r[x*sc*4]; } fwrite(row, 1, ow * 3, f); }
    free(row); fclose(f);
  }
  free(px);
}

/* "filme": miniaturas (240x136) em grade 4x4, uma a cada 10 quadros apos um toque; o arquivo e regravado a cada adicao */
static uint8_t *film; static int film_n, film_id;
void gl_film_start(void) {
  if (!film) film = (uint8_t *)malloc(960 * 544 * 3); if (!film) return;
  memset(film, 0, 960 * 544 * 3); film_n = 0; film_id++;
}
void gl_film_add(void) {
  if (!g_cfg.debug || !film || film_n >= 16) return;
  const int W = SCR_W, H = SCR_H;
  uint8_t *px = (uint8_t *)malloc(W * H * 4); if (!px) return;
  glReadPixels(0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, px);
  int cx = (film_n % 4) * 240, cy = (film_n / 4) * 136;
  for (int y = 0; y < 136; y++) for (int x = 0; x < 240; x++) {
    const uint8_t *q = px + ((long)(H - 1 - y * 4) * W + x * 4) * 4; uint8_t *d = film + ((long)(cy + y) * 960 + cx + x) * 3;
    d[0] = q[2]; d[1] = q[1]; d[2] = q[0];
  }
  free(px); film_n++;
  char path[64]; snprintf(path, sizeof path, "ux0:data/gof/logs/filme_%02d.bmp", film_id % 100);
  FILE *f = fopen(path, "wb"); if (!f) return;
  const int fw = 960, fh = 544; uint32_t sz = 54 + fw * fh * 3; uint8_t h[54] = {0};
  h[0] = 'B'; h[1] = 'M'; memcpy(h + 2, &sz, 4); h[10] = 54; h[14] = 40; memcpy(h + 18, &fw, 4); memcpy(h + 22, &fh, 4); h[26] = 1; h[28] = 24;
  fwrite(h, 1, 54, f);
  for (int y = fh - 1; y >= 0; y--) fwrite(film + (long)y * fw * 3, 1, fw * 3, f);
  fclose(f); log_printf("[in] filme %s quadro %d/16", path, film_n);
}
