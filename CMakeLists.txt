cmake_minimum_required(VERSION 3.14)
if(NOT DEFINED ENV{VITASDK})
  message(FATAL_ERROR "Defina VITASDK")
endif()
set(CMAKE_TOOLCHAIN_FILE "$ENV{VITASDK}/share/vita.toolchain.cmake" CACHE PATH "toolchain")
project(gofvita C)
include("$ENV{VITASDK}/share/vita.cmake" REQUIRED)

set(VITA_APP_NAME "Galaxy on Fire")
set(VITA_TITLEID "GOFVITA00")
set(VITA_VERSION "00.100")

set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -Wl,-q -O2 -g -std=gnu11")
include_directories(/tmp/minimp3)
# vita-elf-create precisa de ~3,7 KB livres depois do segmento 0 ("Cannot allocate ... for SCE data at end of segment 0"): o espaco depende do tamanho
# do texto/rodata, entao o fluxo de build tenta alguns valores de enchimento (-DGOF_PAD=...) ate o link passar.
set(GOF_PAD 0 CACHE STRING "bytes de enchimento no rodata")
file(WRITE "${CMAKE_BINARY_DIR}/gof_pad.c" "const unsigned char gof_pad[${GOF_PAD} + 1] __attribute__((used)) = { 1 };\n")
add_executable(gofvita "${CMAKE_BINARY_DIR}/gof_pad.c" src/main.c src/log.c src/probe.c src/ipa.c src/loader.c src/shims.c src/rt_shims.c src/stubs.c src/objc_rt.c src/gl_shims.c src/input.c src/audio.c src/splash.c src/config.c src/config_ui.c src/fontmod.c src/arabic.c)
target_link_libraries(gofvita
  kubridge_stub
  z
  m
  vitaGL vitashark SceShaccCgExt taihen_stub mathneon
  SceShaccCg_stub SceKernelDmacMgr_stub SceGxm_stub SceDisplay_stub SceCommonDialog_stub SceSysmodule_stub
  SceAppMgr_stub SceCtrl_stub SceAudio_stub ScePower_stub SceRtc_stub SceTouch_stub SceMotion_stub SceLibKernel_stub SceSysmem_stub SceIofilemgr_stub SceKernelModulemgr_stub
  stdc++ m)
target_compile_definitions(gofvita PRIVATE GOF_VERSION="${VITA_VERSION}")

vita_create_self(eboot.bin gofvita UNSAFE)
vita_create_vpk(GoFVita00.vpk ${VITA_TITLEID} eboot.bin
  VERSION ${VITA_VERSION} NAME ${VITA_APP_NAME}
  FILE data/rebase_addrs.bin data/rebase_addrs.bin
  FILE data/import_slots.tsv data/import_slots.tsv
  FILE data/extern_relocs.tsv data/extern_relocs.tsv
  FILE data/tail116_pt.lang data/tail116_pt.lang
  FILE data/tail116_pl.lang data/tail116_pl.lang
  FILE data/tail116_pt-pt.lang data/tail116_pt-pt.lang
  FILE data/tail116_ru.lang data/tail116_ru.lang
  FILE data/tail116_ar.lang data/tail116_ar.lang
  FILE data/tail116_zh-cn.lang data/tail116_zh-cn.lang
  FILE data/tail116_zh-tw.lang data/tail116_zh-tw.lang
  FILE data/ios116/rebase_addrs.bin data/ios116/rebase_addrs.bin
  FILE data/ios116/import_slots.tsv data/ios116/import_slots.tsv
  FILE data/ios116/extern_relocs.tsv data/ios116/extern_relocs.tsv
  FILE data/splash.raw data/splash.raw
  FILE data/pt.lang data/pt.lang
  FILE data/pl.lang data/pl.lang
  FILE data/pt-pt.lang data/pt-pt.lang
  FILE data/ru.lang data/ru.lang
  FILE data/glyphs_ru.bin data/glyphs_ru.bin
  FILE data/glyphs_pl.bin data/glyphs_pl.bin
  FILE data/glyphs_plx.bin data/glyphs_plx.bin
  FILE data/ar.lang data/ar.lang
  FILE data/zh-cn.lang data/zh-cn.lang
  FILE data/zh-tw.lang data/zh-tw.lang
  FILE data/glyphs_ar.bin data/glyphs_ar.bin
  FILE data/glyphs_zhs.bin data/glyphs_zhs.bin
  FILE data/glyphs_zht.bin data/glyphs_zht.bin
  FILE sce_sys/icon0.png sce_sys/icon0.png
  FILE sce_sys/pic0.png sce_sys/pic0.png
  FILE sce_sys/livearea/contents/template.xml sce_sys/livearea/contents/template.xml
  FILE sce_sys/livearea/contents/bg0.png sce_sys/livearea/contents/bg0.png
  FILE sce_sys/livearea/contents/startup.png sce_sys/livearea/contents/startup.png
  FILE sce_sys/livearea/contents/conf_pt.png sce_sys/livearea/contents/conf_pt.png
  FILE sce_sys/livearea/contents/conf_en.png sce_sys/livearea/contents/conf_en.png
  FILE sce_sys/livearea/contents/conf_de.png sce_sys/livearea/contents/conf_de.png
  FILE sce_sys/livearea/contents/conf_es.png sce_sys/livearea/contents/conf_es.png
  FILE sce_sys/livearea/contents/conf_fr.png sce_sys/livearea/contents/conf_fr.png
  FILE sce_sys/livearea/contents/conf_it.png sce_sys/livearea/contents/conf_it.png
  FILE sce_sys/livearea/contents/conf_pl.png sce_sys/livearea/contents/conf_pl.png
  FILE sce_sys/livearea/contents/conf_ru.png sce_sys/livearea/contents/conf_ru.png
  FILE sce_sys/livearea/contents/conf_zh.png sce_sys/livearea/contents/conf_zh.png
  FILE sce_sys/livearea/contents/conf_ch.png sce_sys/livearea/contents/conf_ch.png)
