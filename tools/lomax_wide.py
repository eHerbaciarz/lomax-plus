#!/usr/bin/env python3
"""
Lomax Widescreen Patcher v0.1 (eksperymentalny)
Autor: Herbaciarz

Patchuje LOMAX.EXE (The Adventures of Lomax, PC, build 1997-04-03)
z wewnętrznej rozdzielczości 320x240 na W x 240 (domyślnie 424x240 ~ 16:9).

Użycie:  python lomax_wide.py LOMAX.EXE [LOMAX_WIDE.EXE] [--width 424]

Wymaga: Python 3.8+, pefile (pip install pefile)
"""
import sys, struct, hashlib, argparse

try:
    import pefile
except ImportError:
    sys.exit("Brak modułu pefile: pip install pefile")

KNOWN_MD5 = {
    "9a057d3cf9f8deac1949fb6ac477379b": "oryginał (PL/EN, bez poprawki 32-bit)",
    "83a7d4413ce950e9b5e96025bf1313c0": "z poprawką 8/16-bit desktop (2023)",
}

IB = 0x400000


def build_patch_list(W):
    H = W // 2          # środek ekranu
    D = W - 320         # przyrost szerokości
    # (VA instrukcji, stara wartość, nowa wartość, opis)
    imm = []

    def add(addrs, old, new, desc):
        for a in addrs:
            imm.append((a, old, new, desc))

    # --- Okno / powierzchnie DirectDraw / tryb ekranu ---
    add([0x403fb1], 320, W, "rozmiar okna ZOOM1")
    add([0x4040da], 640, 2 * W, "rozmiar okna ZOOM2")
    add([0x40e36b], 320, W, "test rozmiaru okna 1x")
    add([0x40e386], 640, 2 * W, "test rozmiaru okna 2x")
    add([0x405a73, 0x405b2a, 0x405c01], 320, W, "prezentacja klatki (Blt do okna)")
    add([0x4060bd, 0x406110], 320, W, "enumeracja trybów ekranu")
    add([0x406c76], 320, W, "z-bufor D3D")
    add([0x406f6e], 320, W, "viewport D3D width")
    add([0x407b0e], 320, W, "bufor tylny (back surface)")
    add([0x407ce9], 320, W, "rect blit fullscreen")
    add([0x407d14], 400, 400 * W // 320, "rect blit fullscreen (400)")
    add([0x407e72], 320, W, "SetDisplayMode width")
    add([0x404d7b], 320, W, "rect czyszczenia D3D")
    # --- Efekty przejść (fade) ---
    add([0x40574b, 0x405799, 0x4058e0], 320, W, "pętle fade")
    # --- D3D: wierzchołki względem środka ekranu ---
    add([0x40507c, 0x405107, 0x40516c, 0x4051d4,
         0x405240, 0x4052a7, 0x405310, 0x40537b], 160, H, "środek X wierzchołków D3D")
    # --- Przycinanie sprite'ów / kafli do prawej krawędzi ---
    add([0x40a985, 0x40a98c, 0x40a997, 0x40a9b0, 0x40a9b7, 0x40a9c6,
         0x40ade4, 0x40adeb, 0x40adf6, 0x40ae0f, 0x40ae16, 0x40ae25,
         0x40b129, 0x40b14b, 0x40b175, 0x40b17c, 0x40b1a0,
         0x40b495, 0x40b4b7, 0x40b4e1, 0x40b4e8, 0x40b50c,
         0x40c3da, 0x40c8b6, 0x40c903, 0x40c90a,
         0x40d13f, 0x40d225, 0x40d231, 0x40d256, 0x40d28c,
         0x40d3dd, 0x40d4f1, 0x40d4f8, 0x40d507, 0x40d53b],
        320, W, "clip/pętle renderera")
    add([0x40abef, 0x40ad65], 352, W + 32, "flaga 'widoczny na ekranie'")
    # --- Centrowanie warstw skalowanych (zoom) ---
    add([0x412339, 0x424029, 0x42b8b0], 320, W, "centrowanie warstw zoom")
    # --- Kamera ---
    add([0x4120fc, 0x42aa3a, 0x42ab36, 0x42ac7c], 160, H, "kamera: gracz na środku")
    # --- Okno aktywacji/spawnu obiektów (prawa krawędź) ---
    add([0x40f1e1, 0x40f228, 0x4124d0, 0x412535, 0x42d2ee, 0x42d32f,
         0x4311f3, 0x428c28], 320, W, "zasięg aktywacji obiektów")
    add([0x412507], 400, 400 + D, "zasięg aktywacji (400)")
    add([0x412564], 360, 360 + D, "zasięg aktywacji (360)")
    # --- v0.3.1: gracz ograniczony do [camX+16, camX+304] -> camX+W-16 ---
    add([0x411401, 0x411409, 0x41c392, 0x41c39a, 0x419618], 304, 304 + D,
        "prawa granica ruchu gracza")
    # --- obiekty pojawiające się za prawą krawędzią (camX+350) ---
    add([0x41acaa, 0x41adc8, 0x41aed1, 0x41afbe, 0x41b0ae,
         0x41bad9, 0x41bbac, 0x41bc62, 0x428c99, 0x432ad9], 350, 350 + D,
        "spawn za prawą krawędzią ekranu")
    # --- v0.4: przycinanie dużych sprite'ów (FUN_0040c270) ---
    add([0x40c8d8, 0x40c92e], 320, W, "clip sprite'ów skalowanych")
    # --- v0.4: powtarzane sprite'y (woda, chmury) - prawa granica widoczności ---
    add([0x42d7d6], 330, 330 + D, "powtarzany sprite: granica 330")
    add([0x42d7b8], 370, 370 + D, "powtarzany sprite: granica 370")
    add([0x42758b], 330, 330 + D, "generator obiektów: spawn z prawej")
    # --- v0.4: woda (obiekt Water) rysowana 6 kafelkami po 64 px -> 8 ---
    add([0x431e12, 0x431f79, 0x432024, 0x432098], 6, 8, "woda: liczba segmentów 64 px")
    # --- v0.5: napisy PAUZA / RUSZAJ itd. (obiekt Inserts) na środku ekranu ---
    add([0x4279c8], 160, H, "napisy Inserts: środek ekranu")
    # --- v0.5: ekran tytułowy - logo, napisy, PRESS BUTTON na środku ---
    add([0x41cb22, 0x41cf78, 0x41d022], 160, H, "tytuł: obiekty na środku")
    add([0x41d226], 0x9c, 0x9c + D // 2, "tytuł: wlot logo")
    add([0x41d2a1], 0x3a, 0x3a + D // 2, "tytuł: końcowa pozycja logo")
    # --- v0.5: odrzucanie sprite'ów poza ekranem (FUN_0040c270): x < 520 -> x < 520+D ---
    add([0x40c5ce, 0x42bb2e], 0x208, 0x208 + D, "cull sprite'ów z prawej")
    add([0x40b130, 0x40b49c, 0x40c8bd], 0xfffff9c0, (-5 * W) & 0xffffffff, "odbite poziomo duze sprite'y: przyciecie prawej krawedzi (5*szerokosc)")
    # --- v0.5: HUD (obiekt "Display", FUN_0042a390) - srodek na srodek, prawa strona do prawej krawedzi ---
    for va, x in ((0x42a3ec, 0x8a), (0x42a414, 0x85), (0x42a466, 0xb8), (0x42a48e, 0xb3),
                  (0x42a568, 0xa0), (0x42a59e, 0xa0), (0x42a5e8, 0x82), (0x42a615, 0xbe)):
        add([va], x, x + D // 2, "HUD: srodek")
    for va, x in ((0x42a4ce, 0x11d), (0x42a503, 0x116), (0x42a647, 0x127)):
        add([va], x, x + D, "HUD: prawa krawedz")

    # --- v0.6.8: mapa świata - Zły Ed i jego drzewo tak samo daleko od prawej krawędzi jak w 4:3 ---
    add([0x423f64], 0x118, 0x118 + D, "mapa świata: Zły Ed przy prawej krawędzi")

    # --- Mnożenie x*320 (lea r,[r+r*4]; shl r,6) -> imul eax,r,W ---
    def imul(src_modrm):
        return bytes([0x69, src_modrm]) + struct.pack("<I", W)
    raw = [
        (0x40c3cf, bytes.fromhex("8d0480c1e006"), imul(0xC0), "x*320 (eax)"),
        (0x412330, bytes.fromhex("8d04b6c1e006"), imul(0xC6), "x*320 (esi)"),
        (0x42401e, bytes.fromhex("8d04bfc1e006"), imul(0xC7), "x*320 (edi)"),
        (0x42b8a7, bytes.fromhex("8d04bfc1e006"), imul(0xC7), "x*320 (edi)"),
    ]

    # --- Clamp kamery: camX = clamp(camX, 0, maxScroll - D) ---
    old_clamp = bytes.fromhex(
        "8b151c8f4900"      # mov edx,[0x498f1c]
        "8b4a04"            # mov ecx,[edx+4]
        "83c204"            # add edx,4
        "85c9"              # test ecx,ecx
        "7d08"              # jge
        "c70200000000"      # mov dword [edx],0
        "eb0f"              # jmp
        "a11c8f4900"        # mov eax,[0x498f1c]
        "0fbf4030"          # movsx eax,word [eax+0x30]
        "3bc1"              # cmp eax,ecx
        "7d02"              # jge
        "8902"              # mov [edx],eax
    )
    # camX = clamp(camX, 0, maxScroll - D); gdy poziom wezszy niz ekran (maxScroll < D):
    # camX = (maxScroll - D) / 2 -> plansza wysrodkowana (ekran kontynuacji, male pokoje)
    import subprocess, tempfile, os
    src = f"""bits 32
org 0x412105
    mov edx, [0x498f1c]
    movsx eax, word [edx+0x30]
    sub eax, byte {D}
    jns .wide
    sar eax, 1
    jmp short .store
.wide:
    cmp [edx+4], eax
    jg .store
    xor eax, eax
    cmp [edx+4], eax
    jge .done
.store:
    mov [edx+4], eax
.done:
"""
    with tempfile.TemporaryDirectory() as td:
        open(os.path.join(td, "c.asm"), "w").write(src)
        subprocess.check_call(["nasm", "-f", "bin", "-o", os.path.join(td, "c.bin"), os.path.join(td, "c.asm")])
        new_clamp = open(os.path.join(td, "c.bin"), "rb").read()
    assert len(new_clamp) <= len(old_clamp)
    new_clamp += b"\x90" * (len(old_clamp) - len(new_clamp))
    raw.append((0x412105, old_clamp, new_clamp, "clamp kamery do szerokiego ekranu"))

    # --- D3D: viewport dvScaleX i macierz (skala X) ---
    raw.append((0x406f9f + 4, struct.pack("<f", 160.0), struct.pack("<f", float(H)),
                "viewport dvScaleX"))
    data = [
        (0x461be0, struct.pack("<f", 1.0), struct.pack("<f", 320.0 / W), "macierz widoku: skala X"),
        (0x461ce0, struct.pack("<I", 320), struct.pack("<I", W), "domyślny rozmiar klienta okna"),
        (0x462588, struct.pack("<I", 320), struct.pack("<I", W), "rect źródłowy blitu"),
        (0x462598, struct.pack("<I", 320), struct.pack("<I", W), "rect docelowy blitu"),
    ]
    return imm, raw + data


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("src")
    ap.add_argument("dst", nargs="?", default="LOMAX_WIDE.EXE")
    ap.add_argument("--width", type=int, default=424)
    a = ap.parse_args()
    W = a.width
    if not (320 < W <= 512) or W % 2:
        sys.exit("Szerokość musi być parzysta, 322..512")

    buf = bytearray(open(a.src, "rb").read())
    md5 = hashlib.md5(buf).hexdigest()
    print(f"Wejście: {a.src}  md5={md5}  ({KNOWN_MD5.get(md5, 'NIEZNANA WERSJA')})")
    if md5 not in KNOWN_MD5:
        sys.exit("Nieznana wersja LOMAX.EXE – przerwano.")

    pe = pefile.PE(data=bytes(buf))

    def off(va):
        return pe.get_offset_from_rva(va - IB)

    # 0) poprawka "only 8 and 16 bit deep desktops" (je -> jmp)
    o = off(0x4079a4)
    if buf[o] == 0x74:
        buf[o] = 0xEB
        print("  [+] wyłączono test głębi kolorów pulpitu")

    imm, raw = build_patch_list(W)
    n = 0
    for va, old, new, desc in imm:
        o = off(va)
        window = bytes(buf[o:o + 10])
        for width in (4, 2):
            ob = struct.pack("<I" if width == 4 else "<H", old & (0xFFFFFFFF if width == 4 else 0xFFFF))
            p = window.rfind(ob)
            if p > 0:
                nb = struct.pack("<I" if width == 4 else "<H", new)
                buf[o + p:o + p + width] = nb
                n += 1
                break
        else:
            sys.exit(f"Nie znaleziono wartości {old:#x} @ {va:#x} ({desc})")
    for va, old, new, desc in raw:
        o = off(va)
        if bytes(buf[o:o + len(old)]) != old:
            sys.exit(f"Niezgodne bajty @ {va:#x} ({desc})")
        buf[o:o + len(new)] = new
        n += 1

    # --- Większy bufor listy blitów (oryginał ~1700 wpisów w .data) ---
    pe = pefile.PE(data=bytes(buf))
    last = pe.sections[-1]
    salign = pe.OPTIONAL_HEADER.SectionAlignment
    falign = pe.OPTIONAL_HEADER.FileAlignment
    new_rva = (last.VirtualAddress + last.Misc_VirtualSize + salign - 1) // salign * salign
    vsize = 0x200000  # 2 MB ~ 26 000 wpisów
    sec_off = pe.sections[-1].get_file_offset() + 40
    if sec_off + 40 > pe.OPTIONAL_HEADER.SizeOfHeaders:
        sys.exit("Brak miejsca na nową sekcję")
    hdr = struct.pack("<8sIIIIIIHHI", b".lwide\0\0", vsize, new_rva, 0,
                      0, 0, 0, 0, 0, 0xC0000080)  # uninit data | R | W
    buf[sec_off:sec_off + 40] = hdr
    nt = pe.DOS_HEADER.e_lfanew
    struct.pack_into("<H", buf, nt + 6, pe.FILE_HEADER.NumberOfSections + 1)
    soi_off = pe.OPTIONAL_HEADER.get_file_offset() + 56
    struct.pack_into("<I", buf, soi_off, new_rva + vsize)
    newbuf_va = IB + new_rva
    for va in (0x404c33, 0x404c38):
        o = off(va)
        w = bytes(buf[o:o + 11])
        p = w.find(struct.pack("<I", 0x4777D8))
        if p < 0:
            sys.exit(f"Brak odwołania do bufora @ {va:#x}")
        buf[o + p:o + p + 4] = struct.pack("<I", newbuf_va)
        n += 1
    # wyzeruj checksum
    struct.pack_into("<I", buf, pe.OPTIONAL_HEADER.get_file_offset() + 64, 0)

    open(a.dst, "wb").write(buf)
    pefile.PE(a.dst)  # walidacja
    print(f"  [+] zastosowano {n} poprawek, szerokość {W}x240 ({W/240:.3f}:1)")
    print(f"Zapisano: {a.dst}")


if __name__ == "__main__":
    main()
