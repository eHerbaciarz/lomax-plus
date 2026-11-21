#!/usr/bin/env python3
"""Lomax Plus - instalator latki (tylko biblioteka standardowa Pythona 3).

Uzycie:  python patch.py [folder gry]
  - sprawdza LOMAX.EXE (obslugiwane dwie wersje z 1997-04-03),
  - tworzy obok LOMAX_PLUS.EXE (oryginal zostaje nietkniety),
  - dodaje jezyk Polski do GAME.TXT (kopia: GAME_ORIG.TXT).
Lomax Plus - Herbaciarz.
"""
import sys, os, hashlib, struct, zlib, shutil

HERE = os.path.dirname(os.path.abspath(__file__))
VERSIONS = {
    '9a057d3cf9f8deac1949fb6ac477379b': 'wydanie z polskim instalatorem',
    '83a7d4413ce950e9b5e96025bf1313c0': 'wydanie angielskie',
}


def fail(msg):
    print('BLAD: ' + msg)
    if os.name == 'nt' and len(sys.argv) <= 1:
        input('Enter - zamknij')
    sys.exit(1)


def apply_lpp(src, lpp):
    if lpp[:4] != b'LPP1':
        fail('uszkodzony plik latki')
    target_md5 = lpp[4:20]
    size, n = struct.unpack('<IB', lpp[20:25])
    known = [lpp[25 + i * 16:41 + i * 16].hex() for i in range(n)]
    if hashlib.md5(src).hexdigest() not in known:
        return None
    body = zlib.decompress(lpp[25 + n * 16:])
    out = bytearray(src[:size]) + bytearray(max(0, size - len(src)))
    p = 0
    while p < len(body):
        off, ln = struct.unpack('<II', body[p:p + 8]); p += 8
        out[off:off + ln] = body[p:p + ln]; p += ln
    if hashlib.md5(out).digest() != target_md5:
        fail('wynik latki nie zgadza sie z oczekiwanym (suma MD5)')
    return bytes(out)


def polish_game_txt(folder):
    path = os.path.join(folder, 'GAME.TXT')
    if not os.path.exists(path):
        print('  GAME.TXT nie znaleziony - pomijam jezyk polski')
        return
    orig = os.path.join(folder, 'GAME_ORIG.TXT')
    if not os.path.exists(orig):
        shutil.copyfile(path, orig)
    data = open(orig, 'rb').read()
    parts = data.split(b'@')
    if len(parts) < 5:
        print('  GAME.TXT ma nietypowy uklad - pomijam jezyk polski')
        return
    pl = open(os.path.join(HERE, 'translation', 'GAME_PL.txt'), 'rb').read()
    open(path, 'wb').write(b'@'.join([pl] + parts[1:]))
    print('  GAME.TXT: pierwszy jezyk (English) zastapiony jezykiem Polskim; kopia: GAME_ORIG.TXT')


def main():
    folder = sys.argv[1] if len(sys.argv) > 1 else os.getcwd()
    exe = os.path.join(folder, 'LOMAX.EXE')
    if not os.path.exists(exe):
        exe2 = os.path.join(HERE, 'LOMAX.EXE')
        if len(sys.argv) <= 1 and os.path.exists(exe2):
            folder, exe = HERE, exe2
        else:
            fail(f'nie znaleziono LOMAX.EXE w "{folder}". Uzycie: python patch.py "C:\\sciezka\\do\\gry"')
    src = open(exe, 'rb').read()
    md5 = hashlib.md5(src).hexdigest()
    print(f'LOMAX.EXE: {md5} - {VERSIONS.get(md5, "NIEZNANA wersja")}')
    if md5 not in VERSIONS:
        fail('ta wersja LOMAX.EXE nie jest obslugiwana (potrzebna wersja z 1997-04-03)')
    out = apply_lpp(src, open(os.path.join(HERE, 'patch', 'lomax-plus.lpp'), 'rb').read())
    if out is None:
        fail('latka nie pasuje do tej wersji')
    dst = os.path.join(folder, 'LOMAX_PLUS.EXE')
    open(dst, 'wb').write(out)
    print(f'  utworzono {dst}')
    dll = os.path.join(HERE, 'patch', 'LOMAXPLUS_AUDIO.DLL')
    if os.path.exists(dll):
        shutil.copyfile(dll, os.path.join(folder, 'LOMAXPLUS_AUDIO.DLL'))
        os.makedirs(os.path.join(folder, 'MUSIC'), exist_ok=True)
        print('  skopiowano LOMAXPLUS_AUDIO.DLL (muzyka FLAC/OGG/MP3/WAV z folderu MUSIC)')
    polish_game_txt(folder)
    print('Gotowe. Uruchamiaj LOMAX_PLUS.EXE (oryginalny LOMAX.EXE zostal bez zmian).')
    print('Muzyka z plikow (opcjonalnie): folder MUSIC\\ z TRACK02.FLAC/.OGG/.MP3/.WAV ... (patrz README).')
    if os.name == 'nt' and len(sys.argv) <= 1:
        input('Enter - zamknij')


if __name__ == '__main__':
    main()
