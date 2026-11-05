/* Audio: emulacao de OpenAL (efeitos), AudioFile (WAV + MP3 via minimp3) e AudioQueue (musica).
   Um mixer unico (thread) envia tudo para sceAudioOut a 48 kHz estereo.
   Os callbacks das filas de audio rodam na thread principal (audio_pump), pois o codigo do jogo
   nao e thread-safe. A decodificacao de MP3 roda numa thread propria com buffer circular. */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include <unistd.h>
#include <psp2/audioout.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/kernel/processmgr.h>
#define MINIMP3_IMPLEMENTATION
#include "minimp3.h"
#include "log.h"
#include "input.h"
#include "audio.h"

#define OUT_RATE 48000
#define GRAIN 2048
#define MAXBUF 96
#define MAXSRC 96
#define MAXAQ 8
#define RING_FR (1 << 17)

static SceKernelLwMutexWork g_mx_w, g_fx_w;   /* g_mx: AL/AQ; g_fx: arquivos */
#define LOCK(w) sceKernelLockLwMutex(&(w), 1, NULL)
#define UNLOCK(w) sceKernelUnlockLwMutex(&(w), 1)
static char g_tr[64][120]; static unsigned g_trn; static char g_lastwav[48];
#define AT(...) do { snprintf(g_tr[g_trn++ & 63], 120, __VA_ARGS__); } while (0)
void audio_trace_dump(void) {
  log_printf("[audio] ultimos eventos (do mais antigo ao mais novo):");
  for (unsigned i = g_trn > 64 ? g_trn - 64 : 0; i < g_trn; i++) log_printf("   %s", g_tr[i & 63]);
}
static volatile int g_hold; static volatile unsigned g_pump_us; static float g_aqfade = 1.f;
static volatile unsigned g_late, g_gapmax, g_starve, g_clip, g_grains;
static float fbits(uint32_t b) { float f; memcpy(&f, &b, 4); return f; }

/* ================= AudioFile ================= */
typedef struct AFile {
  int used, is_mp3; uint32_t handle;
  uint8_t *data; uint32_t size;        /* MP3 inteiro em memoria (ou WAV bruto, liberado apos conversao) */
  int16_t *pcm; uint32_t pcm_frames;   /* WAV convertido para 16 bits */
  int ch, hz;                          /* ch do PCM entregue ao jogo (1 ou 2) */
  /* MP3 */
  mp3dec_t dec; uint32_t pos;          /* decodificador: so a thread de decodificacao mexe */
  int16_t *ring;                       /* estereo intercalado */
  uint64_t ring_s, ring_e;             /* posicoes virtuais [ring_s, ring_e) */
  uint64_t rd_v, epoch;                /* leitura virtual / base da epoca */
  int64_t eof_v;                       /* posicao virtual do fim da faixa (-1 = ainda nao decodificada) */
  int need_reset, dead;
  FILE *fp; uint32_t avail;                    /* MP3: arquivo carregado aos poucos pela thread de decodificacao */
  uint64_t skew; int logged; unsigned open_us;   /* silencio inserido na partida (nao bloqueia o jogo) */
} AFile;
static AFile g_af[8]; static int g_off; static volatile int g_dec_ok; static uint32_t g_afgen, g_aqgen;

static FILE *open_audio_file(const char *path) {
  FILE *f = fopen(path, "rb");
  if (!f && !strncmp(path, "ux0:data/gof/app/", 17)) { char p2[300]; snprintf(p2, sizeof p2, "app0:%s", path + 17); f = fopen(p2, "rb"); }
  return f;
}
static uint32_t read_full(int fd, uint8_t *dst, uint32_t n) { uint32_t got = 0; while (got < n) { int r = (int)read(fd, dst + got, n - got); if (r <= 0) break; got += (uint32_t)r; } return got; }
static uint32_t le32(const uint8_t *p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24); }
static uint32_t le16(const uint8_t *p) { return p[0] | (p[1] << 8); }

/* WAV -> PCM16 */
static int wav_parse(const uint8_t *d, uint32_t n, int16_t **pcm, uint32_t *frames, int *ch, int *hz) {
  if (n < 12 || memcmp(d, "RIFF", 4) || memcmp(d + 8, "WAVE", 4)) return 0;
  uint32_t p = 12; int tag = 0, bits = 0, c = 0, rate = 0; const uint8_t *dp = NULL; uint32_t dn = 0;
  while (p + 8 <= n) {
    uint32_t cs = le32(d + p + 4);
    if (!memcmp(d + p, "fmt ", 4) && p + 8 + 16 <= n) { tag = le16(d + p + 8); c = le16(d + p + 10); rate = le32(d + p + 12); bits = le16(d + p + 22); }
    else if (!memcmp(d + p, "data", 4)) { dp = d + p + 8; dn = cs; if (p + 8 + dn > n) dn = n - p - 8; break; }
    p += 8 + cs + (cs & 1);
  }
  if (!dp || (tag != 1 && tag != 0xFFFE) || c < 1 || c > 2 || (bits != 8 && bits != 16)) { log_printf("[audio] WAV nao suportado tag=%d ch=%d bits=%d", tag, c, bits); return 0; }
  uint32_t fr = dn / (c * bits / 8);
  int16_t *o = (int16_t *)malloc((size_t)fr * c * 2 + 4);
  if (!o) return 0;
  for (uint32_t i = 0; i < fr * c; i++) o[i] = bits == 16 ? (int16_t)le16(dp + 2 * i) : (int16_t)(((int)dp[i] - 128) << 8);
  *pcm = o; *frames = fr; *ch = c; *hz = rate; return 1;
}

