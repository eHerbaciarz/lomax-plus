# Lomax Plus – port na Switch, PS Vita i PC (wersja testowa)

Port uruchamia oryginalny **LOMAX.EXE** z Twojej kopii gry razem z **Lomax Plus** (16:9, menu w grze, zapisy stanu, muzyka z plików, polski tekst) na Nintendo Switch (homebrew), PS Vita (HENkaku) i PC (Linux/macOS).

Jak to działa: program zawiera emulator procesora x86 (i386 + x87) i własną, minimalną warstwę Windows (okna, DirectDraw, Direct3D, DirectSound, DirectInput, rejestr, pliki) przeniesioną na SDL2. **W paczce nie ma ani bajtu z gry** – kod gry jest wczytywany z Twojego LOMAX.EXE, a łatka Lomax Plus nakładana w pamięci.

## Instalacja

Skopiuj z płyty / zainstalowanej gry do folderu:

| Platforma | Folder z grą | Program |
|---|---|---|
| Switch | `sdmc:/switch/lomaxplus/` | `lomaxplus.nro` (w tym samym folderze) |
| PS Vita | `ux0:data/lomaxplus/` | zainstaluj `lomaxplus.vpk` (VitaShell) |
| PC | dowolny | `./lomaxplus /sciezka/do/gry` |

Potrzebne pliki gry: `LOMAX.EXE`, `GAME.TXT`, foldery `WORLDS`, `SFX`, `AMBIENT`, `JINGLES` (i opcjonalnie `DEMOS`). Muzyka (opcjonalnie): `MUSIC/TRACK02.OGG` … (FLAC/OGG/MP3/WAV) – jak w Lomax Plus na PC.

Obsługiwane LOMAX.EXE: obie wersje z 1997-04-03 (polska i angielska). Zamiast LOMAX.EXE może też leżeć gotowy `LOMAX_PLUS.EXE` (>= 0.6.6).

## Sterowanie

Pad w układzie PSX (jak w Lomax Plus): skok – dolny przycisk, Start – menu Lomax Plus (grafika, sterowanie, zapis/wczytanie stanu, język, wyjście). Na PC także klawiatura.

## Budowanie

- PC: `make` (SDL2-dev)
- Switch: `make -f Makefile.switch` (devkitPro: devkitA64, libnx, switch-sdl2)
- Vita: `cmake -S . -B build_vita && cmake --build build_vita` (VitaSDK z SDL2)

Gotowe paczki buduje GitHub Actions (`.github/workflows/port.yml`) – zakładka **Actions** → ostatni przebieg → Artifacts.

## Stan

Działa pod Linuksem: intro, ekran tytułowy, poziomy, menu w grze, autozapis, muzyka, dźwięk. Na Switchu i Vicie jeszcze nie testowane. Gra potrzebuje ok. 5 MIPS emulowanego procesora (Lomax Plus >= 0.6.6 ma natywne wyświetlanie klatek – szybciej).

Biblioteki: SDL2 (zlib), dr_flac/dr_mp3/dr_wav (MIT-0/PD), stb_vorbis (MIT/PD).
