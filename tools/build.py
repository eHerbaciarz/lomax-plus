#!/usr/bin/env python3
# Lomax Plus - builder: buduje LOMAX_PLUS.EXE z oryginalnego LOMAX.EXE i zrodel w src/ - Herbaciarz
# uzycie: python3 tools/build.py <oryginalny LOMAX.EXE> <wynik.exe>
# wymaga: python3 + pefile + capstone, nasm, i686-w64-mingw32-gcc/ld/nm/objcopy, glslangValidator
import sys, struct, subprocess, hashlib, importlib.util, pefile
import os
TOOLS = os.path.dirname(os.path.abspath(__file__))
SRCD = os.path.join(os.path.dirname(TOOLS), 'src') + os.sep
BUILD = os.path.join(os.path.dirname(TOOLS), 'build') + os.sep
os.makedirs(BUILD, exist_ok=True)
sys.path.insert(0, TOOLS)
spec = importlib.util.spec_from_file_location('lw', os.path.join(TOOLS, 'lomax_wide.py'))
lw = importlib.util.module_from_spec(spec); spec.loader.exec_module(lw)

SRC = sys.argv[1]; DST = sys.argv[2]; W = 424
WIDTHS = (424, 384)   # tryby: 1 = 16:9, 2 = 16:10 (Steam Deck)
IB = 0x400000
buf = bytearray(open(SRC, 'rb').read())
assert hashlib.md5(buf).hexdigest() in lw.KNOWN_MD5
pe = pefile.PE(data=bytes(buf))
off = lambda va: pe.get_offset_from_rva(va - IB)

# --- permanent fix: desktop bit depth check ---
buf[off(0x4079a4)] = 0xEB

# --- tabela przelaczania: wartosci dla 4:3 / 16:9 / 16:10 ---
def table_entries(Wx):
    imm, raw = lw.build_patch_list(Wx)
    ent = []
    for va, old, new, desc in imm:
        o = off(va); window = bytes(buf[o:o+10])
        for w in (4, 2):
            fmt = '<I' if w == 4 else '<H'
            ob = struct.pack(fmt, old); p = window.rfind(ob)
            if p > 0:
                ent.append((va + p, ob, struct.pack(fmt, new & (0xffffffff if w == 4 else 0xffff)))); break
        else:
            raise SystemExit(f'imm not found {va:#x}')
    for va, old, new, desc in raw:
        if va == 0x461ce0:      # szerokosc okna: obslugiwana w kodzie
            continue
        assert bytes(buf[off(va):off(va)+len(old)]) == old, hex(va)
        assert len(old) == len(new)
        ent.append((va, old, new))
    return ent
E = [table_entries(Wx) for Wx in WIDTHS]
assert all(len(e) == len(E[0]) for e in E)
table = b''
for row in zip(*E):
    va, a0 = row[0][0], row[0][1]
    assert all(r[0] == va and r[1] == a0 and len(r[2]) == len(a0) for r in row), hex(va)
    e = struct.pack('<II', va, len(a0)) + a0 + b''.join(r[2] for r in row)
    e += b'\0' * ((-len(e)) % 4)
    table += e
table += b'\0' * 8
entries = E[0]

# --- new section layout ---
last = pe.sections[-1]
SA = pe.OPTIONAL_HEADER.SectionAlignment; FA = pe.OPTIONAL_HEADER.FileAlignment
NEW_RVA = (last.VirtualAddress + last.Misc_VirtualSize + SA - 1) // SA * SA
CAVE = IB + NEW_RVA
RAW = 0x20000
import subprocess as _sp
_d=BUILD; _SRC=SRCD
import json as _json
_ex=[tuple(x) for x in _json.load(open(_SRC+'libex.json')) if x[0]!=0x4e0000]
_ex+= [(0x461b98,0x461b9c),(0x461c5c,0x461c94),(0x461cb4,0x461d04),(0x4643c0,0x4643f4),(0x464570,0x464580),
       (0x469eb8,0x469ec0),(0x469ee0,0x469ee4),(0x46a0a0,0x46a1b0),(0x46a218,0x46a21c),(0x46a904,0x46a908),
       (0x46ab38,0x46ab3c),(0x52c5f8,0x52c5fc)]