/* decodifica um quadro MP3 (thread de decodificacao). Retorna n de amostras por canal, 0 = fim */
static int mp3_step(AFile *f, int16_t *out /* estereo */) {
  mp3d_sample_t pcm[MINIMP3_MAX_SAMPLES_PER_FRAME]; mp3dec_frame_info_t info;
  for (;;) {
    if (f->pos >= f->avail) return f->avail >= f->size ? 0 : -1;
    int s = mp3dec_decode_frame(&f->dec, f->data + f->pos, (int)(f->avail - f->pos), pcm, &info);
    if (info.frame_bytes <= 0) return 0;
    f->pos += info.frame_bytes;
    if (s <= 0) continue;
    if (info.channels == 1) for (int i = 0; i < s; i++) out[2 * i] = out[2 * i + 1] = pcm[i];
    else memcpy(out, pcm, (size_t)s * 4);
    return s;
  }
}
static uint32_t id3_skip(const uint8_t *d, uint32_t n) {
  if (n > 10 && !memcmp(d, "ID3", 3)) return 10 + ((d[6] << 21) | (d[7] << 14) | (d[8] << 7) | d[9]);
  return 0;
}
static void mp3_rewind(AFile *f) { mp3dec_init(&f->dec); f->pos = id3_skip(f->data, f->avail); }
/* garante dados a frente do ponto de decodificacao (le em blocos pequenos; chamar com g_fx_w travado) */
static void mp3_fill(AFile *f, uint32_t need) {
  while (f->fp && f->avail < f->size && f->avail < need) {
    uint32_t c = f->size - f->avail; if (c > 16384) c = 16384;
    int r = (int)read(fileno(f->fp), f->data + f->avail, c);
    if (r <= 0) { f->size = f->avail; break; }
    f->avail += (uint32_t)r;
  }
  if (f->fp && f->avail >= f->size) { fclose(f->fp); f->fp = NULL; }
}

/* produz um quadro no buffer circular (chamar com g_fx_w travado). Retorna 1 se produziu */
static int produce_one(AFile *f) {
  static int16_t tmp[MINIMP3_MAX_SAMPLES_PER_FRAME];   /* sempre sob g_fx_w */
  if (!(f->used && f->is_mp3 && !f->dead)) return 0;
  if (f->need_reset) { mp3_rewind(f); f->ring_s = f->ring_e = f->rd_v = f->epoch = 0; f->skew = 0; f->eof_v = -1; f->need_reset = 0; }
  if (f->ring_e - f->rd_v + 2304 >= RING_FR) return 0;
  if (f->eof_v >= 0 && (int64_t)f->ring_e > f->eof_v + 30000) return 0;
  mp3_fill(f, f->pos + 49152);
  int s = mp3_step(f, tmp);
  if (s < 0) return 0;                                 /* arquivo ainda carregando */
  if (s == 0) { if (f->eof_v < 0) f->eof_v = (int64_t)f->ring_e; mp3_rewind(f); mp3_fill(f, f->pos + 49152); s = mp3_step(f, tmp); }
  if (s <= 0) { f->dead = 1; log_printf("[audio] MP3 sem dados, desativado"); return 0; }
  for (int k = 0; k < s; k++) { uint64_t v = (f->ring_e + k) & (RING_FR - 1); f->ring[2 * v] = tmp[2 * k]; f->ring[2 * v + 1] = tmp[2 * k + 1]; }
  f->ring_e += s; if (f->ring_e - f->ring_s > RING_FR) f->ring_s = f->ring_e - RING_FR;
  return 1;
}
static int dec_thread(SceSize a, void *b) {
  log_printf("[audio] thread de decodificacao iniciada"); g_dec_ok = 1;
  int first = 1;
  for (;;) {
    int did = 0;
    for (int i = 0; i < 8; i++) {
      LOCK(g_fx_w);
      if (produce_one(&g_af[i])) { did = 1; if (first) { first = 0; log_printf("[audio] thread decodificou o 1o quadro"); } }
      UNLOCK(g_fx_w);
    }
    if (!did) sceKernelDelayThread(4000);
  }
  return 0;
}

/* leitura de pacotes (frames) para o jogo */
static uint32_t af_read(AFile *f, uint64_t start, uint32_t want, uint8_t *dst) {
  if (f->ch == 0) return 0;
  if (!f->is_mp3) {
    if (start >= f->pcm_frames) return 0;
    uint32_t n = f->pcm_frames - (uint32_t)start; if (n > want) n = want;
    memcpy(dst, f->pcm + start * f->ch, (size_t)n * f->ch * 2); return n;
  }
  uint32_t got = 0; int waited = 0;
  while (got < want) {
    LOCK(g_fx_w);
    uint64_t v = f->epoch + start + got - f->skew;
    if (f->eof_v >= 0 && v >= (uint64_t)f->eof_v) {          /* fim da faixa: devolve 0 uma vez; a proxima leitura em 0 continua no trecho ja decodificado */
      if (got == 0) { f->epoch = (uint64_t)f->eof_v; f->eof_v = -1; f->skew = 0; }
      UNLOCK(g_fx_w); break;
    }
    uint64_t lim = f->ring_e; if (f->eof_v >= 0 && (uint64_t)f->eof_v < lim) lim = (uint64_t)f->eof_v;
    if (v >= f->ring_s && v < lim) {
      uint32_t n = (uint32_t)(lim - v); if (n > want - got) n = want - got;
      for (uint32_t k = 0; k < n; k++) { uint64_t r = (v + k) & (RING_FR - 1); ((int16_t *)dst)[2 * (got + k)] = f->ring[2 * r]; ((int16_t *)dst)[2 * (got + k) + 1] = f->ring[2 * r + 1]; }
      got += n; f->rd_v = v + n; waited = 0;
      if (!f->logged) { f->logged = 1; log_printf("[audio] musica pronta apos %u ms (silencio inserido: %u quadros)", (sceKernelGetProcessTimeLow() - f->open_us) / 1000, (unsigned)f->skew); }
      UNLOCK(g_fx_w); continue;
    }
    if (v == f->ring_e && !f->dead && g_dec_ok && f->eof_v < 0) {   /* a thread ainda esta decodificando: nao bloqueia o jogo, entrega silencio */
      if (got > 0) { UNLOCK(g_fx_w); break; }
      uint32_t n = want < 2205 ? want : 2205; memset(dst, 0, (size_t)n * 4); f->skew += n; UNLOCK(g_fx_w); return n;
    }
    if (v == f->ring_e && !f->dead) { /* sem thread: decodifica aqui mesmo */
      static int nsync; int ok = 0; for (int k = 0; k < 40 && produce_one(f); k++) ok = 1;
      if (ok && nsync++ < 3) log_printf("[audio] decodificacao sincrona (thread atrasada)");
      if (ok) { UNLOCK(g_fx_w); continue; }
    }
    int dead = f->dead, seek = (v < f->ring_s || v > f->ring_e);
    if (seek && start + got == 0) f->need_reset = 1;          /* reinicio da faixa */
    UNLOCK(g_fx_w);
    if (dead || (seek && start + got != 0) || ++waited > 800) {
      if (got == 0 && !dead && !seek) { uint32_t n = want < 2048 ? want : 2048; memset(dst, 0, (size_t)n * 4); got = n; log_printf("[audio] timeout de leitura: silencio"); }
      break;
    }
    sceKernelDelayThread(3000);
  }
  return got;
}

