cmake_minimum_required(VERSION 3.14)
if(NOT DEFINED ENV{VITASDK})
  message(FATAL_ERROR "Defina VITASDK")
endif()
set(CMAKE_TOOLCHAIN_FILE "$ENV{VITASDK}/share/vita.toolchain.cmake" CACHE PATH "toolchain")
project(gofvita C)
include("$ENV{VITASDK}/share/vita.cmake" REQUIRED)

set(VITA_APP_NAME "GoF Vita - Fase 6c")
set(VITA_TITLEID "GOFVITA00")
set(VITA_VERSION "00.20")

set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -Wl,-q -O2 -g -std=gnu11")
include_directories(/tmp/minimp3)
add_executable(gofvita src/main.c src/log.c src/probe.c src/ipa.c src/loader.c src/shims.c src/rt_shims.c src/stubs.c src/objc_rt.c src/gl_shims.c src/input.c src/audio.c)
target_link_libraries(gofvita
  kubridge_stub
  z
  m
  vitaGL vitashark SceShaccCgExt taihen_stub mathneon
  SceShaccCg_stub SceKernelDmacMgr_stub SceGxm_stub SceDisplay_stub SceCommonDialog_stub SceSysmodule_stub
  SceAppMgr_stub SceCtrl_stub SceAudio_stub SceTouch_stub SceMotion_stub SceLibKernel_stub SceSysmem_stub SceIofilemgr_stub SceKernelModulemgr_stub
  stdc++ m)

vita_create_self(eboot.bin gofvita UNSAFE)
vita_create_vpk(GoFVita00.vpk ${VITA_TITLEID} eboot.bin
  VERSION ${VITA_VERSION} NAME ${VITA_APP_NAME}
  FILE data/rebase_addrs.bin data/rebase_addrs.bin
  FILE data/import_slots.tsv data/import_slots.tsv
  FILE data/extern_relocs.tsv data/extern_relocs.tsv)
