/* Fase 3b: GL ES 1.1 (ponto fixo) do jogo -> vitaGL.
   Todos os parametros sao inteiros/ponteiros (as variantes *x recebem GLfixed), entao nao ha problema de ABI softfp;
   o trampolim ja alinha a pilha e copia os argumentos de pilha (glTexImage2D tem 9). */
#include <string.h>
#include <vitaGL.h>
#include "gl_shims.h"
#include "log.h"

static void s_glViewport(GLint x, GLint y, GLsizei w, GLsizei h);
#define SCR_W 960
#define SCR_H 544
#define GAME_W 480
#define GAME_H 320
/* 480x320 -> escala 1.7 -> 816x544, centralizado (barras laterais de 72 px) */
#define SC_NUM 17
#define SC_DEN 10
#define OFF_X ((SCR_W - GAME_W * SC_NUM / SC_DEN) / 2)

/* diagnostico: erros GL e parametros das primeiras texturas */
static int gerr_n, tex_n;
static GLenum s_glGetError(void) { GLenum e = glGetError(); if (e && gerr_n++ < 30) log_printf("[glerr] 0x%04x", e); return e; }
static void s_glTexImage2D(GLenum t, GLint lv, GLint ifmt, GLsizei w, GLsizei h, GLint b, GLenum f, GLenum ty, const void *px) {
  if (tex_n++ < 40) log_printf("[tex] #%d target=%x lv=%d ifmt=%x %dx%d fmt=%x type=%x px=%08x", tex_n, t, lv, ifmt, w, h, f, ty, (unsigned)(uintptr_t)px);
  glTexImage2D(t, lv, ifmt, w, h, b, f, ty, px);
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
static void s_glMatrixMode(GLenum m) { cur_mode = m; glMatrixMode(m); }
static void s_glLoadIdentity(void) { if (cur_mode == 0x1701) glLoadMatrixf(ROT[rot_mode]); else glLoadIdentity(); }
static void s_glLoadMatrixx(const GLfixed *m) { if (cur_mode == 0x1701) { glLoadMatrixf(ROT[rot_mode]); glMultMatrixx(m); } else glLoadMatrixx(m); }

/* cursor desenhado por cima do quadro (espaco de tela) */
void gl_draw_cursor(float gx, float gy) {
  float sx = OFF_X + gx * SC_NUM / SC_DEN, sy = gy * SC_NUM / SC_DEN;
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
  s_glViewport(0, 0, GAME_W, GAME_H);
}

static GLint g_vp[4] = {0, 0, GAME_W, GAME_H};
static GLfixed g_cc[4];
static void s_glClearColorx(GLfixed r, GLfixed g, GLfixed b, GLfixed a) { g_cc[0]=r; g_cc[1]=g; g_cc[2]=b; g_cc[3]=a; glClearColorx(r, g, b, a); }
/* limpa a tela inteira (inclusive as bordas fora do viewport do jogo) para evitar piscar entre buffers */
void gl_begin_frame(void) {
  glViewport(0, 0, SCR_W, SCR_H);
  glClearColor(0.f, 0.f, 0.f, 1.f);
  glClear(GL_COLOR_BUFFER_BIT);
  glClearColorx(g_cc[0], g_cc[1], g_cc[2], g_cc[3]);
  s_glViewport(g_vp[0], g_vp[1], g_vp[2], g_vp[3]);
}
static void s_glViewport(GLint x, GLint y, GLsizei w, GLsizei h) {
  g_vp[0]=x; g_vp[1]=y; g_vp[2]=w; g_vp[3]=h;
  glViewport(OFF_X + x * SC_NUM / SC_DEN, y * SC_NUM / SC_DEN, w * SC_NUM / SC_DEN, h * SC_NUM / SC_DEN);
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
static int gl_trace, gtn;
void gl_trace_frame(int on) { gl_trace = on; gtn = 0; }
#define TR(...) do { if (gl_trace && gtn < 260) { gtn++; log_printf(__VA_ARGS__); } } while (0)
static void d_glDrawElements(GLenum m, GLsizei n, GLenum t, const void *i) { TR("[d] DrawElements mode=%x n=%d type=%x", m, n, t); glDrawElements(m, n, t, i); }
static void d_glDrawArrays(GLenum m, GLint f, GLsizei n) { TR("[d] DrawArrays mode=%x first=%d n=%d", m, f, n); glDrawArrays(m, f, n); }
static int exp_on[3];
void gl_experiment(int id) { if (id >= 0 && id < 3) { exp_on[id] ^= 1; log_printf("[in] experimento %d (0=depth-always 1=blend-alfa 2=sem-cull) = %d", id, exp_on[id]); } }
static void d_glEnable(GLenum c) {
  TR("[s] Enable %x", c);
  if (c == 0xb44 && exp_on[2]) return;
  if (c == 0xb71 && exp_on[0]) glDepthFunc(GL_LEQUAL);
  glEnable(c);
}
static void d_glDisable(GLenum c) {
  TR("[s] Disable %x", c);
  if (c == 0xb71 && exp_on[0]) { glEnable(0xb71); glDepthFunc(GL_ALWAYS); return; }
  glDisable(c);
}
static void d_glEnableClientState(GLenum c) { TR("[s] EnableCS %x", c); glEnableClientState(c); }
static void d_glDisableClientState(GLenum c) { TR("[s] DisableCS %x", c); glDisableClientState(c); }
static void d_glBindTexture(GLenum t, GLuint id) { TR("[s] BindTexture %u", id); glBindTexture(t, id); }
static void d_glBlendFunc(GLenum a, GLenum b) { TR("[s] BlendFunc %x %x", a, b); if (exp_on[1] && a == 1 && b == 1) glBlendFunc(GL_SRC_ALPHA, GL_ONE); else glBlendFunc(a, b); }
static void d_glCullFace(GLenum m) { TR("[s] CullFace %x", m); glCullFace(m); }
static void d_glTexParameterx(GLenum t, GLenum p, GLfixed v) { TR("[s] TexParam %x %x", p, v); glTexParameterx(t, p, v); }
static void d_glDepthMask(GLboolean f) { TR("[s] DepthMask %d", f); glDepthMask(f); }
static void d_glTexEnvx(GLenum t, GLenum p, GLfixed v) { TR("[s] TexEnvx %x %x %x", t, p, v); glTexEnvx(t, p, v); }
static void d_glVertexPointer(GLint sz, GLenum t, GLsizei st, const void *p) { TR("[p] Vertex size=%d type=%x stride=%d", sz, t, st); glVertexPointer(sz, t, st, p); }
static void d_glTexCoordPointer(GLint sz, GLenum t, GLsizei st, const void *p) { TR("[p] TexCoord size=%d type=%x stride=%d", sz, t, st); glTexCoordPointer(sz, t, st, p); }
static void d_glColorPointer(GLint sz, GLenum t, GLsizei st, const void *p) { TR("[p] Color size=%d type=%x stride=%d", sz, t, st); glColorPointer(sz, t, st, p); }
static void d_glMultMatrixx(const GLfixed *m) { TR("[m] MultMatrixx mode=%x", (unsigned)cur_mode); glMultMatrixx(m); }
static void d_glGetIntegerv(GLenum p, GLint *v) { glGetIntegerv(p, v); if (gi_n++ < 20) log_printf("[gi] GetIntegerv %x -> %d", p, v ? *v : -1); }
typedef struct { const char *n; void *f; } glshim_t;
#define S(x) {"_" #x, (void *)x}
static const glshim_t gtab[] = {
  {"_glBindTexture", (void *)d_glBindTexture}, {"_glBlendFunc", (void *)d_glBlendFunc}, S(glClear), {"_glClearColorx", (void *)s_glClearColorx}, S(glColor4ub), S(glColor4x), {"_glColorPointer", (void *)d_glColorPointer},
  {"_glCullFace", (void *)d_glCullFace}, S(glDeleteTextures), {"_glDepthMask", (void *)d_glDepthMask}, {"_glDisable", (void *)d_glDisable}, {"_glDisableClientState", (void *)d_glDisableClientState}, {"_glDrawArrays", (void *)d_glDrawArrays},
  {"_glDrawElements", (void *)d_glDrawElements}, {"_glEnable", (void *)d_glEnable}, {"_glEnableClientState", (void *)d_glEnableClientState}, S(glGenTextures), {"_glGetIntegerv", (void *)d_glGetIntegerv},
  S(glHint), S(glLightfv), S(glMaterialfv), {"_glMultMatrixx", (void *)d_glMultMatrixx},
  S(glNormalPointer), S(glScalex), S(glShadeModel), {"_glTexCoordPointer", (void *)d_glTexCoordPointer}, {"_glTexEnvx", (void *)d_glTexEnvx},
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