/* ---- API AudioFile (assinaturas do jogo) ---- */
static int s_AudioFileOpenURL(uint32_t url, uint32_t perm, uint32_t hint, uint32_t *pfile);
typedef struct { uint32_t magic; char path[256]; } CFU;
#define CFU_MAGIC 0x43465552
static CFU *g_urls[64];

static uint32_t s_CFURLCreate(uint32_t alloc, const char *buf, uint32_t len, uint32_t isdir) {
  CFU *u = (CFU *)calloc(1, sizeof *u); if (!u) return 0;
  u->magic = CFU_MAGIC; if (len > 255) len = 255; memcpy(u->path, buf, len);
  for (int i = 0; i < 64; i++) if (!g_urls[i]) { g_urls[i] = u; break; }
  return (uint32_t)(uintptr_t)u;
}
static uint32_t s_CFRelease(uint32_t o) {
  int hit = 0; for (int i = 0; i < 64; i++) if (g_urls[i] && (uint32_t)(uintptr_t)g_urls[i] == o) hit = 1; AT("CFRelease %08x %s", o, hit ? "url" : "outro");
  for (int i = 0; i < 64; i++) if (g_urls[i] && (uint32_t)(uintptr_t)g_urls[i] == o) { free(g_urls[i]); g_urls[i] = NULL; }
  return 0;
}
static int s_AudioFileOpenURL(uint32_t url, uint32_t perm, uint32_t hint, uint32_t *pfile) {
  CFU *u = NULL; for (int i = 0; i < 64; i++) if (g_urls[i] && (uint32_t)(uintptr_t)g_urls[i] == url) u = g_urls[i];
  if (!u) return 0x7768743f;
  AFile *f = NULL; LOCK(g_fx_w); for (int i = 0; i < 8; i++) if (!g_af[i].used) { f = &g_af[i]; memset(f, 0, sizeof *f); f->used = 1; f->dead = 1; f->handle = ((++g_afgen & 0xffffff) << 8) | (uint32_t)(i + 1); break; } UNLOCK(g_fx_w);
  if (!f) { log_printf("[audio] sem slots de AudioFile"); return 0x7768743f; }
  FILE *fp = open_audio_file(u->path);
  if (!fp) { log_printf("[audio] nao abriu %s", u->path); f->used = 0; return 0x7768743f; }
  int fd = fileno(fp); uint32_t n = (uint32_t)lseek(fd, 0, SEEK_END); lseek(fd, 0, SEEK_SET);
  uint8_t *d = (uint8_t *)malloc(n ? n : 1);
  if (!d) { fclose(fp); f->used = 0; return 0x7768743f; }
  uint32_t first = n < 65536 ? n : 65536; first = read_full(fd, d, first);
  if (first >= 12 && !memcmp(d, "RIFF", 4)) {
    first += read_full(fd, d + first, n - first); fclose(fp);
    if (!wav_parse(d, first, &f->pcm, &f->pcm_frames, &f->ch, &f->hz)) { free(d); f->used = 0; return 0x7768743f; }
    free(d); f->is_mp3 = 0; f->dead = 0;
  } else {
    uint32_t want = id3_skip(d, first) + 32768; if (want > n) want = n;
    if (want > first) first += read_full(fd, d + first, want - first);
    f->data = d; f->size = n; f->avail = first; f->fp = fp; f->is_mp3 = 1; mp3_rewind(f);
    if (first >= n) { fclose(fp); f->fp = NULL; }
    mp3dec_frame_info_t info; mp3d_sample_t pcm[MINIMP3_MAX_SAMPLES_PER_FRAME];
    int s = mp3dec_decode_frame(&f->dec, f->data + f->pos, (int)(f->avail - f->pos), pcm, &info);
    if (s <= 0 || info.hz <= 0) { log_printf("[audio] MP3 invalido %s", u->path); if (f->fp) fclose(f->fp); free(d); f->used = 0; return 0x7768743f; }
    f->hz = info.hz; f->ch = 2; mp3_rewind(f);
    f->ring = (int16_t *)malloc((size_t)RING_FR * 4);
    if (!f->ring) { if (f->fp) fclose(f->fp); free(d); f->used = 0; return 0x7768743f; }
    f->eof_v = -1; f->open_us = sceKernelGetProcessTimeLow(); f->dead = 0;
  }
  { const char *bn = strrchr(u->path, '/'); snprintf(g_lastwav, sizeof g_lastwav, "%s", bn ? bn + 1 : u->path); }
  AT("AFOpen %s h=%08x", g_lastwav, f->handle);
  log_printf("[audio] aberto %s (%s, %d Hz)", u->path, f->is_mp3 ? "mp3" : "wav", f->hz);
  *pfile = f->handle; return 0;
}
static AFile *afp(uint32_t h) { uint32_t i = (h & 0xff) - 1; if (i < 8 && g_af[i].used && g_af[i].handle == h) return &g_af[i]; return NULL; }
static int s_AudioFileClose(uint32_t h) {
  AFile *f = afp(h); AT("AFClose h=%08x %s", h, f ? "ok" : "INVALIDO"); if (!f) return 0;
  LOCK(g_fx_w); f->used = 0; f->dead = 1; if (f->fp) { fclose(f->fp); f->fp = NULL; } UNLOCK(g_fx_w);
  free(f->data); free(f->pcm); free(f->ring); f->data = NULL; f->pcm = NULL; f->ring = NULL; return 0;
}
static int s_AudioFileGetProperty(uint32_t h, uint32_t prop, uint32_t *psz, void *out) {
  AFile *f = afp(h); if (!f) return 0x7768743f;
  if (prop == 0x64666d74) { /* dfmt */
    uint8_t *o = (uint8_t *)out; memset(o, 0, 40); double r = f->hz; memcpy(o, &r, 8);
    uint32_t v[8] = {0x6c70636d, 0xC, (uint32_t)f->ch * 2, 1, (uint32_t)f->ch * 2, (uint32_t)f->ch, 16, 0};
    memcpy(o + 8, v, 32); if (psz) *psz = 40; return 0;
  }
  if (prop == 0x62636e74) { uint64_t b = f->is_mp3 ? (uint64_t)f->size * 11 : (uint64_t)f->pcm_frames * f->ch * 2; memcpy(out, &b, 8); if (psz) *psz = 8; return 0; }
  if (prop == 0x706b7562) { *(uint32_t *)out = f->ch * 2; if (psz) *psz = 4; return 0; }
  return 0x7074793f;
}
static int s_AudioFileGetPropertyInfo(uint32_t h, uint32_t prop, uint32_t *psz, uint32_t *pw) { return 0x7074793f; }
static int s_AudioFileReadBytes(uint32_t h, uint32_t cache, uint32_t lo, uint32_t hi, uint32_t *pnb, void *buf) {
  AFile *f = afp(h); if (!f || f->is_mp3) return 0x7768743f;
  uint64_t st = ((uint64_t)hi << 32) | lo, tot = (uint64_t)f->pcm_frames * f->ch * 2, n = *pnb;
  if (st >= tot) { *pnb = 0; return 0; }
  if (st + n > tot) n = tot - st;
  memcpy(buf, (uint8_t *)f->pcm + st, n); *pnb = (uint32_t)n; return 0;
}
static int s_AudioFileReadPackets(uint32_t h, uint32_t cache, uint32_t *pnb, void *descs, uint32_t lo, uint32_t hi, uint32_t *pnp, void *buf) {
  AFile *f = afp(h); if (!f) { *pnb = 0; *pnp = 0; return 0x7768743f; }
  uint32_t want_ = *pnp; uint32_t n = af_read(f, ((uint64_t)hi << 32) | lo, *pnp, (uint8_t *)buf); (void)want_;
  AT("AFReadPackets start=%u want=%u got=%u", lo, want_, n);
  *pnp = n; *pnb = n * f->ch * 2; return 0;
}