_ex.sort()
_inc=[];_cur=0x461000
for _s,_e in _ex:
    if _s>_cur: _inc.append((_cur,_s))
    _cur=max(_cur,_e)
if _cur<0x5a71e8: _inc.append((_cur,0x5a71e8))
with open(_d+'ranges.h','w') as _f:
    _f.write('/* zakresy .data/.bss zapisywane w stanie gry (bez danych CRT/MFC, ekranu, klawiszy, ustawien) */\n')
    _f.write('#define SS_N %d\nstatic const unsigned ss_ranges[SS_N][2] = {\n' % len(_inc))
    for _s,_e in _inc: _f.write('  {0x%x, 0x%x},\n' % (_s,_e))
    _f.write('};\n')
_sp.check_call([sys.executable, os.path.join(TOOLS, 'gen_shaders.py')])
for _c in ('cdmusic','font','log','mod','gl','vk'):
    _sp.check_call(['i686-w64-mingw32-gcc','-O2','-ffreestanding','-Wno-strict-prototypes','-fno-asynchronous-unwind-tables','-fno-pic','-I',_d,'-I',_SRC,'-c',_SRC+_c+'.c','-o',_d+_c+'.o'])
_sp.check_call(['i686-w64-mingw32-ld','-T',_SRC+'flat.ld','-o',_d+'cdmusic.elf',_d+'cdmusic.o',_d+'font.o',_d+'log.o',_d+'mod.o',_d+'gl.o',_d+'vk.o'])
_sp.check_call(['i686-w64-mingw32-objcopy','-O','binary',_d+'cdmusic.elf',_d+'cdmusic.bin'])
_nm=_sp.check_output(['i686-w64-mingw32-nm',BUILD+'cdmusic.elf']).decode()
MUSIC_INIT=int([l.split()[0] for l in _nm.splitlines() if l.endswith(' _music_init')][0],16)
assert IB+NEW_RVA+0x3000==0x5bf000
def _sym(n): return int([l.split()[0] for l in _nm.splitlines() if l.endswith(' '+n)][0],16)
BOX_PRESENT=_sym('_box_present'); C=dict((n,_sym('_'+n)) for n in ('lw_init','lw_menu_init','mod_command','mod_key','lw_altenter','lw_present','lw_input_post','g_pause_inactive','g_props_page','g_ui_open','lw_on_exit')); LOG_INIT=_sym('_lw_log_init'); LOG_START=_sym('_lw_startup_info'); LOG_DISP=_sym('_lw_display_info')
TABLE = CAVE + 0x1000
MENU = CAVE + 0x2000
VARS = CAVE + 0x2800
BLIT = CAVE + RAW
VSIZE = RAW + 0x200000
assert len(table) < 0x1000, len(table)

