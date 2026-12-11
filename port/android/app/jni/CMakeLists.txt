# Lomax Plus - port na Androida: SDL2 + biblioteka "main" z kodem portu (port/src)
cmake_minimum_required(VERSION 3.6)
project(LOMAXPLUS C)

add_subdirectory(SDL)

set(PORT ${CMAKE_CURRENT_SOURCE_DIR}/../../..)
set(ROOT ${PORT}/..)

# dane wbudowane (latka Lomax Plus + polski GAME.TXT) jako tablice C
function(lp_embed in name out)
  file(READ ${in} hex HEX)
  string(LENGTH "${hex}" n)
  math(EXPR bytes "${n} / 2")
  string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," arr "${hex}")
  file(WRITE ${out} "#include <stdint.h>\nconst uint8_t ${name}[] = {${arr} 0};\nconst uint32_t ${name}_size = ${bytes};\n")
endfunction()
lp_embed(${ROOT}/patch/lomax-plus.bin lp_patch_bin ${CMAKE_CURRENT_BINARY_DIR}/embed_patch.c)
lp_embed(${ROOT}/translation/GAME_PL.txt lp_game_pl ${CMAKE_CURRENT_BINARY_DIR}/embed_pl.c)

file(GLOB SRC ${PORT}/src/*.c)
add_library(main SHARED ${SRC} ${CMAKE_CURRENT_BINARY_DIR}/embed_patch.c ${CMAKE_CURRENT_BINARY_DIR}/embed_pl.c)
target_include_directories(main PRIVATE ${PORT}/src)
target_compile_options(main PRIVATE -O2 -Wall -Wno-unused-function -Wno-misleading-indentation)
target_link_libraries(main SDL2 m log)
