# Lomax Plus port - PS Vita (VitaSDK + SDL2)
# cmake -S port -B port/build_vita && cmake --build port/build_vita  ->  lomaxplus.vpk
cmake_minimum_required(VERSION 3.16)
if(NOT DEFINED CMAKE_TOOLCHAIN_FILE)
  if(DEFINED ENV{VITASDK})
    set(CMAKE_TOOLCHAIN_FILE "$ENV{VITASDK}/share/vita.toolchain.cmake" CACHE PATH "toolchain file")
  else()
    message(FATAL_ERROR "Ustaw VITASDK")
  endif()
endif()
project(lomaxplus C ASM)
include("$ENV{VITASDK}/share/vita.cmake" REQUIRED)

set(VITA_APP_NAME "Lomax Plus")
set(VITA_TITLEID  "LOMX00001")
set(VITA_VERSION  "00.70")
set(VITA_MKSFOEX_FLAGS "${VITA_MKSFOEX_FLAGS} -d ATTRIBUTE2=12")   # wiecej pamieci

set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -O3 -mcpu=cortex-a9 -mfpu=neon -Wall -Wno-unused-function -Wno-misleading-indentation")
set(CMAKE_ASM_FLAGS "${CMAKE_ASM_FLAGS} -I${CMAKE_CURRENT_SOURCE_DIR}/..")

file(GLOB SRC src/*.c)
add_executable(lomaxplus ${SRC} src/embed.S)
target_include_directories(lomaxplus PRIVATE src $ENV{VITASDK}/arm-vita-eabi/include/SDL2)
target_link_libraries(lomaxplus
  SDL2
  SceDisplay_stub SceCtrl_stub SceAudio_stub SceAudioIn_stub SceSysmodule_stub SceGxm_stub
  SceCommonDialog_stub SceAppMgr_stub SceAppUtil_stub SceTouch_stub SceHid_stub SceMotion_stub
  ScePower_stub SceIme_stub SceLibKernel_stub SceKernelDmacMgr_stub
  m pthread)

vita_create_self(eboot.bin lomaxplus UNSAFE)
vita_create_vpk(lomaxplus.vpk ${VITA_TITLEID} eboot.bin
  VERSION ${VITA_VERSION}
  NAME ${VITA_APP_NAME}
  FILE ${CMAKE_CURRENT_SOURCE_DIR}/sce_sys/icon0.png sce_sys/icon0.png
  FILE ${CMAKE_CURRENT_SOURCE_DIR}/sce_sys/pic0.png sce_sys/pic0.png
  FILE ${CMAKE_CURRENT_SOURCE_DIR}/sce_sys/livearea/contents/bg.png sce_sys/livearea/contents/bg.png
  FILE ${CMAKE_CURRENT_SOURCE_DIR}/sce_sys/livearea/contents/startup.png sce_sys/livearea/contents/startup.png
  FILE ${CMAKE_CURRENT_SOURCE_DIR}/sce_sys/livearea/contents/template.xml sce_sys/livearea/contents/template.xml
)