asm = f"""
bits 32
org {CAVE:#x}
%define g_wide {VARS:#x}
%define g_app  {VARS+4:#x}
%define g_zoom {VARS+8:#x}
%define g_D    {VARS+12:#x}
%define TABLE  {TABLE:#x}
%define WIDE   {W}

; ---------- startup: after reading Language from profile ----------
startup:
    mov [0x464570], eax
    call {LOG_INIT:#x}
    mov [g_app], esi
    call {C['lw_init']:#x}
    call {MUSIC_INIT:#x}
    call {LOG_START:#x}
    lea ecx, [ebp-0x8c]
    jmp 0x40320d

; ---------- menu created ----------
menuinit:
    mov [0x461cd8], eax
    push eax
    call {C['lw_menu_init']:#x}
    pop eax
    jmp 0x403300

; ---------- WM_COMMAND extension ----------
cmd:
    cmp esi, 0x8015
    je 0x4048ed
    cmp esi, 0x8020
    jb 0x404953
    cmp esi, 0x8100
    jae 0x404953
    push esi
    call {C['mod_command']:#x}
    add esp, 4
    jmp 0x404953

; ---------- WM_KEYDOWN: F3/F4/F5/F9, Esc ----------
keydown:
    push dword [ebp+0x14]
    push esi
    call {C['mod_key']:#x}
    add esp, 8
    test eax, eax
    jnz 0x404953
    cmp esi, 0x1b
    je 0x40462e
    jmp 0x40468c

; ---------- Alt+Enter: pelny ekran bez ramki (w trybie okna) ----------
altenter:
    cmp esi, 0xd
    jne 0x404953
    cmp dword [0x461c64], 0
    je 0x40470c
    call {C['lw_altenter']:#x}
    jmp 0x404953

; ---------- pauza przy utracie fokusu (opcja) ----------
pause_inact:
    cmp dword [{C['g_pause_inactive']:#x}], 0
    je .r
    jmp 0x4049d0
.r: ret

; ---------- okno Properties: otworz od razu zakladke Controls ----------
props_fix:
    and ecx, 0xfffffdff
    cmp dword [{C['g_props_page']:#x}], 0
    je .r
    mov dword [ebp-0x80], 1       ; PROPSHEETHEADER.nStartPage
.r: ret

; ---------- wyswietlenie klatki w oknie: skala / filtry / FPS ----------
pres2:
    call {C['lw_present']:#x}
    test eax, eax
    jnz 0x405cef
    xor eax, eax
    mov ecx, [0x461c64]
    jmp 0x405a61

; ---------- menu w grze: bez napisu PAUZA, odswiezanie co 50 ms ----------
banner_wrap:
    cmp dword [{C['g_ui_open']:#x}], 0
    jne .r
    jmp 0x427940
.r: ret

ptimer:
    mov eax, [0x46ab30]
    inc eax
    mov [0x46ab30], eax
    cmp dword [{C['g_ui_open']:#x}], 0
    jne 0x404928
    test al, 3
    jne 0x40492f
    jmp 0x404928

; ---------- WM_CLOSE (przed pytaniem o wyjscie): autozapis stanu ----------
on_exit:
    call {C['lw_on_exit']:#x}
    mov eax, [0x461c64]
    jmp 0x404591

; ---------- po odczycie klawiatury: pad ----------
inpost:
    call {C['lw_input_post']:#x}
    pop ebx
    add esp, 0x34
    ret

; ---------- paralaksa: utrzymaj widoczne okno w obrebie grafiki warstwy ----------
parallax_fix:                 ; eax = x warstwy, esi = warstwa
    cmp dword [g_wide], 0
    je .st
    movsx ecx, word [esi+0x30]   ; maxScroll warstwy (szerokosc - 320)
    cmp ecx, [g_D]
    jle .st
    test eax, eax
    jle .st
    cmp eax, ecx
    jg .over
    push edx
    mov edx, ecx
    sub edx, [g_D]
    imul eax, edx
    cdq
    idiv ecx
    pop edx
    jmp .st
.over:
    sub eax, [g_D]
.st:
    mov [esi+4], eax
    mov ebx, 0x64
    ret

; ---------- napis Copyright na ekranie tytulowym na srodek ----------
copy_fix:
    mov dword [eax+0x1c], 0x41c460
    cmp dword [g_wide], 0
    je .r
    push ecx
    mov ecx, [g_D]
    sar ecx, 1
    add [eax+0x3c], ecx
    pop ecx
.r: ret

; ---------- tuz przed wyswietleniem klatki ----------
present_hook:
    call {BOX_PRESENT:#x}
    sub esp, 0x10
    mov eax, [0x461c90]
    jmp 0x4059c8

; ---------- obiekty w ukladzie ekranu na wysrodkowanej (waskiej) planszy ----------
ss_fix:
    mov eax, [esp+0x4c]          ; obiekt (0x48 + adres powrotu)
    test byte [eax+0x58], 0xc0
    jz .r
    mov eax, [eax+0x18]
    cmp eax, 0x42a370            ; HUD ma juz wlasne pozycje 16:9
    je .r
    cmp eax, 0x427940            ; napisy Inserts maja juz wlasne srodkowanie
    jb .ok
    cmp eax, 0x427f00
    jb .r
.ok:
    mov eax, [0x498f1c]
    mov eax, [eax+4]
    test eax, eax
    jns .r
    neg eax
    add [esp+0x20], ax
    mov edx, [esp+0x4c]
    cmp dword [edx+0x18], 0x4245f0   ; KREDYTY -> do prawej krawedzi
    jne .r
    add [esp+0x20], ax
.r:
    mov eax, 0xffffff38
    ret

; ---------- granice ruchu gracza na wysrodkowanej (waskiej) planszy ----------
pclamp:
    mov eax, [eax+4]             ; camX
    test eax, eax
    jns .n
    push edx
    mov edx, [0x498f1c]
    movsx edx, word [edx+0x30]
    add edx, 304                 ; prawa granica jak w 4:3
    cmp ecx, 16
    jge .a
    mov ecx, 16
.a: cmp ecx, edx
    jle .b
    mov ecx, edx
.b: mov [0x59f23c], ecx
    mov [0x59f246], cx
    pop edx
    lea eax, [ecx-100]           ; omin oryginalne ograniczenia
.n: sub ecx, eax
    ret

; ---------- klawiatura: przy bledzie DirectInput wyczysc stan klawiszy (zaciete klawisze) ----------
kbfail:
    push eax
    push ecx
    push edi
    mov edi, 0x46a0a0
    mov ecx, 64
    xor eax, eax
    rep stosd
    pop edi
    pop ecx
    pop eax
    cmp eax, 0x8007001e
    je 0x406a5b
    cmp eax, 0x8007000c
    je 0x406a5b
    jmp 0x406a88

"""
open(BUILD+'cave.asm', 'w').write(asm)
subprocess.check_call(['nasm', '-f', 'bin', '-o', BUILD+'cave.bin',
                       '-l', BUILD+'cave.lst', BUILD+'cave.asm'])
