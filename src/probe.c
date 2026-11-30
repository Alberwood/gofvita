/* Diagnostico da etapa inicial do projeto: o Vita aceita mapear memoria em enderecos baixos (0x1000)? Resultado: so 0x90000000 e 0xA0000000
   funcionam, por isso o binario iOS e carregado em 0x90000000 (LOAD_BASE). Hoje probe_memory() nao e chamada; fica para investigar outro dispositivo. */
#include <stdint.h>
#include <string.h>
#include <psp2/kernel/sysmem.h>
#include <kubridge.h>
#include "log.h"
#include "probe.h"

#define TYPE_USER_RW 0x0C20D060

static void try_at(uint32_t addr, uint32_t size) {
  SceKernelAllocMemBlockKernelOpt opt;
  memset(&opt, 0, sizeof opt);
  opt.size = sizeof opt;
  opt.attr = 0x1;           /* HAS_VBASE */
  opt.field_C = addr;
  SceUID id = kuKernelAllocMemBlock("gofprobe", TYPE_USER_RW, size, &opt);
  if (id < 0) { log_printf("  alloc @%08x size %x -> ERRO 0x%08x", addr, size, id); return; }
  void *base = NULL;
  int r = sceKernelGetMemBlockBase(id, &base);
  log_printf("  alloc @%08x size %x -> OK uid=%x base=%p (getbase=%x)", addr, size, id, base, r);
  if (base) {
    volatile uint32_t *p = (volatile uint32_t *)base;
    p[0] = 0xCAFEBABE; p[(size / 4) - 1] = 0x12345678;
    log_printf("    escrita/leitura: %08x %08x", p[0], p[(size / 4) - 1]);
    int pr = kuKernelMemProtect(base, size, 7); /* R|W|X */
    log_printf("    kuKernelMemProtect(RWX) -> 0x%08x", pr);
  }
  sceKernelFreeMemBlock(id);
}

void probe_memory(void) {
  log_printf("== Teste de alocacao em endereco fixo ==");
  /* imagem do iOS: 0x1000..0x1a8000 */
  static const uint32_t addrs[] = {
    0x00001000, 0x00004000, 0x00010000, 0x00100000, 0x00400000,
    0x01000000, 0x10000000, 0x40000000, 0x60000000, 0x90000000, 0xA0000000 };
  for (unsigned i = 0; i < sizeof addrs / sizeof *addrs; i++)
    try_at(addrs[i], 0x1A8000);
}