/* ================= OpenAL ================= */
typedef struct { int used; int16_t *d; uint32_t frames; int ch, hz; char name[40]; } ALBuf;
typedef struct { int used; uint32_t buf; int state, loop; double pos; float gain, pitch; } ALSrc;  /* state: 0x1011..0x1014 */
static ALBuf g_ab[MAXBUF]; static ALSrc g_as[MAXSRC]; static float g_lgain = 1.0f;

static void s_alGenBuffers(int n, uint32_t *ids) { AT("alGenBuffers n=%d", n); LOCK(g_mx_w); for (int k = 0; k < n; k++) { ids[k] = 0; for (int i = 1; i < MAXBUF; i++) if (!g_ab[i].used) { memset(&g_ab[i], 0, sizeof g_ab[i]); g_ab[i].used = 1; ids[k] = i; break; } } UNLOCK(g_mx_w); }
static void s_alGenSources(int n, uint32_t *ids) { AT("alGenSources n=%d", n); LOCK(g_mx_w); for (int k = 0; k < n; k++) { ids[k] = 0; for (int i = 1; i < MAXSRC; i++) if (!g_as[i].used) { memset(&g_as[i], 0, sizeof g_as[i]); g_as[i].used = 1; g_as[i].state = 0x1011; g_as[i].gain = 1; g_as[i].pitch = 1; ids[k] = i; break; } } UNLOCK(g_mx_w); }
static void s_alDeleteBuffers(int n, const uint32_t *ids) { AT("alDeleteBuffers n=%d id0=%u", n, n > 0 ? ids[0] : 0); LOCK(g_mx_w); for (int k = 0; k < n; k++) if (ids[k] && ids[k] < MAXBUF) { for (int s = 1; s < MAXSRC; s++) if (g_as[s].used && g_as[s].buf == ids[k]) { g_as[s].buf = 0; g_as[s].state = 0x1014; } free(g_ab[ids[k]].d); memset(&g_ab[ids[k]], 0, sizeof(ALBuf)); } UNLOCK(g_mx_w); }
static void s_alDeleteSources(int n, const uint32_t *ids) { AT("alDeleteSources n=%d id0=%u", n, n > 0 ? ids[0] : 0); LOCK(g_mx_w); for (int k = 0; k < n; k++) if (ids[k] && ids[k] < MAXSRC) memset(&g_as[ids[k]], 0, sizeof(ALSrc)); UNLOCK(g_mx_w); }
static void s_alBufferData(uint32_t id, uint32_t fmt, const void *data, int size, int freq) {
  AT("alBufferData id=%u fmt=%x size=%d freq=%d %s", id, fmt, size, freq, g_lastwav);
  if (!id || id >= MAXBUF || !data || size <= 0) return;
  int ch = (fmt == 0x1102 || fmt == 0x1103) ? 2 : 1, bits = (fmt == 0x1101 || fmt == 0x1103) ? 16 : 8;
  uint32_t fr = size / (ch * bits / 8); int16_t *o = (int16_t *)malloc((size_t)fr * ch * 2 + 4); if (!o) return;
  if (bits == 16) memcpy(o, data, (size_t)fr * ch * 2); else for (uint32_t i = 0; i < fr * ch; i++) o[i] = (int16_t)(((int)((const uint8_t *)data)[i] - 128) << 8);
  LOCK(g_mx_w); free(g_ab[id].d); g_ab[id].d = o; g_ab[id].frames = fr; g_ab[id].ch = ch; g_ab[id].hz = freq > 0 ? freq : 22050; snprintf(g_ab[id].name, sizeof g_ab[id].name, "%s", g_lastwav); UNLOCK(g_mx_w);
}
static void s_alSourcef(uint32_t s, uint32_t p, uint32_t fb) {
  AT("alSourcef src=%u p=%x v=%g", s, p, fbits(fb));
  if (p != 0x100A && p != 0x1003 && p != 0x1024 && p != 0x1020) log_printf("[audio] alSourcef param desconhecido %x", p);
  if (!s || s >= MAXSRC) return; float v = fbits(fb); LOCK(g_mx_w); ALSrc *a = &g_as[s];
  if (p == 0x100A) a->gain = v; else if (p == 0x1003) a->pitch = v > 0 ? v : 1;
  else if (p == 0x1024) { ALBuf *b = &g_ab[a->buf < MAXBUF ? a->buf : 0]; a->pos = b->hz ? (double)v * b->hz : 0; }
  UNLOCK(g_mx_w);
}
static void s_alSourcefv(uint32_t s, uint32_t p, const float *v) { }
static void s_alSourcei(uint32_t s, uint32_t p, int v) {
  AT("alSourcei src=%u p=%x v=%d", s, p, v);
  if (!s || s >= MAXSRC) return; LOCK(g_mx_w); ALSrc *a = &g_as[s];
  if (p == 0x1009) { a->buf = v; a->pos = 0; a->state = 0x1011; } else if (p == 0x1007) a->loop = v;
  UNLOCK(g_mx_w);
}
static void s_alSourcePlay(uint32_t s) { AT("alSourcePlay src=%u buf=%u %s lg=%g", s, s < MAXSRC ? g_as[s].buf : 0, s < MAXSRC && g_as[s].buf < MAXBUF ? g_ab[g_as[s].buf].name : "?", g_lgain); if (!s || s >= MAXSRC) return; LOCK(g_mx_w); ALSrc *a = &g_as[s]; if (a->state == 0x1014) a->pos = 0; a->state = 0x1012; UNLOCK(g_mx_w); }
static void s_alSourceStop(uint32_t s) { AT("alSourceStop src=%u", s); if (!s || s >= MAXSRC) return; LOCK(g_mx_w); g_as[s].state = 0x1014; UNLOCK(g_mx_w); }
static void s_alSourceRewind(uint32_t s) { if (!s || s >= MAXSRC) return; LOCK(g_mx_w); g_as[s].state = 0x1011; g_as[s].pos = 0; UNLOCK(g_mx_w); }
static void s_alSourcePause(uint32_t s) { if (!s || s >= MAXSRC) return; LOCK(g_mx_w); if (g_as[s].state == 0x1012) g_as[s].state = 0x1013; UNLOCK(g_mx_w); }
static void s_alGetSourcei(uint32_t s, uint32_t p, int *v) {
  *v = 0; if (!s || s >= MAXSRC) return; LOCK(g_mx_w);
  if (p == 0x1010) *v = g_as[s].state; else if (p == 0x1009) *v = g_as[s].buf; else if (p == 0x1007) *v = g_as[s].loop;
  UNLOCK(g_mx_w);
}
static void s_alListenerf(uint32_t p, uint32_t fb) { AT("alListenerf p=%x v=%g", p, fbits(fb)); if (p == 0x100A) g_lgain = fbits(fb); }
static uint32_t s_alGetError(void) { return 0; }
static uint32_t s_alcOpenDevice(const char *n) { return 0xA0000100; }
static uint32_t s_alcCreateContext(uint32_t d, const int *a) { return 0xA0000200; }
static uint32_t s_alcMakeContextCurrent(uint32_t c) { return 1; }
static uint32_t s_alcGetCurrentContext(void) { return 0xA0000200; }
static uint32_t s_alcGetContextsDevice(uint32_t c) { return 0xA0000100; }
static uint32_t s_zero(void) { return 0; }

