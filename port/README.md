# Lomax Plus – port na Switch, PS Vita, 3DS, Androida i PC (wersja testowa)

Port uruchamia oryginalny **LOMAX.EXE** z Twojej kopii gry razem z **Lomax Plus** (16:9, menu w grze, zapisy stanu, muzyka z plików, polski tekst) na Nintendo Switch (homebrew), PS Vita (HENkaku) i PC (Linux/macOS).

Jak to działa: program zawiera emulator procesora x86 (i386 + x87) i własną, minimalną warstwę Windows (okna, DirectDraw, Direct3D, DirectSound, DirectInput, rejestr, pliki) przeniesioną na SDL2. **W paczce nie ma ani bajtu z gry** – kod gry jest wczytywany z Twojego LOMAX.EXE, a łatka Lomax Plus nakładana w pamięci.

## Instalacja

Skopiuj z płyty / zainstalowanej gry do folderu:

| Platforma | Folder z grą | Program |
|---|---|---|
| Switch | `sdmc:/switch/lomaxplus/` | `lomaxplus.nro` (w tym samym folderze) |
| PS Vita | `ux0:data/lomaxplus/` | zainstaluj `lomaxplus.vpk` (VitaShell) |
| 3DS / New 3DS | `sdmc:/3ds/lomaxplus/` | `lomaxplus.3dsx` (Homebrew Launcher) |
| Android 5+ | `Games/Lomax/` w pamięci telefonu | zainstaluj `app-debug.apk` |
| PC | dowolny | `./lomaxplus /sciezka/do/gry` |

Potrzebne pliki gry: `LOMAX.EXE`, `GAME.TXT`, foldery `WORLDS`, `SFX`, `AMBIENT`, `JINGLES` (i opcjonalnie `DEMOS`). Muzyka (opcjonalnie): `MUSIC/TRACK02.OGG` … (FLAC/OGG/MP3/WAV) – jak w Lomax Plus na PC.

Obsługiwane LOMAX.EXE: obie wersje z 1997-04-03 (polska i angielska). Zamiast LOMAX.EXE może też leżeć gotowy `LOMAX_PLUS.EXE` (>= 0.6.6).

### 3DS

- Zalecany **New 3DS / New 2DS XL** (804 MHz). Na zwykłym 3DS gra może zwalniać.
- Uruchamiaj przez Homebrew Launcher z przejęciem tytułu (przytrzymaj R przy starcie gry), żeby program dostał pełną pamięć (potrzebuje ok. 50 MB).
- Obraz w trybie 16:10 (384×240) na górnym ekranie 400×240, bez skalowania.
- **Ekran** (menu w grze → Grafika → Ekran, tylko na 3DS):
  - **Podwójny** – gra na górnym ekranie, a menu Lomax Plus i okienka z podpowiedziami gry na dolnym (jak w ReClaw). Gdy nic tam nie ma, dolny ekran pokazuje komunikaty Lomax Plus i FPS.
  - **Tylko góra** – dolny ekran jest wyłączany (podświetlenie), menu i okienka na górnym.
  - **Tylko dół** – gra na dolnym ekranie (320×240; najlepiej z proporcjami 4:3), górny wyłączony, bez 3D.
- Dźwięk wymaga zrzutu firmware DSP (`/3ds/dspfirm.cdc`, program DSP1).
- Przyciski wg pozycji jak na PSX: B (dolny) – skok, Start – menu Lomax Plus.
- **3D**: suwak 3D włącza głębię jak w ReClaw – tła chowają się w głąb ekranu, Lomax i przeciwnicy są na powierzchni, pierwszy plan i HUD wychodzą przed ekran. W pauzie (menu Lomax Plus) 3D się wyłącza.

### Android

- Gra leży w publicznym folderze **`Games/Lomax`** (np. `/storage/emulated/0/Games/Lomax`) – można ją tam wgrać dowolnym menedżerem plików albo przez USB.
- Przy pierwszym uruchomieniu aplikacja prosi o dostęp do plików (Android 11+: „Dostęp do wszystkich plików” w ustawieniach; Android 6–10: zwykłe pozwolenie). Folder `Games/Lomax` tworzy sama; jeśli gry w nim nie ma, pokazuje komunikat ze ścieżką.
- Bez zgody na dostęp do plików gra uruchamia się z folderu aplikacji `Android/data/pl.herbaciarz.lomaxplus/files/lomaxplus/`.
- Przyciski na ekranie w układzie PSX: **gałka** po lewej (pływająca – jej środek pojawia się tam, gdzie dotkniesz lewej części ekranu; działa analogowo i w 8 kierunkach), ✕ ○ □ △ po prawej, L, R, Select i Start (na dole, na środku). Po wciśnięciu przycisku na padzie (Bluetooth/USB) znikają; dotknięcie ekranu pokazuje je z powrotem.
- Przycisk „wstecz” otwiera menu Lomax Plus.
- Na ekranach dotykowych Switcha i Vity przyciski pojawiają się po pierwszym dotknięciu.

## Filtry obrazu

Ustawiane jak w Lomax Plus: menu w grze → Grafika → Filtr / Wygładzanie / skala całkowita.

- **PC (Linux), Switch, Vita, Android**: brak, Scanlines, CRT (maska RGB + poświata), Scale2x, Ostre (powiększenie całkowite + wygładzenie reszty), wygładzanie, skala całkowita.
- **3DS** (obraz 1:1 na ekranie 400×240): Scanlines (co druga linia przyciemniona), CRT (linie + zmiękczenie w poziomie), Wygładzanie = rozciągnięcie na całą szerokość 400 px. Tryb 16:9 (424 px) jest zawsze zwężany do 400. Działa też w 3D.

## Sterowanie

Pad w układzie PSX (jak w Lomax Plus): skok – dolny przycisk, Start – menu Lomax Plus (grafika, sterowanie, zapis/wczytanie stanu, język, wyjście). Na PC także klawiatura.

## Budowanie

- PC: `make` (SDL2-dev)
- Switch: `make -f Makefile.switch` (devkitPro: devkitA64, libnx, switch-sdl2)
- Vita: `cmake -S . -B build_vita && cmake --build build_vita` (VitaSDK z SDL2)
- 3DS: `make -f Makefile.3ds` (devkitARM, libctru; bez SDL)
- Android: `git clone -b release-2.30.10 https://github.com/libsdl-org/SDL android/app/jni/SDL`, potem `gradle -p android assembleDebug` (Android SDK + NDK)

Gotowe paczki buduje GitHub Actions (`.github/workflows/port.yml`) – zakładka **Actions** → ostatni przebieg → Artifacts.

## Stan

Działa pod Linuksem: intro, ekran tytułowy, poziomy, menu w grze, autozapis, muzyka, dźwięk. Na Switchu i Vicie jeszcze nie testowane. Gra potrzebuje ok. 5 MIPS emulowanego procesora (Lomax Plus >= 0.6.6 ma natywne wyświetlanie klatek – szybciej).

Biblioteki: SDL2 (zlib), dr_flac/dr_mp3/dr_wav (MIT-0/PD), stb_vorbis (MIT/PD).
