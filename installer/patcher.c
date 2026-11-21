/* Lomax Plus - patcher wywolywany przez instalator (bez okna).
 * uzycie: lomaxplus_patcher.exe <folder gry> <lomax-plus.bin> <GAME_PL.txt>
 * kody wyjscia: 0 ok, 2 brak LOMAX.EXE, 3 nieobslugiwana wersja, 4 blad zapisu,
 *               5 wynik niezgodny z oczekiwanym, 6 uszkodzona latka
 * Lomax Plus - Herbaciarz */
#include <windows.h>

static unsigned crc_tab[256];
static unsigned crc32(const unsigned char *p, DWORD n) {
    if (!crc_tab[1]) for (unsigned i = 0; i < 256; i++) { unsigned c = i; for (int k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1; crc_tab[i] = c; }
    unsigned c = 0xffffffffu;
    while (n--) c = crc_tab[(c ^ *p++) & 0xff] ^ (c >> 8);
    return ~c;
}
static unsigned char *load(const char *path, DWORD *size) {
    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
    if (h == INVALID_HANDLE_VALUE) return 0;
    DWORD n = GetFileSize(h, 0), r = 0;
    unsigned char *b = HeapAlloc(GetProcessHeap(), 0, n + 1);
    if (!b || !ReadFile(h, b, n, &r, 0) || r != n) { CloseHandle(h); return 0; }
    CloseHandle(h); *size = n; return b;
}
static int save(const char *path, const void *data, DWORD n) {
    HANDLE h = CreateFileA(path, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
    if (h == INVALID_HANDLE_VALUE) return 0;
    DWORD w = 0; BOOL ok = WriteFile(h, data, n, &w, 0) && w == n;
    CloseHandle(h); return ok;
}
static void join(char *out, const char *dir, const char *name) { lstrcpyA(out, dir); int n = lstrlenA(out); if (n && out[n - 1] != '\\') lstrcatA(out, "\\"); lstrcatA(out, name); }

int main(int argc, char **argv) {
    if (argc < 4) return 6;
    char p[MAX_PATH * 2];
    DWORD sn, pn, ln;
    join(p, argv[1], "LOMAX.EXE");
    unsigned char *src = load(p, &sn);
    if (!src) return 2;
    unsigned char *pt = load(argv[2], &pn);
    if (!pt || pn < 16 || *(DWORD *)pt != 0x3142504c /* LPB1 */) return 6;
    DWORD tcrc = ((DWORD *)pt)[1], tsize = ((DWORD *)pt)[2], nk = ((DWORD *)pt)[3];
    unsigned scrc = crc32(src, sn);
    int known = 0;
    for (DWORD i = 0; i < nk; i++) if (((DWORD *)pt)[4 + i] == scrc) known = 1;
    if (!known) return 3;
    unsigned char *out = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, tsize);
    if (!out) return 4;
    CopyMemory(out, src, sn < tsize ? sn : tsize);
    DWORD q = 16 + nk * 4;
    while (q + 8 <= pn) {
        DWORD off = *(DWORD *)(pt + q), len = *(DWORD *)(pt + q + 4); q += 8;
        if (off + len > tsize || q + len > pn) return 6;
        CopyMemory(out + off, pt + q, len); q += len;
    }
    if (crc32(out, tsize) != tcrc) return 5;
    join(p, argv[1], "LOMAX_PLUS.EXE");
    if (!save(p, out, tsize)) return 4;
    /* jezyk polski w GAME.TXT (kopia oryginalu: GAME_ORIG.TXT) */
    char gt[MAX_PATH * 2], go[MAX_PATH * 2];
    join(gt, argv[1], "GAME.TXT"); join(go, argv[1], "GAME_ORIG.TXT");
    if (GetFileAttributesA(go) == INVALID_FILE_ATTRIBUTES) CopyFileA(gt, go, TRUE);
    DWORD gn; unsigned char *g = load(go, &gn), *pl = load(argv[3], &ln);
    if (g && pl) {
        DWORD at = 0, cnt = 0;
        for (DWORD i = 0; i < gn; i++) if (g[i] == '@') { if (!at) at = i; cnt++; }
        if (at && cnt >= 4) {
            unsigned char *o = HeapAlloc(GetProcessHeap(), 0, ln + gn);
            CopyMemory(o, pl, ln); CopyMemory(o + ln, g + at, gn - at);
            if (!save(gt, o, ln + gn - at)) return 4;
        }
    }
    return 0;
}