/* ================= AudioQueue ================= */
typedef struct { uint32_t cap; uint32_t data; uint32_t size; uint32_t ud; uint32_t pdcap, pd, pdcnt; } AQBuf; /* layout ARM32 do jogo */
typedef struct {
  int used, running; uint32_t handle, cb, ud; double rate; int ch; float vol;
  AQBuf *pend[16]; int np; AQBuf *done[16]; int nd; AQBuf *cur; double pos; uint32_t curn; int16_t tail[16]; int ntail;
  AQBuf *all[16]; int nall;
} AQ;
static AQ g_aq[MAXAQ];

static uint32_t s_AudioQueueNewOutput(const uint8_t *asbd, uint32_t cb, uint32_t ud, uint32_t rl, uint32_t mode, uint32_t flags, uint32_t *pq) {
  AQ *q = NULL; LOCK(g_mx_w);
  for (int i = 0; i < MAXAQ; i++) if (!g_aq[i].used) { q = &g_aq[i]; memset(q, 0, sizeof *q); q->used = 1; q->handle = ((++g_aqgen & 0xffffff) << 8) | (uint32_t)(i + 1); break; }
  if (q) { memcpy(&q->rate, asbd, 8); q->ch = *(const uint32_t *)(asbd + 0x1c); if (q->ch < 1 || q->ch > 2) q->ch = 2; q->cb = cb; q->ud = ud; q->vol = 1.0f; if (q->rate < 1000) q->rate = 44100; }
  UNLOCK(g_mx_w);
  AT("AQNew rate=%.0f ch=%d cb=%08x ud=%08x", q ? q->rate : 0.0, q ? q->ch : 0, cb, ud);
  if (!q) return -1; *pq = q->handle; log_printf("[audio] fila criada %.0f Hz, %d canais", q->rate, q->ch); return 0;
}
static AQ *aqp(uint32_t h) { uint32_t i = (h & 0xff) - 1; if (i < MAXAQ && g_aq[i].used && g_aq[i].handle == h) return &g_aq[i]; return NULL; }
static uint32_t s_AudioQueueAllocateBuffer(uint32_t h, uint32_t sz, uint32_t *pb) {
  AT("AQAlloc q=%08x size=%u", h, sz);
  AQ *q = aqp(h); if (!q || q->nall >= 16) return -1;
  AQBuf *b = (AQBuf *)calloc(1, sizeof *b); void *d = malloc(sz); if (!b || !d) { free(b); free(d); return -1; }
  b->cap = sz; b->data = (uint32_t)(uintptr_t)d; LOCK(g_mx_w); q->all[q->nall++] = b; UNLOCK(g_mx_w); *pb = (uint32_t)(uintptr_t)b; return 0;
}
static uint32_t s_AudioQueueEnqueueBuffer(uint32_t h, uint32_t b, uint32_t nd, uint32_t d) {
  AT("AQEnqueue q=%08x buf=%08x", h, b);
  AQ *q = aqp(h); if (!q || q->np >= 16) return -1; LOCK(g_mx_w); q->pend[q->np++] = (AQBuf *)(uintptr_t)b; UNLOCK(g_mx_w); return 0;
}
static uint32_t s_AudioQueueStart(uint32_t h, uint32_t t) { AT("AQStart q=%08x", h); AQ *q = aqp(h); if (q) { LOCK(g_mx_w); q->running = 1; UNLOCK(g_mx_w); } return 0; }
static uint32_t s_AudioQueueStop(uint32_t h, uint32_t imm) { AT("AQStop q=%08x", h); AQ *q = aqp(h); if (q) { LOCK(g_mx_w); q->running = 0; q->np = q->nd = 0; q->cur = NULL; q->ntail = 0; q->curn = 0; q->pos = 0; UNLOCK(g_mx_w); } return 0; }
static uint32_t s_AudioQueueDispose(uint32_t h, uint32_t imm) {
  AT("AQDispose q=%08x", h);
  AQ *q = aqp(h); if (!q) return 0; LOCK(g_mx_w); q->running = 0; q->used = 0; UNLOCK(g_mx_w);
  sceKernelDelayThread(2000); /* deixa o mixer terminar o grao atual */
  for (int i = 0; i < q->nall; i++) { free((void *)(uintptr_t)q->all[i]->data); free(q->all[i]); }
  q->nall = 0; return 0;
}
static uint32_t s_AudioQueueSetParameter(uint32_t h, uint32_t p, uint32_t fb) { AQ *q = aqp(h); if (q && p == 1) q->vol = fbits(fb); return 0; }

