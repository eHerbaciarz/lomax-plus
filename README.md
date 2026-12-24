# Lomax Plus

Unofficial enhancement patch for **The Adventures of Lomax** (PC, Psygnosis 1996): 16:9 / 16:10 (Steam Deck) widescreen, Polish translation, GPU shaders (CRT, scanlines, sharp) via OpenGL/Vulkan, scaling, save states, gamepad support and an in-game menu.

**Requires the original game.** This repository contains no game files – only the mod's own code, tools and a binary patch that is applied to your own `LOMAX.EXE`.

*Polski opis niżej / Polish description below.*

## Features

- **16:9** (424×240), **16:10** for Steam Deck (384×240) or original **4:3**, switchable at runtime (F3 cycles). 4:3 stays identical to the original game. On first start the ratio is chosen from the screen (1280×800 → 16:10).
- HUD, hint boxes, pause, title and continue screens adjusted for the wide modes.
- **Renderers:** GDI, DirectDraw, OpenGL, Vulkan (VSync in DirectDraw/OpenGL/Vulkan).
- **Filters:** Scanlines, CRT (curvature, beam scanlines, RGB mask), Sharp bilinear (GPU shaders in OpenGL/Vulkan; CPU fallback), Scale2x.
- Window scale 1x–4x, integer scaling, smoothing, borderless fullscreen (F4), FPS counter.
- **In-game menu** styled like the game's dialogs (Start on gamepad / F1 / Enter), in all 5 game languages (PL, FR, DE, IT, ES) – as are the window menu bar and on-screen messages; they follow the game's language setting.
- **Gamepad:** PlayStation-style default layout, remappable buttons, DualShock/DualSense detected automatically.
- **Save states:** 4 slots (F5 / F9) plus autosave on exit.
- **Polish language** with Polish characters added to the game font; wider line spacing in dialogs.
- No-CD; CD music can be replaced by `MUSIC\TRACKnn` files in **FLAC, OGG, MP3 or WAV** (decoded by `LOMAXPLUS_AUDIO.DLL`), with music volume in the in-game menu.
- Diagnostic log `LOMAX_PLUS.LOG` (with crash report).

## Switch / PS Vita port (experimental)

The `port/` folder contains a native port for Nintendo Switch (homebrew), PS Vita and PC (Linux): an x86 interpreter plus a small Windows/DirectX compatibility layer on SDL2. It runs your own `LOMAX.EXE` with Lomax Plus applied in memory – no game code is included. See [port/README.md](port/README.md) (Polish). Builds: GitHub Actions → Artifacts.

## Supported versions

`LOMAX.EXE` dated 1997-04-03 – both known releases:

| MD5 | Release |
|---|---|
| `9a057d3cf9f8deac1949fb6ac477379b` | release with the Polish installer |
| `83a7d4413ce950e9b5e96025bf1313c0` | English release |

Both produce the same `LOMAX_PLUS.EXE` (MD5 `60d4b2b0f51fbf88f2818e3c9320236e`).

## Installation

**Easiest:** run `LomaxPlus-<version>-Setup.exe` (from Releases), point it to the folder with the installed game (`LOMAX.EXE`) and click Install. It creates `LOMAX_PLUS.EXE`, adds the Polish language to `GAME.TXT` (backup `GAME_ORIG.TXT`), a **Lomax Plus** desktop shortcut, Start menu entries and an uninstaller (restores `GAME.TXT`).

Alternatively, with Python:

