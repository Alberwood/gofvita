/* Tela de abertura: mostra a imagem (960x544 RGBA) assim que o jogo inicia, antes de qualquer carregamento. */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <psp2/display.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/power.h>
#include "splash.h"

static SceUID g_blk = -1;
void power_boost(void) {
  scePowerSetArmClockFrequency(444);
  scePowerSetBusClockFrequency(222);
  scePowerSetGpuClockFrequency(222);
  scePowerSetGpuXbarClockFrequency(166);
}
void splash_show(void) {
  FILE *f = fopen("app0:data/splash.raw", "rb"); if (!f) return;
  const unsigned W = 960, H = 544, bytes = W * H * 4;
  g_blk = sceKernelAllocMemBlock("splash", SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW, 0x200000, NULL);
  void *base = NULL;
  if (g_blk < 0 || sceKernelGetMemBlockBase(g_blk, &base) < 0 || !base) { fclose(f); g_blk = -1; return; }
  int fd = fileno(f); unsigned got = 0; while (got < bytes) { int r = (int)read(fd, (char *)base + got, bytes - got); if (r <= 0) break; got += (unsigned)r; }
  fclose(f);
  if (got < bytes) memset((char *)base + got, 0, bytes - got);
  SceDisplayFrameBuf fb; memset(&fb, 0, sizeof fb);
  fb.size = sizeof fb; fb.base = base; fb.pitch = W; fb.pixelformat = SCE_DISPLAY_PIXELFORMAT_A8B8G8R8; fb.width = W; fb.height = H;
  sceDisplaySetFrameBuf(&fb, SCE_DISPLAY_SETBUF_NEXTFRAME);
}
void splash_hide(void) {
  if (g_blk >= 0) { sceKernelFreeMemBlock(g_blk); g_blk = -1; }
}