static void dump_write(void);
void audio_pump(void) {
  static unsigned np; dump_write(); { static unsigned lastp, good; unsigned nw = sceKernelGetProcessTimeLow(); if (lastp) { unsigned dt = nw - lastp; if (dt > 500000u) { g_hold = 1; good = 0; } else if (g_hold) { if (dt < 100000u) { if (++good >= 25) g_hold = 0; } else good = 0; } } lastp = nw; g_pump_us = nw ? nw : 1; }
  if (++np % 600 == 0) {
    int ns = 0; char nm[200]; nm[0] = 0;
    LOCK(g_mx_w);
    for (int s = 1; s < MAXSRC; s++) if (g_as[s].used && g_as[s].state == 0x1012 && g_as[s].buf < MAXBUF) { ns++; if (strlen(nm) < 150) { strcat(nm, g_ab[g_as[s].buf].name); strcat(nm, g_as[s].loop ? "(loop) " : " "); } }
    UNLOCK(g_mx_w);
    log_printf("[audio] 10s: graos=%u atrasados=%u maior_intervalo=%uus fila_vazia=%u clip=%u fontes_tocando=%d: %s", g_grains, g_late, g_gapmax, g_starve, g_clip, ns, nm);
    g_late = g_gapmax = g_starve = g_clip = g_grains = 0;
  }
  for (int guard = 0; guard < 64; guard++) {
    AQBuf *b = NULL; AQ *q = NULL; uint32_t cb = 0, ud = 0, qh = 0;
    LOCK(g_mx_w);
    for (int i = 0; i < MAXAQ; i++) if (g_aq[i].used && g_aq[i].nd > 0) { q = &g_aq[i]; b = q->done[0]; memmove(q->done, q->done + 1, (--q->nd) * sizeof(AQBuf *)); cb = q->cb; ud = q->ud; qh = q->handle; break; }
    UNLOCK(g_mx_w);
    if (!b) break;
    AT("pump -> cb q=%08x buf=%p", qh, (void *)b);
    gcall(cb, ud, qh, (uint32_t)(uintptr_t)b, 0);
  }
}