code = open(BUILD+'cave.bin', 'rb').read()
assert len(code) < 0x1000
lst = open(BUILD+'cave.lst').read()

def label(name):
    # find address from listing via nasm map: simpler -> assemble symbol offsets
    import re
    raise NotImplementedError

# resolve label addresses by assembling a probe
probe = asm + "\n" + "\n".join(f"dd {l}" for l in ['startup', 'menuinit', 'cmd', 'parallax_fix', 'copy_fix', 'present_hook', 'ss_fix', 'pclamp', 'kbfail', 'keydown', 'altenter', 'pause_inact', 'props_fix', 'pres2', 'inpost', 'banner_wrap', 'ptimer', 'on_exit'])
open(BUILD+'probe.asm', 'w').write(probe)
subprocess.check_call(['nasm', '-f', 'bin', '-o', BUILD+'probe.bin', BUILD+'probe.asm'])
pb = open(BUILD+'probe.bin', 'rb').read()
L_START, L_MENU, L_CMD, L_PAR, L_COPY, L_PRES, L_SS, L_PCL, L_KB, L_KEY, L_ALT, L_PAUSE, L_PROPS, L_PRES2, L_INPOST, L_BANNER, L_PTIMER, L_EXIT = struct.unpack('<18I', pb[-72:])

# --- menu resource ---
def mi(flags, id_, text):
    s = struct.pack('<H', flags)
    if not (flags & 0x10):
        s += struct.pack('<H', id_)
    return s + text.encode('utf-16le') + b'\0\0'
