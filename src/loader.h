#pragma once
#include <stdint.h>
#define IMG_LO    0x1000u
#define IMG_HI    0x1a8000u
#define LOAD_BASE 0x90000000u
int loader_run(const char *ipa_path);