/* ================= mixer ================= */
static float mixL[GRAIN], mixR[GRAIN];
/* ---- reamostragem: sinc com janela de Blackman, 16 pontos, 256 fases ---- */
#define KT 16
#define KPH 256
static float g_kern[KPH][KT]; static int g_kern_ok;
static void kern_init(void) {
  for (int p = 0; p < KPH; p++) {
    double fr = (double)p / KPH, sum = 0, w[KT];
    for (int t = 0; t < KT; t++) {
      double x = (t - (KT / 2 - 1)) - fr, sx = fabs(x) < 1e-9 ? 1.0 : sin(M_PI * x) / (M_PI * x);
      double win = fabs(x) >= KT / 2 ? 0.0 : 0.42 + 0.5 * cos(M_PI * x / (KT / 2)) + 0.08 * cos(2 * M_PI * x / (KT / 2));
      w[t] = sx * win; sum += w[t];
    }
    for (int t = 0; t < KT; t++) g_kern[p][t] = (float)(w[t] / sum);
  }
  g_kern_ok = 1;
}
typedef struct { const int16_t *d; int ch; int32_t nfr; int loop, clamp; const int16_t *tail; int ntail; const int16_t *next; int32_t nnext; int nch; } RSrc;
static inline void rget(const RSrc *s, int32_t i, float *l, float *r) {
  const int16_t *p = NULL; int ch = s->ch;
  if (i >= 0 && i < s->nfr) p = s->d + (size_t)i * ch;
  else if (s->loop) { i %= s->nfr; if (i < 0) i += s->nfr; p = s->d + (size_t)i * ch; }
  else if (i < 0) { if (s->tail && -i <= s->ntail) { p = s->tail + (size_t)(s->ntail + i) * ch; } }
  else {
    int32_t j = i - s->nfr;
    if (s->next && j < s->nnext) { p = s->next + (size_t)j * s->nch; ch = s->nch; }
    else if (s->clamp) p = s->d + (size_t)(s->nfr - 1) * ch;
  }
  if (!p) { *l = *r = 0; return; }
  *l = p[0]; *r = ch == 2 ? p[1] : p[0];
}
static inline void rsample(const RSrc *s, double pos, float *l, float *r) {
  int32_t i0 = (int32_t)pos; const float *k = g_kern[(int)((pos - i0) * KPH) & (KPH - 1)];
  float al = 0, ar = 0;
  if (i0 >= KT / 2 - 1 && i0 + KT / 2 < s->nfr) {
    const int16_t *p = s->d + (size_t)(i0 - (KT / 2 - 1)) * s->ch;
    if (s->ch == 2) for (int t = 0; t < KT; t++) { al += k[t] * p[2 * t]; ar += k[t] * p[2 * t + 1]; }
    else { for (int t = 0; t < KT; t++) al += k[t] * p[t]; ar = al; }
  } else for (int t = 0; t < KT; t++) { float a, b; rget(s, i0 - (KT / 2 - 1) + t, &a, &b); al += k[t] * a; ar += k[t] * b; }
  *l = al; *r = ar;
}
static void mix_grain(void) {
  if (!g_kern_ok) kern_init();
  memset(mixL, 0, sizeof mixL); memset(mixR, 0, sizeof mixR);
  LOCK(g_mx_w);
  for (int s = 1; s < MAXSRC; s++) {
    ALSrc *a = &g_as[s]; if (!a->used || a->state != 0x1012 || !a->buf || a->buf >= MAXBUF) continue;
    ALBuf *b = &g_ab[a->buf]; if (!b->d || !b->frames) { a->state = 0x1014; continue; }
    double step = (double)b->hz / OUT_RATE * a->pitch; float g = a->gain * g_lgain * (1.0f / 32768);
    RSrc rs = { b->d, b->ch, (int32_t)b->frames, a->loop, 0, NULL, 0, NULL, 0, 0 };
    for (int i = 0; i < GRAIN; i++) {
      if (a->pos >= b->frames) { if (a->loop) a->pos -= b->frames; else { a->state = 0x1014; a->pos = 0; break; } if (a->pos >= b->frames) a->pos = 0; }
      float l, r; rsample(&rs, a->pos, &l, &r);
      mixL[i] += l * g; mixR[i] += r * g; a->pos += step;
    }
  }
  /* o jogo travou (carregamento): a musica silencia e fica em pausa ate o jogo voltar a rodar (como no original) */
  unsigned now_us = sceKernelGetProcessTimeLow();
  int stalled = g_hold || (g_pump_us && (unsigned)(now_us - g_pump_us) > 500000u);
  float ftarget = stalled ? 0.f : 1.f, fstep = 1.f / (0.12f * OUT_RATE);
  for (int k = 0; k < MAXAQ; k++) {
    AQ *q = &g_aq[k]; if (!q->used || !q->running) continue;
    if (stalled && g_aqfade <= 0.f) continue;
    double step = q->rate / OUT_RATE; float g = q->vol * (1.0f / 32768);
    for (int i = 0; i < GRAIN; i++) {
      for (;;) {
        if (!q->cur) { if (!q->np) break; q->cur = q->pend[0]; memmove(q->pend, q->pend + 1, (--q->np) * sizeof(AQBuf *)); q->pos -= (double)q->curn; if (q->pos < 0 || q->pos > 4) q->pos = 0; }
        q->curn = q->cur->size / (q->ch * 2);
        if ((int32_t)q->pos >= (int32_t)q->curn) {
          /* guarda as ultimas amostras para a interpolacao do proximo bloco */
          const int16_t *d = (const int16_t *)(uintptr_t)q->cur->data; int nt = q->curn < 8 ? (int)q->curn : 8;
          memcpy(q->tail, d + (size_t)(q->curn - nt) * q->ch, (size_t)nt * q->ch * 2); q->ntail = nt;
          if (q->nd < 16) q->done[q->nd++] = q->cur; q->cur = NULL; continue;
        }
        break;
      }
      if (!q->cur) { g_starve++; break; }
      RSrc rs = { (const int16_t *)(uintptr_t)q->cur->data, q->ch, (int32_t)q->curn, 0, 1, q->ntail ? q->tail : NULL, q->ntail, NULL, 0, 0 };
      if (q->np) { AQBuf *nb = q->pend[0]; rs.next = (const int16_t *)(uintptr_t)nb->data; rs.nnext = nb->size / (q->ch * 2); rs.nch = q->ch; }
      float l, r; rsample(&rs, q->pos, &l, &r);
      if (g_aqfade < ftarget) { g_aqfade += fstep; if (g_aqfade > ftarget) g_aqfade = ftarget; } else if (g_aqfade > ftarget) { g_aqfade -= fstep; if (g_aqfade < ftarget) g_aqfade = ftarget; }
      mixL[i] += l * g * g_aqfade; mixR[i] += r * g * g_aqfade; q->pos += step;
    }
  }
  UNLOCK(g_mx_w);
}
/* gravacao opcional da mixagem (ux0:data/gof/dumpaudio.txt) para diagnostico */
static int16_t *g_dump; static size_t g_dumpn, g_dumpmax; static volatile int g_dump_ready, g_dump_done;
static void dump_write(void) {
  if (!g_dump_ready || g_dump_done) return;
  g_dump_done = 1;
  FILE *f = fopen("ux0:data/gof/logs/mix.wav", "wb"); if (!f) return;
  uint32_t db = (uint32_t)(g_dumpn * 4), sr = OUT_RATE, br = OUT_RATE * 4, ck = 36 + db; uint16_t pcm = 1, ch = 2, ba = 4, bits = 16; uint32_t fl = 16;
  fwrite("RIFF", 1, 4, f); fwrite(&ck, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f); fwrite(&fl, 4, 1, f); fwrite(&pcm, 2, 1, f); fwrite(&ch, 2, 1, f);
  fwrite(&sr, 4, 1, f); fwrite(&br, 4, 1, f); fwrite(&ba, 2, 1, f); fwrite(&bits, 2, 1, f); fwrite("data", 1, 4, f); fwrite(&db, 4, 1, f);
  fwrite(g_dump, 4, g_dumpn, f); fclose(f);
  log_printf("[audio] mixagem gravada em ux0:data/gof/logs/mix.wav (%u amostras)", (unsigned)g_dumpn);
}
static int mix_thread(SceSize a, void *b) {
  int port = sceAudioOutOpenPort(SCE_AUDIO_OUT_PORT_TYPE_MAIN, GRAIN, OUT_RATE, SCE_AUDIO_OUT_MODE_STEREO);
  log_printf("[audio] porta de saida = %d", port);
  if (port < 0) return 0;
  static int16_t outb[3][GRAIN * 2];      /* varios buffers: o hardware pode ainda estar lendo o anterior */
  int ob = 0;
  unsigned tprev = sceKernelGetProcessTimeLow();
  for (;;) {
    mix_grain();
    int16_t *out = outb[ob]; ob = (ob + 1) % 3;
    for (int i = 0; i < GRAIN; i++) {
      float l = mixL[i], r = mixR[i];
      if (fabsf(l) > 1.f || fabsf(r) > 1.f) g_clip++;
      if (fabsf(l) > 0.75f) l = copysignf(0.75f + 0.25f * tanhf((fabsf(l) - 0.75f) * 4.f), l);
      if (fabsf(r) > 0.75f) r = copysignf(0.75f + 0.25f * tanhf((fabsf(r) - 0.75f) * 4.f), r);
      l *= 32768.f; r *= 32768.f;
      out[2*i] = (int16_t)(l > 32767 ? 32767 : l < -32768 ? -32768 : l); out[2*i+1] = (int16_t)(r > 32767 ? 32767 : r < -32768 ? -32768 : r);
    }
    if (g_dump && g_dumpn < g_dumpmax) {
      int any = 0; if (g_dumpn == 0) { for (int i = 0; i < GRAIN * 2; i += 8) if (out[i]) { any = 1; break; } }
      if (g_dumpn > 0 || any) { memcpy(g_dump + g_dumpn * 2, out, GRAIN * 4); g_dumpn += GRAIN; if (g_dumpn >= g_dumpmax) g_dump_ready = 1; }
    }
    sceAudioOutOutput(port, out);
    { unsigned tn = sceKernelGetProcessTimeLow(), gap = tn - tprev; tprev = tn; g_grains++; if (gap > g_gapmax) g_gapmax = gap; if (gap > (unsigned)(GRAIN * 1000000LL / OUT_RATE) + 8000) g_late++; }
  }
  return 0;
}