menu = struct.pack('<HH', 0, 0)
menu += mi(0x10, 0, '&File')
menu += mi(0, 32782, '&New Game') + mi(0, 32792, 'P&ause') + mi(0, 32788, '&Enter Password')
menu += mi(0, 32781, '&Properties...') + mi(0, 0, '') + mi(0x80, 32776, 'E&xit\tESC')
menu += mi(0x10, 0, '&Language')
menu += mi(0, 32783, '&Polski') + mi(0, 32784, '&Francais') + mi(0, 32785, '&Deutsch')
menu += mi(0, 32786, '&Italiano') + mi(0x80, 32787, 'E&spanol')
menu += mi(0x10, 0, '&Graphic')
menu += mi(0x10, 0, 'Screen &Ratio')
menu += mi(0, 0x8020, '&4:3 (Original)\tF3') + mi(0, 0x8021, '&16:9 (Widescreen)\tF3') + mi(0x80, 0x8022, '16:1&0 (Steam Deck)\tF3')
menu += mi(0x10, 0, '&Scale')
menu += mi(0, 0x8030, '&1x') + mi(0, 0x8031, '&2x') + mi(0, 0x8032, '&3x') + mi(0, 0x8033, '&4x') + mi(0, 0, '') + mi(0x80, 0x8055, '&Integer scaling')
menu += mi(0x10, 0, '&Filter')
menu += mi(0, 0x8040, '&None') + mi(0, 0x8041, '&Scanlines') + mi(0, 0x8042, '&CRT') + mi(0, 0x8043, 'Scale&2x') + mi(0x80, 0x8044, 'S&harp bilinear')
menu += mi(0x10, 0, 'R&ender')
menu += mi(0, 0x8056, '&GDI') + mi(0, 0x8057, '&DirectDraw (VSync)') + mi(0, 0x8058, '&OpenGL (VSync, shaders)') + mi(0x80, 0x8059, '&Vulkan (VSync, shaders)')
menu += mi(0, 0x8050, 'S&mooth') + mi(0, 0x8051, 'Show &FPS') + mi(0, 0, '')
menu += mi(0x80, 0x8052, 'F&ullscreen\tF4')
menu += mi(0x10, 0, '&Controls')
menu += mi(0x10, 0, '&Keyboard')
menu += mi(0x80, 0x8060, '&Set Keyboard options...')
menu += mi(0x10, 0, 'Set &Controller')
menu += mi(0, 0x8061, '&Keyboard') + mi(0x80, 0x8062, '&Controller (Gamepad)')
menu += mi(0, 0x8064, 'Set &Gamepad buttons...')
menu += mi(0, 0, '') + mi(0x80, 0x8063, '&Pause when inactive')
menu += mi(0x10, 0, '&Save State')
menu += mi(0, 0x8070, '&Save State\tF5') + mi(0, 0x8071, '&Load State\tF9') + mi(0, 0x8076, 'Load &Autosave') + mi(0, 0, '')
menu += mi(0x90, 0, 'S&lot')
menu += mi(0, 0x8072, 'Slot &1') + mi(0, 0x8073, 'Slot &2') + mi(0, 0x8074, 'Slot &3') + mi(0x80, 0x8075, 'Slot &4')
menu += mi(0x90, 0, '&Help')
menu += mi(0, 32789, '&Contents') + mi(0, 32790, '&Information') + mi(0, 0, '')
menu += mi(0x80, 32791, '&About Lomax...')
assert len(menu) < 0x800, len(menu)

