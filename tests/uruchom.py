#!/usr/bin/env python3
"""Lomax Plus - testy jednostkowe.  python3 tests/uruchom.py [4:3 | 16:9]   (bez argumentu: wszystkie tryby)
Gra nie jest potrzebna. Linux albo WSL: python3, nasm, gcc-multilib (sudo apt install nasm gcc-multilib)."""
import os, re, subprocess, sys, tempfile, unittest

T = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(T)
TRYBY = {'4:3': 'tryb_43.h', '16:9': 'tryb_169.h'}       # 16:10: dopisac tryb_1610.h
FLAGI = ['-m32', '-O1', '-g', '-w', '-fshort-wchar', '-fno-strict-aliasing', '-D_GNU_SOURCE',
         '-D__cdecl=__attribute__((cdecl))', '-D__stdcall=__attribute__((stdcall))', '-D__fastcall=__attribute__((fastcall))']


class Wynik(unittest.TestResult):
    def _p(self, s, t, d=''):
        print(f'  {s:5} {t.shortDescription() or t}{d}')
    def addSuccess(self, t): self._p('OK', t)
    def addSkip(self, t, r):
        if not r: self.testsRun -= 1; return      # test innego trybu
        super().addSkip(t, r); self._p('POM.', t, f' ({r})')
    def addFailure(self, t, e): super().addFailure(t, e); self._p('BLAD', t, '\n      ' + str(e[1])[:600])
    def addError(self, t, e): super().addError(t, e); self._p('BLAD', t, f'\n      {e[0].__name__}: {e[1]}')


def testuj(tryb):
    print(f'Lomax Plus - testy {tryb}\n\nlatka i patch.py'); sys.stdout.flush()
    sys.path.insert(0, T)
    import test_latka
    test_latka.TRYB = tryb
    w = Wynik(); unittest.defaultTestLoader.loadTestsFromModule(test_latka).run(w)
    zle = len(w.failures) + len(w.errors); pom = len(w.skipped); ok = w.testsRun - zle - pom; znane = 0
    with tempfile.TemporaryDirectory() as d:
        open(os.path.join(d, 'sekcja.bin'), 'wb').write(test_latka.SEKCJA)
        open(os.path.join(d, 'hooki.h'), 'w').write(test_latka.nazwij())
        # ranges.h (zakresy zapisu stanu) robi ten sam fragment kodu co prawdziwy build
        b = open(os.path.join(ROOT, 'tools', 'build.py'), encoding='utf-8').read(); k = "_f.write('};\\n')"
        exec(b[b.index('import json as _json'):b.index(k) + len(k)], {'_SRC': os.path.join(ROOT, 'src') + os.sep, '_d': d + os.sep})
        for n in ('test_mod', 'test_font', 'test_hooki'):
            print(f'\n{n}'); sys.stdout.flush()
            exe = os.path.join(d, n)
            if subprocess.call(['gcc', *FLAGI, *(['-fno-pie', '-no-pie'] if n == 'test_hooki' else []), '-I', d, f'-DTRYB_H="{TRYBY[tryb]}"', f'-DSEKCJA="{d}/sekcja.bin"', '-o', exe, os.path.join(T, n + '.c')]):
                print('  BLAD  kompilacja (potrzebne gcc-multilib)'); zle += 1; continue
            r = subprocess.run([exe], stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, universal_newlines=True)
            m = re.search(r'WYNIK ok=(\d+) bledy=(\d+) znane=(\d+)\n', r.stdout)
            print(r.stdout.replace(m.group(0), '') if m else r.stdout + f'  BLAD  program testu przerwany (kod {r.returncode})', end='' if m else '\n')
            if m: ok += int(m[1]); zle += int(m[2]); znane += int(m[3])
            else: zle += 1
    print(f'\n{tryb}: OK {ok}, bledy {zle}, znane bledy {znane}, pominiete {pom}\n')
    return zle


def main():
    tryby = sys.argv[1:] or list(TRYBY)
    for t in tryby:
        if t not in TRYBY:
            sys.exit(f'Brak wzorcow dla {t}. Dostepne: {", ".join(TRYBY)}')
    sys.exit(1 if sum([testuj(t) for t in tryby]) else 0)


if __name__ == '__main__':
    main()