void audio_init(void) {
  { FILE *nf = fopen("ux0:data/gof/noaudio.txt", "rb"); if (nf) { fclose(nf); log_printf("[audio] DESLIGADO por noaudio.txt (sem threads de saida)"); g_off = 1; } }
  log_printf("[audio] enderecos: af_read=%p produce_one=%p mix_grain=%p pump=%p bufdata=%p dispose=%p afclose=%p cfrel=%p malloc=%p free=%p memcpy=%p",
             (void *)af_read, (void *)produce_one, (void *)mix_grain, (void *)audio_pump, (void *)s_alBufferData, (void *)s_AudioQueueDispose, (void *)s_AudioFileClose, (void *)s_CFRelease, (void *)malloc, (void *)free, (void *)memcpy);
  sceKernelCreateLwMutex(&g_mx_w, "aud_mx", 0, 0, NULL);
  sceKernelCreateLwMutex(&g_fx_w, "aud_fx", 0, 0, NULL);
  if (g_off) return;
  { FILE *df = fopen("ux0:data/gof/dumpaudio.txt", "rb"); if (df) { fclose(df); g_dumpmax = (size_t)OUT_RATE * 15; g_dump = (int16_t *)malloc(g_dumpmax * 4 + GRAIN * 4); log_printf("[audio] gravando a mixagem (15 s) em mix.wav: %s", g_dump ? "ok" : "sem memoria"); } }
  static const int prios[] = { 0x10000100, 0x10000110, 0x10000140, 0 };
  SceUID t = -1; int r1 = -1, pr_used = 0;
  for (int i = 0; prios[i]; i++) { t = sceKernelCreateThread("aud_mix", mix_thread, prios[i], 0x10000, 0, 0, NULL); if (t >= 0) { r1 = sceKernelStartThread(t, 0, NULL); pr_used = prios[i]; break; } }
  SceUID t2 = -1; int r2 = -1;
  for (int i = 0; prios[i]; i++) { t2 = sceKernelCreateThread("aud_dec", dec_thread, prios[i], 0x20000, 0, 0, NULL); if (t2 >= 0) { r2 = sceKernelStartThread(t2, 0, NULL); break; } }
  log_printf("[audio] threads: mix t=%x r=%x prio=%x ; dec t=%x r=%x", (unsigned)t, (unsigned)r1, (unsigned)pr_used, (unsigned)t2, (unsigned)r2);
  log_printf("[audio] iniciado");
}

typedef struct { const char *n; void *f; } ashim_t;
static const ashim_t atab[] = {
  {"_alGenBuffers", s_alGenBuffers}, {"_alGenSources", s_alGenSources}, {"_alDeleteBuffers", s_alDeleteBuffers}, {"_alDeleteSources", s_alDeleteSources},
  {"_alBufferData", s_alBufferData}, {"_alSourcef", s_alSourcef}, {"_alSourcefv", s_alSourcefv}, {"_alSourcei", s_alSourcei},
  {"_alSourcePlay", s_alSourcePlay}, {"_alSourceStop", s_alSourceStop}, {"_alSourceRewind", s_alSourceRewind}, {"_alSourcePause", s_alSourcePause},
  {"_alGetSourcei", s_alGetSourcei}, {"_alListenerf", s_alListenerf}, {"_alGetError", s_alGetError},
  {"_alcOpenDevice", s_alcOpenDevice}, {"_alcCreateContext", s_alcCreateContext}, {"_alcMakeContextCurrent", s_alcMakeContextCurrent},
  {"_alcGetCurrentContext", s_alcGetCurrentContext}, {"_alcGetContextsDevice", s_alcGetContextsDevice},
  {"_alcDestroyContext", s_zero}, {"_alcCloseDevice", s_zero},
  {"_AudioSessionInitialize", s_zero}, {"_AudioSessionSetActive", s_zero}, {"_AudioSessionSetProperty", s_zero}, {"_AudioQueueSetProperty", s_zero},
  {"_CFURLCreateFromFileSystemRepresentation", s_CFURLCreate}, {"_CFRelease", s_CFRelease},
  {"_AudioFileOpenURL", s_AudioFileOpenURL}, {"_AudioFileClose", s_AudioFileClose}, {"_AudioFileGetProperty", s_AudioFileGetProperty},
  {"_AudioFileGetPropertyInfo", s_AudioFileGetPropertyInfo}, {"_AudioFileReadBytes", s_AudioFileReadBytes}, {"_AudioFileReadPackets", s_AudioFileReadPackets},
  {"_AudioQueueNewOutput", s_AudioQueueNewOutput}, {"_AudioQueueAllocateBuffer", s_AudioQueueAllocateBuffer}, {"_AudioQueueEnqueueBuffer", s_AudioQueueEnqueueBuffer},
  {"_AudioQueueStart", s_AudioQueueStart}, {"_AudioQueueStop", s_AudioQueueStop}, {"_AudioQueueDispose", s_AudioQueueDispose}, {"_AudioQueueSetParameter", s_AudioQueueSetParameter},
  {NULL, NULL}
};
uintptr_t audio_shim_lookup(const char *name) {
  for (const ashim_t *s = atab; s->n; s++) if (!strcmp(s->n, name)) return (uintptr_t)s->f;
  return 0;
}
