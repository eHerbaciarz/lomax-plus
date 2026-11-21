#!/usr/bin/env python3
"""Lomax Plus - tworzy plik latki (patch/lomax-plus.lpp i .ips) z oryginalu i zbudowanego EXE.
uzycie: python3 tools/make_patch.py <oryginalny LOMAX.EXE> <LOMAX_PLUS.EXE>
Latka zawiera tylko zmienione bajty i nowa sekcje z kodem moda - nie zawiera kodu gry."""
import sys, os, hashlib, struct, zlib

KNOWN = {
    '9a057d3cf9f8deac1949fb6ac477379b': 'LOMAX.EXE 1997-04-03 (wydanie z polskim instalatorem)',
    '83a7d4413ce950e9b5e96025bf1313c0': 'LOMAX.EXE 1997-04-03 (wydanie angielskie, z poprawka glebi kolorow)',
}
FORCE = [0x79a4]   # bajt rozniacy obie wersje (VA 0x4079a4): zawsze zapisywany

def records(a, b):
    out, i, n = [], 0, len(b)
    while i < n:
        if i < len(a) and a[i] == b[i] and i not in FORCE:
            i += 1; continue
        j = i
        while j < n and not (j < len(a) and a[j] == b[j] and j not in FORCE and
                             (j + 8 >= n or a[j:j+8] == b[j:j+8])):
            j += 1
        out.append((i, bytes(b[i:j]))); i = j
    return out

def main():
    src, dst = open(sys.argv[1], 'rb').read(), open(sys.argv[2], 'rb').read()
    assert hashlib.md5(src).hexdigest() in KNOWN
    recs = records(src, dst)
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    body = b''.join(struct.pack('<II', o, len(d)) + d for o, d in recs)
    hdr = b'LPP1' + hashlib.md5(dst).digest() + struct.pack('<IB', len(dst), len(KNOWN)) + b''.join(bytes.fromhex(m) for m in KNOWN)
    open(os.path.join(root, 'patch', 'lomax-plus.lpp'), 'wb').write(hdr + zlib.compress(body, 9))
    # wersja bez kompresji i z CRC32 - dla instalatora (installer/patcher.c)
    crcs = [0x060d6d79, 0x206f839a]   # CRC32 obu obslugiwanych LOMAX.EXE (te same wersje co KNOWN)
    lpb = struct.pack('<4I', 0x3142504c, zlib.crc32(dst), len(dst), len(crcs)) + b''.join(struct.pack('<I', c) for c in crcs) + body
    open(os.path.join(root, 'patch', 'lomax-plus.bin'), 'wb').write(lpb)
    # IPS (np. dla Floating IPS / Lunar IPS) - dziala na obu wersjach
    ips = bytearray(b'PATCH')
    for o, d in recs:
        p = 0
        while p < len(d):
            chunk = d[p:p+0xffff]; off = o + p
            if off == 0x454f46:           # "EOF" - przesun o bajt wczesniej
                off -= 1; chunk = dst[off:off+1] + chunk
            ips += struct.pack('>I', off)[1:] + struct.pack('>H', len(chunk)) + chunk
            p += 0xffff
    ips += b'EOF'
    open(os.path.join(root, 'patch', 'lomax-plus.ips'), 'wb').write(ips)
    print(f'{len(recs)} zmian, wynik {len(dst)} B, md5 {hashlib.md5(dst).hexdigest()}')

if __name__ == '__main__':
    main()
