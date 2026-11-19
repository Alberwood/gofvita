#pragma once
#include <stdint.h>
#define IMG_LO    0x1000u
extern uint32_t g_img_hi;      /* fim da imagem: 0x1a8000 (iOS 1.1.5), 0x366000 (1.1.6 armv6) */
#define IMG_HI    g_img_hi
#define IMG_HI_MAX 0x400000u
#define LOAD_BASE 0x90000000u
int loader_run(const char *ipa_path);
