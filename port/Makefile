# Lomax Plus port - build na PC (Linux/macOS/MinGW) z SDL2
CC ?= gcc
CFLAGS ?= -O2 -g
CFLAGS += -Wall -Wno-unused-function -Wno-misleading-indentation $(shell sdl2-config --cflags)
LDLIBS += $(shell sdl2-config --libs) -lm
SRC = src/cpu.c src/fpu.c src/win32.c src/kernel32.c src/user32.c src/gdi32.c src/ddraw.c src/d3d.c src/raster.c src/misc.c src/music.c src/port_plus.c src/touch.c src/host_sdl.c
OBJ = $(SRC:src/%.c=build/%.o) build/embed.o

lomaxplus: $(OBJ)
	$(CC) -o $@ $(OBJ) $(LDLIBS)
build/%.o: src/%.c src/cpu.h src/win32.h src/host.h src/ddraw.h | build
	$(CC) $(CFLAGS) -c -o $@ $<
build/embed.o: src/embed.S ../patch/lomax-plus.bin ../translation/GAME_PL.txt | build
	$(CC) -c -I.. -o $@ $<
build:
	mkdir -p build
clean:
	rm -rf build lomaxplus
.PHONY: clean
