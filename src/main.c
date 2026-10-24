/* GoF Vita - Fase 0: diagnostico. Nao roda o jogo ainda.
   Escreve ux0:data/gof/log.txt */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include "log.h"
#include "probe.h"
#include "ipa.h"
#include "loader.h"

int _newlib_heap_size_user = 96 * 1024 * 1024;
unsigned int sceUserMainThreadStackSize = 4 * 1024 * 1024;

#define IPA_PATH "ux0:data/gof/GalaxyOnFire.ipa"

static uint32_t rd32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

int main(void) {
  log_open("ux0:data/gof/log.txt");
  log_printf("GoF Vita fase 0 (build " __DATE__ " " __TIME__ ")");


  log_printf("== IPA ==");
  uint32_t sz = 0;
  uint8_t *bin = ipa_read_entry(IPA_PATH, ".app/GalaxyOnFire", &sz);
  if (bin) {
    log_printf("magic=%08x cputype=%u subtype=%u filetype=%u ncmds=%u", rd32(bin),
               rd32(bin + 4), rd32(bin + 8), rd32(bin + 12), rd32(bin + 16));
    /* esperado: feedface 12 6 2 */
    free(bin);
  }
  log_printf("== loader ==");
  int r = loader_run(IPA_PATH);
  log_printf("loader_run -> %d", r);
  log_printf("== fim ==");
  log_close();
  sceKernelDelayThread(2 * 1000 * 1000);
  sceKernelExitProcess(0);
  return 0;
}
