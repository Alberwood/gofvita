/* Stubs de rastreio: cada import sem substituto aponta para um destes.
   Ao ser chamado, loga nome, r0-r2 e o endereco de retorno (no endereco ORIGINAL do binario) e devolve 0. */
#include <stdint.h>
#include <string.h>
#include "stubs.h"
#include "log.h"

static char **names; static uint32_t nnames, delta_; static uint32_t counts[4096], total;

void stubs_set_names(char **n, uint32_t cnt, uint32_t delta) { names = n; nnames = cnt; delta_ = delta; }

static const char *gstr(uint32_t p) { return (p >= 0x90000000u && p < 0x90400000u) ? (const char *)(uintptr_t)p : "?"; }
static uint32_t objc_total;

uint32_t stub_trace(uint32_t idx, uint32_t *regs) {
  total++;
  if (idx < nnames && !strncmp(names[idx], "_objc_msgSend", 13)) {
    if (objc_total++ < 800) {
      const char *sel = gstr(regs[1]);
      log_printf("[objc] %s sel=%s r0=%08x r2=%08x r3=%08x lr_orig=%08x", names[idx], sel, regs[0], regs[2], regs[3], (regs[5] & ~1u) - delta_);
      if (!strcmp(sel, "initWithCharacters:length:") && regs[3] < 200 && regs[2]) {
        char b[220]; uint16_t *u = (uint16_t *)(uintptr_t)regs[2]; uint32_t i;
        for (i = 0; i < regs[3]; i++) b[i] = u[i] < 128 ? (char)u[i] : '?';
        b[i] = 0; log_printf("        utf16: \"%s\"", b);
      }
    }
    return 0;
  }
  if (idx < nnames && idx < 4096 && (counts[idx]++ < 3 || g_ctrace > 0))
    log_printf("[imp] %s r0=%08x r1=%08x r2=%08x r3=%08x lr_orig=%08x", names[idx],
               regs[0], regs[1], regs[2], regs[3], (regs[5] & ~1u) - delta_);
  return 0;
}

static void w32(uint8_t *p, uint32_t v) { p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; }

void stubs_build(uint8_t *o, uint32_t idx) {
  memset(o, 0, STUB_SIZE);
  w32(o + 0,  0xe92d401f);   /* push {r0-r4, lr}      regs[0..3]=r0-r3, regs[4]=r4, regs[5]=lr */
  w32(o + 4,  0xe1a0400d);   /* mov  r4, sp           */
  w32(o + 8,  0xe1a0100d);   /* mov  r1, sp           */
  w32(o + 12, 0xe3cdd007);   /* bic  sp, sp, #7       (alinha a pilha em 8) */
  w32(o + 16, 0xe59f0018);   /* ldr  r0, [pc, #24]    -> +48 (idx)      */
  w32(o + 20, 0xe59f2018);   /* ldr  r2, [pc, #24]    -> +52 (handler)  */
  w32(o + 24, 0xe12fff32);   /* blx  r2               */
  w32(o + 28, 0xe1a0d004);   /* mov  sp, r4           */
  w32(o + 32, 0xe28dd004);   /* add  sp, sp, #4       (descarta r0 salvo; r0 = retorno) */
  w32(o + 36, 0xe8bd001e);   /* pop  {r1-r4}          */
  w32(o + 40, 0xe49df004);   /* ldr  pc, [sp], #4     */
  w32(o + 44, 0xe1a00000);
  w32(o + 48, idx);
  w32(o + 52, (uint32_t)(uintptr_t)stub_trace);
}

volatile int tramp_trace_on = 0;
static int tramp_trace_n = 0;
void tramp_log(const char *name) {
  if (tramp_trace_on && tramp_trace_n < 150) { tramp_trace_n++; log_printf("[gl] %s", name); }
}

volatile const char *g_last_shim; volatile uint32_t g_shim_count;
void tramp_rec(const char *name) { g_last_shim = name; g_shim_count++; }

void tramp_build(uint8_t *o, uintptr_t target, const char *name) {
  int use_rec = 0;
  memset(o, 0, TRAMP_SIZE);
  w32(o + 0,  0xe92d4010);   /* push {r4, lr}         */
  w32(o + 4,  0xe1a0400d);   /* mov  r4, sp           */
  w32(o + 8,  0xe24dd020);   /* sub  sp, sp, #32      */
  w32(o + 12, 0xe3cdd007);   /* bic  sp, sp, #7       */
  if (name[1] == 'g' && name[2] == 'l') {
    w32(o + 16, 0xe92d000f); /* push {r0-r3}          */
    w32(o + 20, 0xe59f0000 | 72);   /* ldr r0, [pc,#72] -> +100 (nome) */
    w32(o + 24, 0xe59fc000 | 72);   /* ldr ip, [pc,#72] -> +104 (tramp_log) */
    w32(o + 28, 0xe12fff3c); /* blx ip                */
    w32(o + 32, 0xe8bd000f); /* pop  {r0-r3}          */
  } else if (name[1] == '_' && name[2] == '_') {
    for (int i = 0; i < 5; i++) w32(o + 16 + 4 * i, 0xe1a00000);
  } else {
    w32(o + 16, 0xe92d000f); w32(o + 20, 0xe59f0000 | 72); w32(o + 24, 0xe59fc000 | 72); w32(o + 28, 0xe12fff3c); w32(o + 32, 0xe8bd000f);
    use_rec = 1;
  }
  for (int i = 0; i < 6; i++) {
    w32(o + 36 + 8 * i, 0xe594c008 + 4 * i);   /* ldr ip, [r4, #8+4i] */
    w32(o + 40 + 8 * i, 0xe58dc000 + 4 * i);   /* str ip, [sp, #4i]   */
  }
  w32(o + 84, 0xe59fc000 | 16);   /* ldr  ip, [pc,#16] -> +108 (alvo) */
  w32(o + 88, 0xe12fff3c);   /* blx  ip               */
  w32(o + 92, 0xe1a0d004);   /* mov  sp, r4           */
  w32(o + 96, 0xe8bd8010);   /* pop  {r4, pc}         */
  w32(o + 100, (uint32_t)(uintptr_t)strdup(name));
  w32(o + 104, (uint32_t)(uintptr_t)(use_rec ? tramp_rec : tramp_log));
  w32(o + 108, (uint32_t)target);
}