1. Install [Python 3](https://www.python.org/) (Windows: tick “Add to PATH”).
2. Run `python patch.py "C:\path\to\Lomax"` – or copy this repository into the game folder and double-click `patch.bat`.
3. Start **`LOMAX_PLUS.EXE`**. The original `LOMAX.EXE` is left untouched; `GAME.TXT` gets the Polish language (backup: `GAME_ORIG.TXT`).

Without Python: apply `patch/lomax-plus.ips` with Floating IPS or Lunar IPS to a **copy** of `LOMAX.EXE` and name the result `LOMAX_PLUS.EXE` (works with both versions; the Polish `GAME.TXT` is added only by `patch.py`).

### Music from files (optional)

Put the CD audio tracks into the `MUSIC` folder in the game directory as `TRACK02.FLAC`, `TRACK03.FLAC`, … – FLAC (lossless, best for your own CD rip), OGG, MP3 or WAV; formats can be mixed, FLAC is preferred when several exist. Track 1 of the CD is game data, music starts at track 2. Music volume: in-game menu → Music volume (0–10). Without the files the game uses the CD as before.

## Controls

| Key | Action |
|---|---|
| F1, Enter / Start | in-game menu |
| F3 | 4:3 → 16:9 → 16:10 |
| F4, Alt+Enter | fullscreen (Esc leaves it) |
| F5 / F9 | save / load state |

Default gamepad layout (as on PlayStation): ✕ jump (double tap – spin), ○ shoot, □ action, △ helmet, R1 run, Select – choose ability.

## Building from source

Installer (NSIS 3 + mingw): `sh installer/build_installer.sh 0.6.1` → `build/LomaxPlus-0.6.1-Setup.exe` (uses `patch/lomax-plus.bin` and the small `installer/patcher.c`).


Needs Linux (or WSL) with: Python 3 + `pefile` + `capstone`, `nasm`, `i686-w64-mingw32` (gcc, ld, nm, objcopy), `glslangValidator`.

```
python3 tools/build.py /path/to/original/LOMAX.EXE build/LOMAX_PLUS.EXE
python3 tools/make_patch.py /path/to/original/LOMAX.EXE build/LOMAX_PLUS.EXE   # regenerates patch/
```

- `src/audio/lomaxplus_audio.c` + `third_party/` (dr_flac, dr_mp3, dr_wav, stb_vorbis – public domain / MIT-0) – `LOMAXPLUS_AUDIO.DLL`, built by `installer/build_installer.sh`.
- `src/` – mod code (C, freestanding, linked into a new PE section): `mod.c` (menu, presentation, gamepad, save states), `font.c` (Polish glyphs, dialogs), `gl.c`, `vk.c` (OpenGL/Vulkan), `shader_core.glsl` (shared GPU filters), `cdmusic.c`, `log.c`.
- `tools/lomax_wide.py` – list of 16:9 patch sites (4:3/16:9 values switched at runtime).
- `tools/build.py` – assembles the hooks (nasm) and builds the patched EXE.

## Steam Deck

Add `LOMAX_PLUS.EXE` as a non-Steam game and run it with Proton. Recommended: Graphic → Screen Ratio 16:10, Fullscreen (F4), Render OpenGL or Vulkan with the Sharp or CRT filter. The gamepad works through Steam Input (Xbox layout).

## Known limitations

- A save state can be loaded only on the same level it was saved on (load the level first).
- The Vulkan/OpenGL renderers were tested under Wine (Mesa); please report results on real GPUs with `LOMAX_PLUS.LOG`.

## Credits

Lomax Plus by **Herbaciarz** ([GitHub](https://github.com/eHerbaciarz), [Ko-fi](https://ko-fi.com/eherbaciarz)).
Developed with the help of Claude (Anthropic).
The Adventures of Lomax © 1996 Psygnosis. This is an unofficial fan project, not affiliated with the rights holders.

---

## Po polsku

Nieoficjalny patch do **The Adventures of Lomax** (PC, 1996): obraz 16:9 i 16:10 (Steam Deck), polska wersja językowa, filtry CRT/linie/ostre liczone przez kartę (OpenGL/Vulkan), skalowanie, zapis stanu, obsługa pada i menu w grze. **Wymaga oryginalnej gry** – repozytorium nie zawiera plików gry.

**Instalacja:** najprościej instalatorem `LomaxPlus-<wersja>-Setup.exe` – wskazujesz folder z grą, a on tworzy `LOMAX_PLUS.EXE`, polski `GAME.TXT` i skrót **Lomax Plus** na pulpicie. Albo: zainstaluj Pythona 3, uruchom `python patch.py "C:\ścieżka\do\gry"` (albo skopiuj repozytorium do folderu gry i kliknij `patch.bat`), potem uruchamiaj `LOMAX_PLUS.EXE`. Działa z obiema wersjami `LOMAX.EXE` (wydanie z polskim instalatorem i angielskie). Bez Pythona: `patch/lomax-plus.ips` nałożony programem Floating IPS na kopię `LOMAX.EXE`.

Pełny opis po polsku: [`docs/CZYTAJ.txt`](docs/CZYTAJ.txt) (kodowanie Windows-1250).

## Licencja / License

Lomax Plus jest darmowy do własnego użytku. Rozpowszechnianie, przeróbki i użycie kodu w innych projektach: tylko za zgodą autora. Szczegóły: [LICENSE](LICENSE).

Lomax Plus is free for personal use. Redistribution, modified versions and use of the code in other projects require the author's permission. See [LICENSE](LICENSE).
