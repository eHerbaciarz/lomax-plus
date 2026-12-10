#!/bin/sh
# Lomax Plus - buduje instalator: build/LomaxPlus-<wersja>-Setup.exe
# wymaga: i686-w64-mingw32-gcc, makensis (NSIS 3); patch/lomax-plus.bin z tools/make_patch.py
set -e
cd "$(dirname "$0")/.."
VERSION=${1:-0.6.6}
mkdir -p build
i686-w64-mingw32-gcc -O2 -s -o build/lomaxplus_patcher.exe installer/patcher.c
i686-w64-mingw32-gcc -O2 -s -shared -o build/LOMAXPLUS_AUDIO.DLL src/audio/lomaxplus_audio.c -Ithird_party -lwinmm -static-libgcc
cp build/LOMAXPLUS_AUDIO.DLL patch/
makensis -V2 -DVERSION="$VERSION" -DROOT=".." installer/installer.nsi
ls -la "build/LomaxPlus-$VERSION-Setup.exe"
