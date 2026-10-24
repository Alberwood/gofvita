/* Stubs de rastreio: cada import sem substituto aponta para um destes.
   Ao ser chamado, loga nome, r0-r2 e o endereco de retorno (no endereco ORIGINAL do binario) e devolve 0. */
#include <stdint.h>
#include <string.h>
#include "stubs.h"
#include "log.h"

static char **names; static uint32_t nnames, delta_; static uint32_t counts[4096], total;

void stubs_set_names(char **n, uint32_t cnt, uint32_t delta) { names = n; nnames = cnt; delta_ = delta; }

static const char *gstr(uint32_t p) { return (p >= 0x90000000u && p < 0x901a8000u) ? (const char *)(uintptr_t)p : "?"; }
static uint32_t objc_total;

uint32_t stub_trace(uint32_t idx, uint32_t *regs) {
  total++;
  if (idx < nnames && !strncmp(names[idx], "_objc_msgSend", 13)) {
    if (objc_total++ < 800) {
      const char *sel = gstr(regs[1]);
      log_printf("[objc] %s sel=%s r0=%08x r2=%08x r3=%08x lr_orig=%08x", names[idx], sel, regs[0], regs[2], regs[3], (regs[4] & ~1u) - delta_);
      if (!strcmp(sel, "initWithCharacters:length:") && regs[3] < 200 && regs[2]) {
        char b[220]; uint16_t *u = (uint16_t *)(uintptr_t)regs[2]; uint32_t i;
        for (i = 0; i < regs[3]; i++) b[i] = u[i] < 128 ? (char)u[i] : '?';
        b[i] = 0; log_printf("        utf16: \"%s\"", b);
      }
    }
    return 0;
  }
  if (idx < nnames && idx < 4096 && counts[idx]++ < 3 && total < 4000)
    log_printf("[imp] %s r0=%08x r1=%08x r2=%08x r3=%08x lr_orig=%08x", names[idx],
               regs[0], regs[1], regs[2], regs[3], (regs[4] & ~1u) - delta_);
  return 0;
}

static void w32(uint8_t *p, uint32_t v) { p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; }

void stubs_build(uint8_t *o, uint32_t idx) {
  memset(o, 0, STUB_SIZE);
  w32(o + 0,  0xe92d400f);   /* push {r0-r3, lr}      */
  w32(o + 4,  0xe1a0100d);   /* mov  r1, sp           */
  w32(o + 8,  0xe59f0010);   /* ldr  r0, [pc, #16]    -> +32 (idx)      */
  w32(o + 12, 0xe59f2010);   /* ldr  r2, [pc, #16]    -> +36 (handler)  */
  w32(o + 16, 0xe12fff32);   /* blx  r2               */
  w32(o + 20, 0xe28dd010);   /* add  sp, sp, #16      */
  w32(o + 24, 0xe49df004);   /* ldr  pc, [sp], #4     */
  w32(o + 28, 0xe1a00000);   /* nop                   */
  w32(o + 32, idx);
  w32(o + 36, (uint32_t)(uintptr_t)stub_trace);
}
