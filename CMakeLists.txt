cmake_minimum_required(VERSION 3.14)
if(NOT DEFINED ENV{VITASDK})
  message(FATAL_ERROR "Defina VITASDK")
endif()
set(CMAKE_TOOLCHAIN_FILE "$ENV{VITASDK}/share/vita.toolchain.cmake" CACHE PATH "toolchain")
project(gofvita C)
include("$ENV{VITASDK}/share/vita.cmake" REQUIRED)

set(VITA_APP_NAME "GoF Vita - Fase 0")
set(VITA_TITLEID "GOFVITA00")
set(VITA_VERSION "00.01")

set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -Wl,-q -O2 -g -std=gnu11 -mfloat-abi=softfp")
add_executable(gofvita src/main.c src/log.c src/probe.c src/ipa.c)
target_link_libraries(gofvita
  kubridge_stub
  z
  SceLibKernel_stub SceSysmem_stub SceIofilemgr_stub SceThreadmgr_stub
  SceDisplay_stub SceCtrl_stub SceRtc_stub)

vita_create_self(eboot.bin gofvita UNSAFE)
vita_create_vpk(GoFVita00.vpk ${VITA_TITLEID} eboot.bin
  VERSION ${VITA_VERSION} NAME ${VITA_APP_NAME})
