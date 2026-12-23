"""Latka i patch.py: czy to, co trafia do gracza, zostawia tryb 4:3 taki jak w oryginalnej grze.
Prawdziwy LOMAX.EXE jest opcjonalny: LOMAX_EXE=/sciezka/LOMAX.EXE python3 tests/uruchom.py"""
import contextlib, hashlib, io, os, struct, sys, tempfile, types, unittest, zlib

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path[:0] = [ROOT, os.path.join(ROOT, 'tools')]
try:
    import pefile  # noqa: F401
except ImportError:
    sys.modules['pefile'] = types.ModuleType('pefile')   # build_patch_list go nie uzywa
import lomax_wide, patch                                 # noqa: E402

TRYB = '4:3'                       # ustawia uruchom.py
RAW = 0x20000                      # rozmiar sekcji .lwide w pliku
czytaj = lambda *p: open(os.path.join(ROOT, *p), 'rb').read()


def rekordy():
    b = czytaj('patch', 'lomax-plus.bin')
    magic, _, size, n = struct.unpack_from('<4I', b)
    assert magic == 0x3142504c
    p, r = 16 + 4 * n, []
    while p < len(b):
        o, l = struct.unpack_from('<II', b, p)
        r.append((o, b[p + 8:p + 8 + l])); p += 8 + l
    return size, r


SIZE, REK = rekordy()
SEKCJA = REK[-1][1]


def plik(va):                      # adres w pamieci -> miejsce w LOMAX.EXE (.text / .data)
    rva = va - 0x400000
    return rva - (0xc00 if rva < 0x61000 else 0x1600)


def tabela():
    p, t = 0x1000, []
    while struct.unpack_from('<I', SEKCJA, p)[0]:
        va, n = struct.unpack_from('<II', SEKCJA, p); p += 8
        t.append((va, *(SEKCJA[p + i * n:p + (i + 1) * n] for i in range(3)))); p = (p + 3 * n + 3) & ~3
    return t


TAB = tabela()
# jedyne miejsca w kodzie/danych gry, ktore wolno zmienic na stale: adres -> (dlugosc, co)
HOOKI = {0x403208: (5, 'start'), 0x4032fb: (5, 'menu'), 0x40350a: (1, 'bez plyty'), 0x40452a: (5, 'pauza w tle'), 0x40458c: (5, 'autozapis'),
         0x40461f: (5, 'pauza w tle'), 0x404629: (5, 'klawisze'), 0x404703: (9, 'Alt+Enter'), 0x4048e5: (8, 'menu WM_COMMAND'), 0x404919: (11, 'pauza'),
         0x404a22: (5, 'napis PAUZA'), 0x404c33: (4, 'lista rysowania'), 0x404c38: (4, 'lista rysowania'), 0x4059c0: (8, 'klatka'), 0x405a59: (8, 'klatka w oknie'),
         0x406a4d: (14, 'klawiatura'), 0x406a88: (5, 'pad'), 0x4079a4: (1, 'glebia kolorow'),
         0x40c5be: (5, 'obiekty'), 0x40e418: (6, 'Properties'), 0x4113a5: (5, 'gracz'), 0x41c43f: (7, 'Copyright'), 0x41ec10: (5, 'okienko'),
         0x41f030: (5, 'tekst'), 0x42b825: (8, 'paralaksa'), 0x433df0: (5, 'podpowiedz'), 0x4668f4: (8, 'POLSKI')}

# oryginalne bajty miedzy bliskimi hookami, ktore latka zapisuje razem z nimi (bez zmiany wartosci)
PRZERWY = {0x404624: 'e92a030000', 0x404c37: 'a3', 0x4085a4: 'a3'}


def nazwij():                      # hooki.h dla test_hooki.c
    img = bytearray(0x7b600)
    for o, b in REK[:-1]:
        img[o:o + len(b)] = b
    cel = lambda va: (va + 5 + struct.unpack_from('<i', img, plik(va) + 1)[0]) & 0xffffffff
    return ''.join(f'#define H_{n} {cel(va):#x}\n' for n, va in (('PARALAKSA', 0x42b825), ('COPYRIGHT', 0x41c43f), ('OBIEKTY', 0x40c5be), ('GRACZ', 0x4113a5)))


def nakladka(src):
    out = bytearray(src[:SIZE]) + bytearray(max(0, SIZE - len(src)))
    for o, b in REK:
        out[o:o + len(b)] = b
    return bytes(out)