# --- assemble raw section data ---
sec = bytearray(RAW)
sec[0:len(code)] = code
sec[0x1000:0x1000+len(table)] = table
sec[0x2000:0x2000+len(menu)] = menu
cblob = open(BUILD+'cdmusic.bin','rb').read()
assert len(cblob) < RAW - 0x3000
_end=max(int(l.split()[0],16) for l in _nm.splitlines() if len(l.split())==3 and l.split()[1] in 'bBdDtTrR')
assert _end < CAVE + RAW, ('C blob+bss przekracza sekcje', hex(_end))
sec[0x3000:0x3000+len(cblob)] = cblob
# tablica dla portu (Switch/Vita/PC): adresy funkcji i zmiennych bloba pod stalym adresem VARS+0x100
_pt = struct.pack('<16I', 0x5450504c, 3, C['lw_present'], _sym('_osd_text'), _sym('_osd_until'), _sym('_g_fps'), _sym('_fb'), 0,
                  _sym('_g_filter'), _sym('_g_smooth'), _sym('_g_ints'), _sym('_g_port'),
                  _sym('_g_screen'), _sym('_g_ui_surf'), _sym('_g_ui_used'), 0)
sec[0x2900:0x2900+len(_pt)] = _pt
# no-CD: brak urzadzenia cdaudio -> graj dalej bez muzyki z CD (zamiast okna 'wloz plyte')
assert bytes(buf[off(0x40350a):off(0x40350a)+2]) == bytes.fromhex('752f')
buf[off(0x40350a)] = 0xEB
# nazwa jezyka w grze: ENGLISH -> POLSKI
assert bytes(buf[off(0x4668f4):off(0x4668f4)+8]) == b'ENGLISH\0'
buf[off(0x4668f4):off(0x4668f4)+8] = b'POLSKI\0\0'

# hooks
def put(va, b):
    o = off(va); buf[o:o+len(b)] = b
def jmp(frm, to, total):
    b = b'\xE9' + struct.pack('<i', to - (frm + 5))
    return b + b'\x90' * (total - 5)
assert bytes(buf[off(0x403208):off(0x403208)+5]) == bytes.fromhex('a370454600')
assert bytes(buf[off(0x4032fb):off(0x4032fb)+5]) == bytes.fromhex('a3d81c4600')
assert bytes(buf[off(0x4048e5):off(0x4048e5)+8]) == bytes.fromhex('81fe158000007566')
put(0x403208, jmp(0x403208, L_START, 5))
put(0x4032fb, jmp(0x4032fb, L_MENU, 5))
put(0x4048e5, jmp(0x4048e5, L_CMD, 8))
def call5(frm, to, total):
    return b'\xE8' + struct.pack('<i', to - (frm + 5)) + b'\x90' * (total - 5)
assert bytes(buf[off(0x42b825):off(0x42b825)+8]) == bytes.fromhex('bb64000000894604')
put(0x42b825, call5(0x42b825, L_PAR, 8))
assert bytes(buf[off(0x41c43f):off(0x41c43f)+7]) == bytes.fromhex('c7401c60c44100')
put(0x41c43f, call5(0x41c43f, L_COPY, 7))
assert bytes(buf[off(0x4059c0):off(0x4059c0)+8]) == bytes.fromhex('83ec10a1901c4600')
put(0x4059c0, jmp(0x4059c0, L_PRES, 8))
assert bytes(buf[off(0x40c5be):off(0x40c5be)+5]) == bytes.fromhex('b838ffffff')
put(0x40c5be, call5(0x40c5be, L_SS, 5))
assert bytes(buf[off(0x4113a5):off(0x4113a5)+5]) == bytes.fromhex('8b40042bc8')
put(0x4113a5, call5(0x4113a5, L_PCL, 5))
assert bytes(buf[off(0x406a4d):off(0x406a5b)]) == bytes.fromhex('3d1e00078074073d0c000780752d')
put(0x406a4d, jmp(0x406a4d, L_KB, 14))
# v0.5
def chk(va, hx):
    assert bytes(buf[off(va):off(va)+len(bytes.fromhex(hx))]) == bytes.fromhex(hx), hex(va)