def sztuczny_exe():                # plik wielkosci gry: szum + oryginalne wartosci w miejscach z tabeli
    out = bytearray(hashlib.shake_128(b'lomax').digest(0x7b600))
    for va, a, _, _ in TAB:
        out[plik(va):plik(va) + len(a)] = a
    for va, b in PRZERWY.items():
        out[plik(va):plik(va) + len(b) // 2] = bytes.fromhex(b)
    return bytes(out)


class Latka43(unittest.TestCase):
    def rowne_w_43(self, src, plus):
        """poza hookami i naglowkiem LOMAX_PLUS.EXE na dysku == oryginal, a kazde miejsce z tabeli ma wartosc 4:3"""
        for va, a, _, _ in TAB:
            self.assertEqual(src[plik(va):plik(va) + len(a)], a, f'{va:#x}: wartosc 4:3 w tabeli inna niz w grze')
            self.assertEqual(plus[plik(va):plik(va) + len(a)], a, f'{va:#x}: latka zmienia wartosc 4:3 na stale')
        wolno = set(range(0x400)) | set(range(0x6ad20, 0x6ad28))          # naglowek PE, wpis zasobu menu
        for va, (n, _) in HOOKI.items():
            wolno |= set(range(plik(va), plik(va) + n))
        self.assertEqual([hex(i) for i in range(len(src)) if src[i] != plus[i] and i not in wolno], [])

    def test_tabela_43_to_oryginal(self):
        """tabela: kolumna 4:3 = oryginalne wartosci gry"""
        imm, raw = lomax_wide.build_patch_list(424)
        raw = [r for r in raw if r[0] != 0x461ce0]
        self.assertEqual(len(TAB), len(imm) + len(raw))
        for (va, a, _, _), (wva, old, *_ ) in zip(TAB, imm):
            self.assertTrue(wva < va < wva + 10, hex(va))
            self.assertEqual(int.from_bytes(a, 'little'), old & (1 << 8 * len(a)) - 1, hex(va))
        for (va, a, _, _), (wva, old, *_ ) in zip(TAB[len(imm):], raw):
            self.assertEqual((va, a), (wva, old))

    def test_tabela_bez_powtorzen(self):
        """tabela: miejsca nie nachodza na siebie ani na hooki"""
        zajete = {}
        for va, a, b, c in TAB:
            self.assertTrue(len(a) == len(b) == len(c) and a != b and a != c, hex(va))
            for i in range(va, va + len(a)):
                self.assertNotIn(i, zajete, hex(va)); zajete[i] = va
        for va, (n, co) in HOOKI.items():
            self.assertFalse(set(range(va, va + n)) & set(zajete), co)

    def test_hud_43(self):
        """HUD, tytul i napisy: oryginalne pozycje 4:3"""
        w = {va: int.from_bytes(a, 'little') for va, a, _, _ in TAB}
        ma = lambda ins: next(w[v] for v in range(ins + 1, ins + 10) if v in w)
        for ins, x in {0x42a3ec: 138, 0x42a414: 133, 0x42a466: 184, 0x42a48e: 179, 0x42a568: 160, 0x42a59e: 160, 0x42a5e8: 130, 0x42a615: 190,
                       0x42a4ce: 285, 0x42a503: 278, 0x42a647: 295, 0x4279c8: 160, 0x41d226: 156, 0x41d2a1: 58, 0x41cb22: 160, 0x4120fc: 160}.items():
            self.assertEqual(ma(ins), x, hex(ins))

    def test_na_dysku_43(self):
        """latka na dysku zmienia tylko hooki, gra zostaje 4:3"""
        s = sztuczny_exe(); self.rowne_w_43(s, nakladka(s))

    def test_prawdziwy_exe(self):
        """prawdziwy LOMAX.EXE: suma MD5 wyniku i zgodnosc 4:3"""
        p = os.environ.get('LOMAX_EXE')
        if not p:
            self.skipTest('ustaw LOMAX_EXE=...')
        s = open(p, 'rb').read(); plus = patch.apply_lpp(s, czytaj('patch', 'lomax-plus.lpp'))
        self.assertIsNotNone(plus, 'nieobslugiwana wersja'); self.assertEqual(plus, nakladka(s)); self.rowne_w_43(s, plus)

    def test_obie_wersje(self):
        """latka zapisuje bajt, ktorym roznia sie obie wersje gry"""
        self.assertEqual([b for o, b in REK if o == plik(0x4079a4)], [b'\xeb'])

    def test_trzy_formaty(self):
        """.bin, .ips i .lpp daja to samo"""
        s = sztuczny_exe(); wzor = nakladka(s)
        ips, p, out = czytaj('patch', 'lomax-plus.ips'), 5, bytearray(s) + bytearray(SIZE - len(s))
        self.assertEqual(ips[:5], b'PATCH')
        while ips[p:p + 3] != b'EOF':
            o, n = int.from_bytes(ips[p:p + 3], 'big'), int.from_bytes(ips[p + 3:p + 5], 'big'); p += 5
            self.assertTrue(n, 'rekord RLE'); out[o:o + n] = ips[p:p + n]; p += n
        self.assertEqual(p + 3, len(ips)); self.assertEqual(bytes(out), wzor)
        lpp = czytaj('patch', 'lomax-plus.lpp'); n = lpp[24]
        cel = lpp[:4] + hashlib.md5(wzor).digest() + lpp[20:24] + b'\1' + hashlib.md5(s).digest() + lpp[25 + n * 16:]
        self.assertEqual(patch.apply_lpp(s, cel), wzor)
        self.assertIn(lpp[4:20].hex(), czytaj('README.md').decode(), 'MD5 w README nieaktualne')


def liczba(b):                     # wartosc z tabeli ze znakiem
    return int.from_bytes(b, 'little', signed=True)


class Latka169(unittest.TestCase):
    def setUp(self):
        if TRYB != '16:9':
            self.skipTest('')
        self.w = {va: (liczba(a), liczba(b)) for va, a, b, _ in TAB if len(a) in (2, 4)}

    def szer(self, ins):           # wartosc 16:9 w instrukcji pod tym adresem
        return next(self.w[v][1] for v in range(ins, ins + 10) if v in self.w)

    def test_hud_169(self):
        """16:9: HUD - srodek na srodku, prawa strona tak samo daleko od krawedzi jak w 4:3"""
        for ins, x in {0x42a3ec: 190, 0x42a414: 185, 0x42a466: 236, 0x42a48e: 231, 0x42a568: 212, 0x42a59e: 212, 0x42a5e8: 182, 0x42a615: 242,
                       0x42a4ce: 389, 0x42a503: 382, 0x42a647: 399, 0x4279c8: 212, 0x41d226: 208, 0x41d2a1: 110, 0x41cb22: 212, 0x41cf78: 212, 0x41d022: 212}.items():
            self.assertEqual(self.szer(ins + 1), x, hex(ins))

    def test_krawedz_169(self):
        """16:9: przycinanie, aktywacja i pojawianie obiektow przesuniete do nowej krawedzi"""
        nowe = {320: {424}, 160: {212}, 640: {848}, 352: {456}, 304: {408}, 350: {454}, 330: {434}, 360: {464}, 370: {474}, 520: {624}, -1600: {-2120}}
        n = 0
        for va, (a, b) in self.w.items():
            if a in nowe and va not in range(0x42a390, 0x42a660):
                self.assertIn(b, nowe[a], hex(va)); n += 1
        self.assertGreater(n, 100)
        for ins in (0x41acaa, 0x41adc8, 0x41aed1, 0x41afbe, 0x41b0ae, 0x41bad9, 0x41bbac, 0x41bc62, 0x428c99, 0x432ad9, 0x42758b):
            self.assertGreater(self.szer(ins + 1), 424, f'{ins:#x}: obiekt pojawia sie na widoku')

    def test_woda_169(self):
        """16:9: woda siega do prawej krawedzi"""
        for ins in (0x431e12, 0x431f79, 0x432024, 0x432098):
            v = next(x for x in TAB if ins < x[0] < ins + 10)
            self.assertGreaterEqual(liczba(v[2]) * 64, 424 + 63, hex(ins))

    def test_3d_169(self):
        """16:9: skala X obrazu 3D i viewport"""
        f = {va: struct.unpack('<f', b)[0] for va, a, b, _ in TAB if va in (0x461be0, 0x406fa3)}
        self.assertAlmostEqual(f[0x461be0], 320 / 424, 6); self.assertEqual(f[0x406fa3], 212.0)


class Patch(unittest.TestCase):
    def test_nieznany_exe(self):
        """patch.py odrzuca nieznany LOMAX.EXE"""
        self.assertIsNone(patch.apply_lpp(b'MZ' + bytes(100), czytaj('patch', 'lomax-plus.lpp')))

    def test_game_txt(self):
        """patch.py: polski w slocie angielskim, reszta jezykow i kopia bez zmian (takze drugi raz)"""
        org = b'EN\r\n@FR\r\n@DE\r\n@IT\r\n@ES\r\n'
        with tempfile.TemporaryDirectory() as d, contextlib.redirect_stdout(io.StringIO()):
            g, o = os.path.join(d, 'GAME.TXT'), os.path.join(d, 'GAME_ORIG.TXT')
            open(g, 'wb').write(org)
            for _ in range(2):
                patch.polish_game_txt(d)
                self.assertEqual(open(g, 'rb').read(), czytaj('translation', 'GAME_PL.txt') + org[2 + 2:])
                self.assertEqual(open(o, 'rb').read(), org)

    def test_polski_tekst(self):
        """GAME_PL.txt: tylko znaki, ktore umie font gry"""
        t = czytaj('translation', 'GAME_PL.txt').decode('cp1250')
        self.assertNotIn('@', t)
        t = '\n'.join(l for l in t.splitlines() if not l.startswith('#')).replace('%d', '0')   # '#' - numery tekstow, %d - liczba
        umie = set("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789!'()+,-./? \r\n:ĄĆĘŁŃÓŚŹŻ")
        self.assertEqual(sorted(set(t.upper()) - umie), [])


if __name__ == '__main__':
    unittest.main()