chk(0x404629, '83fe1b7534'); put(0x404629, jmp(0x404629, L_KEY, 5))
chk(0x404703, '83fe0d0f85'); put(0x404703, jmp(0x404703, L_ALT, 9))
chk(0x40452a, 'e8a1040000'); put(0x40452a, call5(0x40452a, L_PAUSE, 5))
chk(0x40461f, 'e8ac030000'); put(0x40461f, call5(0x40461f, L_PAUSE, 5))
chk(0x40e418, '81e1fffdffff'); put(0x40e418, call5(0x40e418, L_PROPS, 6))
chk(0x405a59, '33c08b0d641c4600'); put(0x405a59, jmp(0x405a59, L_PRES2, 8))
chk(0x406a88, '5b83c434c3'); put(0x406a88, jmp(0x406a88, L_INPOST, 5))
chk(0x404a22, 'e8192f0200'); put(0x404a22, call5(0x404a22, L_BANNER, 5))
chk(0x40458c, 'a1641c4600'); put(0x40458c, jmp(0x40458c, L_EXIT, 5))
chk(0x404919, 'a130ab4600'); put(0x404919, jmp(0x404919, L_PTIMER, 11))
# tekst z polskimi znakami: FUN_0041f030 -> text_draw (C)
TEXT_DRAW=int([l.split()[0] for l in _nm.splitlines() if l.endswith(' _text_draw')][0],16)
put(0x41f030, jmp(0x41f030, TEXT_DRAW, 5))
BOX_DRAW=int([l.split()[0] for l in _nm.splitlines() if l.endswith(' _box_draw')][0],16)
assert bytes(buf[off(0x433df0):off(0x433df0)+5]) == bytes.fromhex('83ec088b0d')
put(0x433df0, jmp(0x433df0, _sym('_hint_draw'), 5))
put(0x41ec10, jmp(0x41ec10, BOX_DRAW, 5))

# blit buffer relocation (permanent)
for va in (0x404c33, 0x404c38):
    o = off(va); assert buf[o:o+4] == struct.pack('<I', 0x4777D8)
    buf[o:o+4] = struct.pack('<I', BLIT)

# menu resource redirect
for t in pe.DIRECTORY_ENTRY_RESOURCE.entries:
    if t.struct.Id == 4:
        for e in t.directory.entries:
            if e.id == 135:
                for l in e.directory.entries:
                    d = l.data.struct
                    o = d.get_file_offset()
                    struct.pack_into('<II', buf, o, MENU - IB, len(menu))

# .text writable
for s in pe.sections:
    if s.Name.startswith(b'.text'):
        o = s.get_file_offset() + 36
        struct.pack_into('<I', buf, o, s.Characteristics | 0x80000000)

# append section
raw_ptr = (len(buf) + FA - 1) // FA * FA
buf += b'\0' * (raw_ptr - len(buf))
buf += sec
sec_off = pe.sections[-1].get_file_offset() + 40
assert sec_off + 40 <= pe.OPTIONAL_HEADER.SizeOfHeaders
buf[sec_off:sec_off+40] = struct.pack('<8sIIIIIIHHI', b'.lwide\0\0', VSIZE, NEW_RVA, RAW,
                                      raw_ptr, 0, 0, 0, 0, 0xE0000060)
nt = pe.DOS_HEADER.e_lfanew
struct.pack_into('<H', buf, nt + 6, pe.FILE_HEADER.NumberOfSections + 1)
struct.pack_into('<I', buf, pe.OPTIONAL_HEADER.get_file_offset() + 56, NEW_RVA + VSIZE)
struct.pack_into('<I', buf, pe.OPTIONAL_HEADER.get_file_offset() + 64, 0)
open(DST, 'wb').write(buf)
pefile.PE(DST)
print(f'OK {DST}: {len(entries)} table entries, cave {CAVE:#x}, start={L_START:#x} menu={L_MENU:#x} cmd={L_CMD:#x}')
