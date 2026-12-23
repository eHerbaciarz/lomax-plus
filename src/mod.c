/* Lomax Plus: menu Graphic / Controls / Save State, render, pad, zapis stanu - Herbaciarz
 *
 * - wlasne wyswietlanie klatki w oknie (skala 1x-4x, filtry, wygladzanie,
 *   licznik FPS, pelny ekran bez ramki, komunikaty na ekranie)
 * - przelaczanie 4:3 / 16:9 (tabela poprawek w sekcji .lwide)
 * - pad: mapowanie przyciskow na klawisze z ustawien gry
 * - zapis / odczyt stanu gry (sloty 1-4, pliki SAVESTATE_n.LMX)
 */
typedef unsigned long DWORD;
typedef void *HANDLE;
typedef void *HWND;
typedef void *HDC;
typedef int BOOL;
typedef struct { long left, top, right, bottom; } RECT;

void __cdecl lw_log(const char *fmt, ...);

/* ---- adresy gry ---- */
#define G_WIDE      (*(int *)0x5be800)
#define G_APP       (*(void **)0x5be804)
#define TABLE       0x5bd000
#define HWND_G      (*(HWND *)0x46a218)
#define HMENU_G     (*(void **)0x461cd8)
#define WINDOWED    (*(int *)0x461c64)
#define USE_STRETCH (*(int *)0x461c6c)
#define CLIENT_W    (*(int *)0x461ce0)
#define CLIENT_H    (*(int *)0x461ce4)
#define WIN_X       (*(int *)0x461cb4)
#define WIN_Y       (*(int *)0x461cb8)
#define FPS_G       (*(int *)0x461c60)
#define BACKBUF     (*(void **)0x469a0c)
#define STRETCHBUF  (*(void **)0x469edc)
#define PRIMARY     (*(void **)0x46aaac)
#define PAUSED      (*(int *)0x52c5f8)
#define KEYS        ((unsigned char *)0x46a0a0)
#define CONTROLS    ((int *)0x4643c0)
#define VT(o, off)  ((*(void ***)(o))[(off) / 4])
#define G_D         (*(int *)0x5be80c)   /* SCREEN_W - 320, czytane przez kod asm */
#define SCREEN_W    (G_WIDE == 1 ? 424 : G_WIDE == 2 ? 384 : 320)

/* ---- importy gry (IAT) ---- */
typedef HANDLE (__stdcall *CreateFileA_t)(const char *, DWORD, DWORD, void *, DWORD, DWORD, HANDLE);
typedef BOOL (__stdcall *WriteFile_t)(HANDLE, const void *, DWORD, DWORD *, void *);
typedef BOOL (__stdcall *CloseHandle_t)(HANDLE);
typedef HANDLE (__stdcall *GetModuleHandleA_t)(const char *);
typedef void *(__stdcall *GetProcAddress_t)(HANDLE, const char *);
#define I_CreateFileA      (*(CreateFileA_t *)0x5a8844)
#define I_WriteFile        (*(WriteFile_t *)0x5a8828)
#define I_CloseHandle      (*(CloseHandle_t *)0x5a885c)
#define I_GetModuleHandleA (*(GetModuleHandleA_t *)0x5a878c)
#define I_GetProcAddress   (*(GetProcAddress_t *)0x5a8800)
typedef int (__cdecl *wsprintf_t)(char *, const char *, ...);
#define SPRINTF            (*(wsprintf_t *)0x5a89b4)

/* ---- funkcje z GetProcAddress ---- */
#define FN(ret, name, args) static ret (__stdcall *p_##name) args
FN(HANDLE, LoadLibraryA, (const char *));
FN(void *, VirtualAlloc, (void *, DWORD, DWORD, DWORD));
FN(BOOL, ReadFile, (HANDLE, void *, DWORD, DWORD *, void *));
FN(DWORD, GetTickCount, (void));
FN(HDC, GetDC, (HWND));
FN(int, ReleaseDC, (HWND, HDC));
FN(BOOL, GetClientRect, (HWND, RECT *));
FN(BOOL, GetWindowRect, (HWND, RECT *));
FN(BOOL, SetWindowPos, (HWND, HWND, int, int, int, int, unsigned));
FN(BOOL, AdjustWindowRectEx, (RECT *, DWORD, BOOL, DWORD));
FN(long, GetWindowLongA, (HWND, int));
FN(long, SetWindowLongA, (HWND, int, long));
FN(BOOL, SetMenu, (HWND, void *));
FN(DWORD, CheckMenuItem, (void *, unsigned, unsigned));
FN(BOOL, CheckMenuRadioItem, (void *, unsigned, unsigned, unsigned, unsigned));
FN(void *, MonitorFromWindow, (HWND, DWORD));
FN(BOOL, GetMonitorInfoA, (void *, void *));
FN(int, ShowCursor, (BOOL));
FN(BOOL, IsZoomed, (HWND));
FN(BOOL, IsIconic, (HWND));
FN(HWND, GetActiveWindow, (void));
FN(BOOL, DrawMenuBar, (HWND));
FN(int, StretchDIBits, (HDC, int, int, int, int, int, int, int, int, const void *, const void *, unsigned, DWORD));
FN(int, SetStretchBltMode, (HDC, int));
FN(BOOL, SetBrushOrgEx, (HDC, int, int, void *));
FN(BOOL, TextOutA, (HDC, int, int, const char *, int));
FN(BOOL, TextOutW, (HDC, int, int, const unsigned short *, int));
FN(void *, GetSubMenu, (void *, int));
FN(BOOL, SetMenuItemInfoW, (void *, unsigned, BOOL, void *));
FN(int, SetBkMode, (HDC, int));
FN(DWORD, SetTextColor, (HDC, DWORD));
FN(DWORD, SetBkColor, (HDC, DWORD));
FN(BOOL, PatBlt, (HDC, int, int, int, int, DWORD));
FN(void, GetLocalTime, (void *));
FN(BOOL, IsBadReadPtr, (const void *, unsigned));
FN(BOOL, IsBadCodePtr, (const void *));
FN(BOOL, ClientToScreen, (HWND, void *));
FN(int, GetSystemMetrics, (int));
FN(unsigned, joyGetPosEx, (unsigned, void *));
FN(unsigned, joyGetDevCapsA, (unsigned, void *, unsigned));

#include "ui_text.h"
#include "ui_text2.h"

/* ---- ustawienia (rejestr: HKCU\Software\Psygnosis\Lomax\Settings) ---- */
typedef int (__fastcall *gpi_t)(void *, int, const char *, const char *, int);
typedef int (__fastcall *wpi_t)(void *, int, const char *, const char *, int);
static int prof_get(const char *k, int d) { return ((gpi_t)0x4578b6)(G_APP, 0, (const char *)0x4626a4, k, d); }
static void prof_set(const char *k, int v) { ((wpi_t)0x4551b7)(G_APP, 0, (const char *)0x4626a4, k, v); }

int g_musvol = 10;
void __cdecl music_set_volume(int v);
int g_scale = 2, g_filter, g_smooth, g_fps, g_fs, g_pad, g_pause_inactive = 1, g_slot = 1, g_render, g_ints;
/* port (Switch/Vita/3DS/Android): platforme ustawia port przez tablice LPPT; 3 = 3DS z dwoma ekranami.
 * g_screen (3DS): 0 oba ekrany (menu i okienka na dolnym), 1 tylko gorny, 2 tylko dolny. */
int g_port, g_screen, g_ui_used;
void *g_ui_surf;
static int g_fs_start;
int g_props_page;
static int g_fs_esc;   /* czytane przez hook okna Properties */

static unsigned short osd_text[96];
static DWORD osd_until;
static int (__stdcall *p_wvsprintfW)(unsigned short *, const unsigned short *, void *);
static int game_lang(void) { int l = *(int *)0x464570; return (l < 0 || l > 4) ? 0 : l; }

/* komunikat na ekranie w jezyku gry: id z ui_text2.h + argumenty jak w wsprintf (%d, %s = tekst UTF-16) */
static void osdm(int msg, ...) {
    __builtin_va_list ap; __builtin_va_start(ap, msg);
    if (p_wvsprintfW) p_wvsprintfW(osd_text, ui_msg[game_lang()][msg], ap);
    else osd_text[0] = 0;
    __builtin_va_end(ap);
    osd_until = p_GetTickCount() + 2000;
    char a[96]; int i = 0;
    for (; osd_text[i] && i < 95; i++) a[i] = osd_text[i] < 0x80 ? (char)osd_text[i] : '?';
    a[i] = 0;
    lw_log("Komunikat: %s", a);
}
static int osd_on(void) { return osd_text[0] && (int)(osd_until - p_GetTickCount()) > 0; }

static void copy(void *d, const void *s, int n) { char *a = d; const char *b = s; while (n--) *a++ = *b++; }
static void fill(void *d, int v, int n) { char *a = d; while (n--) *a++ = (char)v; }

/* ================= 4:3 / 16:9 ================= */
static void apply_table(int wide) {
    unsigned char *p = (unsigned char *)TABLE;
    for (;;) {
        unsigned va = *(unsigned *)p, n = *(unsigned *)(p + 4);
        if (!va) break;
        p += 8;
        copy((void *)va, p + n * (unsigned)wide, (int)n);
        p += 3 * n;
        p = (unsigned char *)(((unsigned)p + 3) & ~3u);
    }
}

typedef void (__cdecl *rel_t)(int);
typedef int (__cdecl *init_t)(HWND, int);
#define RELEASE_DISPLAY ((rel_t)0x408520)
#define INIT_DISPLAY    ((init_t)0x407930)
void __cdecl lw_display_info(const char *why, int ok);

static void fs_geometry(void);
static void lw_resize(void);
static void menu_sync(void);
static int menu_lang;
static void menu_translate(void);

static int reinit_display(const char *why) {
    RELEASE_DISPLAY(0);
    int ok = INIT_DISPLAY(HWND_G, 1);
    lw_display_info(why, ok);
    if (!ok) { ((BOOL (__stdcall *)(HWND))*(void **)0x5a8a30)(HWND_G); return 0; }
    if (WINDOWED) { if (g_fs) fs_geometry(); else lw_resize(); }
    return 1;
}

static void set_wide(int w) {
    if (w == G_WIDE) { menu_sync(); return; }
    G_WIDE = w;
    G_D = SCREEN_W - 320;
    apply_table(w);
    prof_set("Widescreen", w);
    reinit_display("przelaczenie 4:3/16:9");
    osdm(M_RATIO, w == 1 ? L"16:9" : w == 2 ? L"16:10" : L"4:3");
    menu_sync();
}

/* ================= okno: skala i pelny ekran ================= */
#define WS_STYLE_WIN 0x00CF0000
static RECT saved_rect;
static long saved_style;

static void lw_resize(void) {
    if (!WINDOWED || g_fs || !HWND_G) return;
    RECT r = {0, 0, SCREEN_W * g_scale, 240 * g_scale};
    long st = p_GetWindowLongA(HWND_G, -16);
    p_AdjustWindowRectEx(&r, (DWORD)st, HMENU_G != 0, 0);
    p_SetWindowPos(HWND_G, 0, 0, 0, r.right - r.left, r.bottom - r.top, 0x0002 | 0x0004 | 0x0010); /* NOMOVE NOZORDER NOACTIVATE */
    CLIENT_W = SCREEN_W * g_scale; CLIENT_H = 240 * g_scale;
}

static void fs_geometry(void) {
    struct { DWORD size; RECT mon, work; DWORD flags; } mi;
    mi.size = sizeof mi;
    void *m = p_MonitorFromWindow(HWND_G, 2 /* NEAREST */);
    if (!m || !p_GetMonitorInfoA(m, &mi)) { mi.mon.left = mi.mon.top = 0; mi.mon.right = 1280; mi.mon.bottom = 720; }
    p_SetMenu(HWND_G, 0);
    p_SetWindowLongA(HWND_G, -16, (long)(0x80000000u | 0x10000000u)); /* WS_POPUP | WS_VISIBLE */
    p_SetWindowPos(HWND_G, 0, mi.mon.left, mi.mon.top, mi.mon.right - mi.mon.left, mi.mon.bottom - mi.mon.top,
                   0x0020 | 0x0040 | 0x0004); /* FRAMECHANGED SHOWWINDOW NOZORDER */
}

static void set_fs(int on) {
    if (!WINDOWED || !HWND_G || on == g_fs) return;
    if (on) {
        p_GetWindowRect(HWND_G, &saved_rect);
        saved_style = p_GetWindowLongA(HWND_G, -16);
        g_fs = 1;
        fs_geometry();
        p_ShowCursor(0);
    } else {
        g_fs = 0;
        p_SetWindowLongA(HWND_G, -16, saved_style ? saved_style : (long)(WS_STYLE_WIN | 0x10000000u));
        p_SetMenu(HWND_G, HMENU_G);
        p_SetWindowPos(HWND_G, 0, saved_rect.left, saved_rect.top, 100, 100, 0x0020 | 0x0040 | 0x0004);
        lw_resize();
        p_ShowCursor(1);
    }
    prof_set("Fullscreen", on);
    lw_log("Pelny ekran: %s", on ? "wl" : "wyl");
    menu_sync();
}

/* ================= wyswietlanie klatki ================= */
static unsigned *fb;            /* klatka 32-bit SCREEN_W x 240 */
static unsigned *ob;            /* po filtrze */
static int ow, oh;
static unsigned pal[256];
static unsigned *lut16;
static unsigned lut_m[3];

static int grab_frame(void *src) {
    unsigned char sd[0x6c]; fill(sd, 0, sizeof sd); *(unsigned *)sd = 0x6c;
    if (((long (__stdcall *)(void *, void *, void *, unsigned, void *))VT(src, 0x64))(src, 0, sd, 1, 0)) return 0;
    unsigned char *p = *(unsigned char **)(sd + 0x24);
    int pitch = *(int *)(sd + 0x10), bits = *(int *)(sd + 0x54);
    int sw = *(int *)(sd + 0xc), sh = *(int *)(sd + 8);
    int W = SCREEN_W;
    if (sw > W) sw = W;
    if (sh > 240) sh = 240;
    unsigned m[3] = {*(unsigned *)(sd + 0x58), *(unsigned *)(sd + 0x5c), *(unsigned *)(sd + 0x60)};
    int sh_[3], bt[3];
    for (int c = 0; c < 3; c++) {
        unsigned v = m[c]; int s = 0, b = 0;
        if (v) { while (!(v & 1)) { v >>= 1; s++; } while (v & 1) { v >>= 1; b++; } }
        sh_[c] = s; bt[c] = b;
    }
    if (bits == 16 && (m[0] != lut_m[0] || m[1] != lut_m[1] || m[2] != lut_m[2])) {
        for (unsigned v = 0; v < 65536; v++) {
            unsigned o = 0;
            for (int c = 0; c < 3; c++) {
                unsigned ch = (v & m[c]) >> sh_[c], b = (unsigned)bt[c];
                if (b == 0) ch = 0;
                else if (b >= 8) ch >>= b - 8;
                else { unsigned e = ch << (8 - b); for (unsigned q = b; q < 8; q += b) e |= ch << (8 - b) >> q; ch = e; }
                o |= (ch & 0xff) << (16 - 8 * c);
            }
            lut16[v] = o;
        }
        lut_m[0] = m[0]; lut_m[1] = m[1]; lut_m[2] = m[2];
    }
    if (bits == 8) {
        void *pl = 0;
        if (PRIMARY && !((long (__stdcall *)(void *, void **))VT(PRIMARY, 0x50))(PRIMARY, &pl) && pl) {
            unsigned char e[1024];
            ((long (__stdcall *)(void *, DWORD, DWORD, DWORD, void *))VT(pl, 0x10))(pl, 0, 0, 256, e);
            for (int i = 0; i < 256; i++) pal[i] = (e[i*4] << 16) | (e[i*4+1] << 8) | e[i*4+2];
            ((unsigned long (__stdcall *)(void *))VT(pl, 8))(pl);
        }
    }
    for (int y = 0; y < sh; y++) {
        unsigned char *row = p + y * pitch;
        unsigned *d = fb + y * W;
        if (bits == 8) {
            for (int x = 0; x < sw; x++) d[x] = pal[row[x]];
        } else if (bits == 16) {
            unsigned short *s = (unsigned short *)row;
            for (int x = 0; x < sw; x++) d[x] = lut16[s[x]];
        } else if (bits == 32) {
            unsigned *s = (unsigned *)row;
            for (int x = 0; x < sw; x++) {
                unsigned v = s[x];
                d[x] = (((v & m[0]) >> sh_[0]) << 16) | (((v & m[1]) >> sh_[1]) << 8) | ((v & m[2]) >> sh_[2]);
            }
        } else if (bits == 24) {
            for (int x = 0; x < sw; x++) d[x] = row[x*3] | (row[x*3+1] << 8) | (row[x*3+2] << 16);
        }
    }
    ((long (__stdcall *)(void *, void *))VT(src, 0x80))(src, 0);
    return 1;
}

static unsigned dim(unsigned v, int num) {   /* v * num / 16 na kanal */
    unsigned r = ((v >> 16) & 0xff) * num >> 4, g = ((v >> 8) & 0xff) * num >> 4, b = (v & 0xff) * num >> 4;
    return (r << 16) | (g << 8) | b;
}

/* filtr: wynik w ob (ow x oh); k = sugerowana krotnosc z rozmiaru okna */
static void run_filter(int k) {
    int W = SCREEN_W, H = 240;
    if (k < 2) k = 2;
    if (k > 4) k = 4;
    if (g_filter == 4) {                       /* Ostre: powiekszenie o cala wielokrotnosc, reszte wygladza GDI */
        int kk = k < 1 ? 1 : k;
        ow = W * kk; oh = H * kk;
        for (int y = 0; y < oh; y++) {
            unsigned *o = ob + y * ow, *s = fb + (y / kk) * W;
            for (int x = 0; x < ow; x++) o[x] = s[x / kk];
        }
        return;
    }
    if (g_filter == 3) {                       /* Scale2x (EPX) */
        ow = W * 2; oh = H * 2;
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++) {
                unsigned P = fb[y*W+x];
                unsigned A = y ? fb[(y-1)*W+x] : P, D = y < H-1 ? fb[(y+1)*W+x] : P;
                unsigned C = x ? fb[y*W+x-1] : P, B = x < W-1 ? fb[y*W+x+1] : P;
                unsigned e0 = P, e1 = P, e2 = P, e3 = P;
                if (A != D && C != B) {
                    if (C == A) e0 = A;
                    if (A == B) e1 = B;
                    if (D == C) e2 = C;
                    if (B == D) e3 = D;
                }
                unsigned *o = ob + (2*y) * ow + 2*x;
                o[0] = e0; o[1] = e1; o[ow] = e2; o[ow+1] = e3;
            }
    } else if (g_filter == 1) {                /* Scanlines */
        ow = W; oh = H * k;
        for (int y = 0; y < H; y++)
            for (int j = 0; j < k; j++) {
                unsigned *o = ob + (y*k + j) * ow, *s = fb + y * W;
                if (j == k - 1) for (int x = 0; x < W; x++) o[x] = dim(s[x], 10);
                else copy(o, s, W * 4);
            }
    } else {                                   /* CRT: linie + maska RGB */
        ow = W * k; oh = H * k;
        for (int y = 0; y < H; y++)
            for (int j = 0; j < k; j++) {
                unsigned *o = ob + (y*k + j) * ow, *s = fb + y * W;
                int last = (j == k - 1);
                for (int x = 0; x < W; x++) {
                    unsigned v = s[x];
                    for (int i = 0; i < k; i++) {
                        int col = (x * k + i) % 3;
                        unsigned r = (v >> 16) & 0xff, g = (v >> 8) & 0xff, b = v & 0xff;
                        if (col != 0) r = r * 11 >> 4;
                        if (col != 1) g = g * 11 >> 4;
                        if (col != 2) b = b * 11 >> 4;
                        unsigned q = (r << 16) | (g << 8) | b;
                        o[x*k + i] = last ? dim(q, 8) : q;
                    }
                }
            }
    }
}

static void text_atw(HDC dc, int x, int y, const unsigned short *s) {
    int n = 0; while (s[n]) n++;
    p_SetBkMode(dc, 2); p_SetBkColor(dc, 0); p_SetTextColor(dc, 0x0040ffff);
    p_TextOutW(dc, x, y, s, n);
}
static void text_at(HDC dc, int x, int y, const char *s) {
    int n = 0; while (s[n]) n++;
    p_SetBkMode(dc, 2 /* OPAQUE */);
    p_SetBkColor(dc, 0);
    p_SetTextColor(dc, 0x0040ffff);
    p_TextOutA(dc, x, y, s, n);
}

int gl_present(HWND parent, const unsigned *img, int iw, int ih, int dx, int dy, int dw, int dh, int cw, int ch, int smooth,
               const char *t1, const unsigned short *t2, int mode);
int vk_present(HWND parent, const unsigned *img, int iw, int ih, int dx, int dy, int dw, int dh, int cw, int ch, int smooth,
               const char *t1, const unsigned short *t2, int mode);
void vk_hide(void);
static int gpu_warned;
void gl_hide(void);
HDC gl_dc(void);

/* ---- render DirectDraw: wlasna powierzchnia + Blt na ekran z czekaniem na odswiezenie ---- */
static void *dd_surf, *dd_owner;
static int dd_w, dd_h;
typedef long (__stdcall *ddcs_t)(void *, void *, void **, void *);
typedef long (__stdcall *ddblt_t)(void *, RECT *, void *, RECT *, DWORD, void *);
static void *dd_get(int w, int h) {
    void *dd = *(void **)0x469a08;
    if (!dd) return 0;
    if (dd_surf && (dd_owner != dd || dd_w != w || dd_h != h)) {
        if (dd_owner == dd) ((unsigned long (__stdcall *)(void *))VT(dd_surf, 8))(dd_surf);
        dd_surf = 0;
    }
    if (!dd_surf) {
        unsigned char sd[0x6c]; void *s = 0;
        fill(sd, 0, sizeof sd);
        *(unsigned *)sd = 0x6c; *(unsigned *)(sd + 4) = 1 | 2 | 4;
        *(unsigned *)(sd + 8) = (unsigned)h; *(unsigned *)(sd + 0xc) = (unsigned)w;
        *(unsigned *)(sd + 0x68) = 0x40;                       /* OFFSCREENPLAIN */
        if (((ddcs_t)VT(dd, 0x18))(dd, sd, &s, 0) || !s) {
            *(unsigned *)(sd + 0x68) = 0x40 | 0x800;           /* + SYSTEMMEMORY */
            s = 0;
            if (((ddcs_t)VT(dd, 0x18))(dd, sd, &s, 0) || !s) return 0;
        }
        dd_surf = s; dd_owner = dd; dd_w = w; dd_h = h;
        lw_log("Render DirectDraw: powierzchnia %dx%d", w, h);
    }
    if (((long (__stdcall *)(void *))VT(dd_surf, 0x60))(dd_surf)) ((long (__stdcall *)(void *))VT(dd_surf, 0x6c))(dd_surf);
    return dd_surf;
}
static int dd_present(const unsigned *img, int iw, int ih, int dx, int dy, int dw, int dh, int cw, int ch) {
    void *pr = PRIMARY, *s = dd_get(iw, ih);
    if (!pr || !s || !p_ClientToScreen) return 0;
    unsigned char sd[0x6c]; fill(sd, 0, sizeof sd); *(unsigned *)sd = 0x6c;
    if (((long (__stdcall *)(void *, void *, void *, unsigned, void *))VT(s, 0x64))(s, 0, sd, 1, 0)) return 0;
    unsigned char *p = *(unsigned char **)(sd + 0x24);
    int pitch = *(int *)(sd + 0x10), bits = *(int *)(sd + 0x54);
    unsigned m[3] = {*(unsigned *)(sd + 0x58), *(unsigned *)(sd + 0x5c), *(unsigned *)(sd + 0x60)};
    int ok = 1;
    if (bits == 32 && m[0] == 0xff0000 && m[1] == 0xff00 && m[2] == 0xff) {
        for (int y = 0; y < ih; y++) copy(p + y * pitch, img + y * iw, iw * 4);
    } else if (bits == 16 || bits == 32) {
        int sh[3], bt[3];
        for (int c = 0; c < 3; c++) { unsigned v = m[c]; int a = 0, b = 0; if (v) { while (!(v & 1)) { v >>= 1; a++; } while (v & 1) { v >>= 1; b++; } } sh[c] = a; bt[c] = b; }
        for (int y = 0; y < ih; y++) {
            const unsigned *si = img + y * iw;
            for (int x = 0; x < iw; x++) {
                unsigned v = si[x], o = 0;
                for (int c = 0; c < 3; c++) { unsigned ch8 = (v >> (16 - 8 * c)) & 0xff; o |= ((bt[c] < 8 ? ch8 >> (8 - bt[c]) : ch8) << sh[c]) & m[c]; }
                if (bits == 16) ((unsigned short *)(p + y * pitch))[x] = (unsigned short)o;
                else ((unsigned *)(p + y * pitch))[x] = o;
            }
        }
    } else ok = 0;
    ((long (__stdcall *)(void *, void *))VT(s, 0x80))(s, 0);
    if (!ok) return 0;
    long pt[2] = {0, 0};
    p_ClientToScreen(HWND_G, pt);
    void *dd = *(void **)0x469a08;
    ((long (__stdcall *)(void *, DWORD, HANDLE))VT(dd, 0x58))(dd, 1 /* DDWAITVB_BLOCKBEGIN */, 0);
    RECT r = {pt[0] + dx, pt[1] + dy, pt[0] + dx + dw, pt[1] + dy + dh};
    long e = ((ddblt_t)VT(pr, 0x14))(pr, &r, s, 0, 0x1000000 /* WAIT */, 0);
    if (e) return 0;
    /* czarne pasy */
    unsigned char fx[0x64]; fill(fx, 0, sizeof fx); *(unsigned *)fx = 0x64;
    RECT bars[4] = {{pt[0], pt[1], pt[0] + cw, pt[1] + dy}, {pt[0], pt[1] + dy + dh, pt[0] + cw, pt[1] + ch},
                    {pt[0], pt[1] + dy, pt[0] + dx, pt[1] + dy + dh}, {pt[0] + dx + dw, pt[1] + dy, pt[0] + cw, pt[1] + dy + dh}};
    for (int i = 0; i < 4; i++)
        if (bars[i].right > bars[i].left && bars[i].bottom > bars[i].top)
            ((ddblt_t)VT(pr, 0x14))(pr, &bars[i], 0, 0, 0x400 | 0x1000000 /* COLORFILL | WAIT */, fx);
    return 1;
}

/* wolane z FUN_004059c0 (tryb okienkowy); 1 = klatka pokazana przez nas */
int __cdecl lw_present(void) {
    if (!WINDOWED || !HWND_G || !fb) { gl_hide(); vk_hide(); return 0; }
    if (g_fs_start) { g_fs_start = 0; set_fs(1); }
    RECT cr;
    if (!p_GetClientRect(HWND_G, &cr)) return 0;
    int cw = cr.right - cr.left, ch = cr.bottom - cr.top;
    if (cw <= 0 || ch <= 0) return 0;
    int W = SCREEN_W;
    int need = g_filter || g_smooth || g_fps || g_fs || g_render || osd_on() || cw != W || ch != 240;
    if (!need) { gl_hide(); vk_hide(); return 0; }
    /* jak oryginal: zapamietaj pozycje okna i rozmiar obszaru klienta */
    if (!g_fs && !p_IsZoomed(HWND_G) && !p_IsIconic(HWND_G)) {
        RECT wr;
        if (p_GetWindowRect(HWND_G, &wr)) { WIN_X = wr.left; WIN_Y = wr.top; }
    }
    CLIENT_W = cw; CLIENT_H = ch;
    void *src = USE_STRETCH ? STRETCHBUF : BACKBUF;
    if (!src || !grab_frame(src)) return 0;
    /* prostokat docelowy z zachowaniem proporcji (opcjonalnie: rowne piksele) */
    int dw = cw, dh = cw * 240 / W;
    if (dh > ch) { dh = ch; dw = ch * W / 240; }
    if (g_ints) {
        int k = cw / W; if (ch / 240 < k) k = ch / 240; if (k < 1) k = 1;
        dw = W * k; dh = 240 * k;
    }
    int dx = (cw - dw) / 2, dy = (ch - dh) / 2;
    const unsigned *img = fb; int iw = W, ih = 240;
    HDC dc;
    char fpst[32]; if (g_fps) SPRINTF(fpst, "FPS: %d", FPS_G);
    const char *t1 = g_fps ? fpst : 0; const unsigned short *t2 = osd_on() ? osd_text : 0;
    /* OpenGL / Vulkan: linie, CRT i ostre wygladzanie liczy karta (shader) */
    if (g_render >= 2) {
        int mode = g_filter == 1 ? 1 : g_filter == 2 ? 2 : g_filter == 4 ? 3 : 0;
        if (g_filter == 3) { run_filter(dh / 240); img = ob; iw = ow; ih = oh; }
        int r = g_render == 3 ? vk_present(HWND_G, img, iw, ih, dx, dy, dw, dh, cw, ch, g_smooth, t1, t2, mode)
                              : gl_present(HWND_G, img, iw, ih, dx, dy, dw, dh, cw, ch, g_smooth, t1, t2, mode);
        if (r == -1 && mode) {   /* brak shaderow: filtr na procesorze */
            run_filter(dh / 240); img = ob; iw = ow; ih = oh;
            r = gl_present(HWND_G, img, iw, ih, dx, dy, dw, dh, cw, ch, g_smooth || g_filter == 4, t1, t2, 0);
        }
        if (r > 0) { if (g_render == 3) gl_hide(); else vk_hide(); return 1; }
        if (!gpu_warned) { gpu_warned = 1; osdm(M_NOGPU, g_render == 3 ? L"Vulkan" : L"OpenGL"); }
    }
    gl_hide(); vk_hide();
    if (g_filter) { run_filter(dh / 240); img = ob; iw = ow; ih = oh; }
    if (g_render == 1 && dd_present(img, iw, ih, dx, dy, dw, dh, cw, ch)) {
        dc = p_GetDC(HWND_G);
        if (!dc) return 1;
    } else {
        struct { DWORD size; long w, h; unsigned short planes, bits; DWORD comp, isz; long xp, yp; DWORD cu, ci; } bi =
            {40, iw, -ih, 1, 32, 0, 0, 0, 0, 0, 0};
        dc = p_GetDC(HWND_G);
        if (!dc) return 0;
        int sm = g_smooth || g_filter == 4;
        p_SetStretchBltMode(dc, sm ? 4 /* HALFTONE */ : 3 /* COLORONCOLOR */);
        if (sm) p_SetBrushOrgEx(dc, 0, 0, 0);
        p_StretchDIBits(dc, dx, dy, dw, dh, 0, 0, iw, ih, img, &bi, 0, 0x00CC0020);
        if (dy > 0) { p_PatBlt(dc, 0, 0, cw, dy, 0x42); p_PatBlt(dc, 0, dy + dh, cw, ch - dy - dh, 0x42); }
        if (dx > 0) { p_PatBlt(dc, 0, 0, dx, ch, 0x42); p_PatBlt(dc, dx + dw, 0, cw - dx - dw, ch, 0x42); }
    }
    if (g_fps) { char t[32]; SPRINTF(t, "FPS: %d", FPS_G); text_at(dc, dx + 4, dy + 4, t); }
    if (osd_on()) text_atw(dc, dx + 4, dy + dh - 20, osd_text);
    p_ReleaseDC(HWND_G, dc);
    return 1;
}

/* ================= pad ================= */
/* indeksy w tablicy CONTROLS: 0 Left 1 Right 2 Up 3 Down 4 Jump 5 Shoot 6 Ability 7 Select 8 Run 9 Helm 10 LookDown 11 LookUp 12 Pause */
static int joy_wait, pad_known, pad_sony, pad_block;
/* przyciski pada: 0 skok 1 strzal 2 akcja 3 helm 4 bieg 5 wybor 6 menu; -1 = domyslny (jak na PSX) */
#define PB_N 7
int g_pb[PB_N] = {-1, -1, -1, -1, -1, -1, -1};
static const signed char pb_def_x[PB_N] = {0, 1, 2, 3, 5, 6, 7};    /* Xbox: A B X Y RB Back Start */
static const signed char pb_def_s[PB_N] = {1, 2, 0, 3, 5, 8, 9};    /* Sony: X O Kw Tr R1 Share Options */
static int pad_btn(int k) { return g_pb[k] >= 0 ? g_pb[k] : (pad_sony ? pb_def_s[k] : pb_def_x[k]); }
static unsigned pad_bit(int k) { return 1u << pad_btn(k); }
int g_ui_open;
static void press(int ctl) {
    unsigned k = (unsigned)CONTROLS[ctl];
    if (k < 0x110) KEYS[k] |= 0x80;
}
void __cdecl lw_input_post(void) {
    if (!g_pad || !p_joyGetPosEx) return;
    if (joy_wait) { joy_wait--; return; }
    struct { DWORD size, flags, x, y, z, r, u, v, buttons, bnum, pov, res1, res2; } j;
    fill(&j, 0, sizeof j);
    j.size = sizeof j; j.flags = 0xff; /* JOY_RETURNALL */
    if (p_joyGetPosEx(0, &j)) { joy_wait = 120; pad_known = 0; return; }
    if (!pad_known) {
        unsigned char caps[1024];
        fill(caps, 0, sizeof caps);
        pad_known = 1;
        pad_sony = p_joyGetDevCapsA && !p_joyGetDevCapsA(0, caps, 404) && *(unsigned short *)caps == 0x054c;
        lw_log("Pad: VID %04X PID %04X \"%s\" -> uklad %s", *(unsigned short *)caps, *(unsigned short *)(caps + 2),
               (char *)caps + 4, pad_sony ? "DualShock/DualSense" : "Xbox/XInput");
    }
    int L = j.x < 16000, R = j.x > 49000, U = j.y < 16000, D = j.y > 49000;
    if (j.pov != 0xffff && j.pov <= 36000) {
        unsigned a = j.pov;
        if (a >= 31500 || a <= 4500) U = 1;
        if (a >= 4500 && a <= 13500) R = 1;
        if (a >= 13500 && a <= 22500) D = 1;
        if (a >= 22500 && a <= 31500) L = 1;
    }
    unsigned b = j.buttons;
    if (pad_block) { if (!b && !L && !R && !U && !D) pad_block = 0; else return; }
    if (g_ui_open) return;
    if (L) press(0);
    if (R) press(1);
    if (U) press(2);
    if (D) press(3);
    static const unsigned char act_ctl[PB_N - 1] = {4, 5, 6, 9, 8, 7};   /* skok strzal akcja helm bieg wybor */
    for (int k = 0; k < PB_N - 1; k++) if (b & pad_bit(k)) press(act_ctl[k]);
    if (j.r < 16000) press(11);    /* prawa galka w gore - patrz w gore */
    if (j.r > 49000) press(10);    /* prawa galka w dol - patrz w dol */
}

static void pad_save(void) { char k[8]; for (int i = 0; i < PB_N; i++) { SPRINTF(k, "PadB%d", i); prof_set(k, g_pb[i]); } }


/* ================= zapis stanu ================= */
#include "ranges.h"   /* static const unsigned ss_ranges[][2]; SS_N */

typedef void (__cdecl *vfn_t)(void);
#define UNPAUSE ((vfn_t)0x404a40)
#define PAUSE   ((vfn_t)0x4049d0)
#define NCHK 24
static unsigned char *ss_a, *ss_b, *ss_c;
static unsigned ss_total;

static void world_id(unsigned *o) {
    for (int i = 0; i < NCHK; i++) o[i] = *(unsigned *)(0x49b880 + i * 0x9c + 0x18);
}
static void gather(unsigned char *dst) {
    for (int i = 0; i < SS_N; i++) { int n = ss_ranges[i][1] - ss_ranges[i][0]; copy(dst, (void *)ss_ranges[i][0], n); dst += n; }
}
static void scatter(const unsigned char *src) {
    for (int i = 0; i < SS_N; i++) { int n = ss_ranges[i][1] - ss_ranges[i][0]; copy((void *)ss_ranges[i][0], src, n); src += n; }
}
/* obiekty systemowe (DirectDraw/Direct3D/DirectInput/DirectSound...) z tej sesji zostaja:
   wartosc wskazuje na obiekt, ktorego tablica metod lezy w bibliotece systemowej */
static int is_com(unsigned v) {
    if (v < 0x10000 || (v >= 0x400000 && v < 0x5d0000) || !p_IsBadReadPtr || p_IsBadReadPtr((void *)v, 4)) return 0;
    unsigned vt = *(unsigned *)v;
    if (vt < 0x10000000 || p_IsBadReadPtr((void *)vt, 12)) return 0;
    unsigned qi = *(unsigned *)vt;
    return qi >= 0x10000000 && !p_IsBadCodePtr((void *)qi);
}
static void keep_com(void) {
    unsigned off = 0, kept = 0;
    for (int i = 0; i < SS_N; i++) {
        unsigned a = ss_ranges[i][0], e = ss_ranges[i][1];
        for (unsigned x = (a + 3) & ~3u; x + 4 <= e; x += 4) {
            unsigned o = off + (x - a);
            unsigned cur = *(unsigned *)(ss_a + o), sv = *(unsigned *)(ss_c + o);
            if (cur != sv && is_com(cur)) { *(unsigned *)(ss_c + o) = cur; kept++; }
        }
        off += e - a;
    }
    lw_log("Wczytanie stanu: zachowano %u wskaznikow obiektow systemowych", kept);
}
static void ss_name_n(char *b, int n) { if (n) SPRINTF(b, "SAVESTATE_%d.LMX", n); else SPRINTF(b, "SAVESTATE_AUTO.LMX"); }
/* opis slotu: "n DD.MM GG.MM" albo "n PUSTY"; czytany z naglowka pliku, odswiezany co 1 s */
static char si_cache[5][24]; static DWORD si_t[5];
static void slot_info(int n, char *out, int L) {
    DWORD now = p_GetTickCount();
    if ((int)(now - si_t[n]) >= 0 || !si_cache[n][0]) {
        char nm[32]; unsigned hdr[4 + NCHK + 2]; DWORD r = 0;
        ss_name_n(nm, n);
        HANDLE h = I_CreateFileA(nm, 0x80000000, 1, 0, 3, 0x80, 0);
        int ok = h != (HANDLE)-1 && p_ReadFile(h, hdr, sizeof hdr, &r, 0) && r == sizeof hdr && hdr[0] == 0x53584d4c;
        if (h != (HANDLE)-1) I_CloseHandle(h);
        char num[4]; if (n) SPRINTF(num, "%d ", n); else num[0] = 0;
        if (!ok) SPRINTF(si_cache[n], "%s%s", num, ui_v_empty[L]);
        else {
            unsigned d = hdr[4 + NCHK], tm = hdr[4 + NCHK + 1];
            if (d) SPRINTF(si_cache[n], "%s%02u.%02u %02u:%02u", num, d & 0xff, (d >> 8) & 0xff, tm >> 8, tm & 0xff);
            else SPRINTF(si_cache[n], "%s%s", num, ui_v_used[L]);
        }
        si_t[n] = now + 1000;
    }
    copy(out, si_cache[n], 24);
}
static void slot_dirty(int n) { si_t[n] = p_GetTickCount(); si_cache[n][0] = 0; }

static int in_level(void) {
    return *(int *)0x498f1c != 0 && *(int *)0x59f1dc != 0;
}

static void save_state_n(int n, int quiet) {
    char nm[32], t[64];
    if (!ss_a || !in_level()) { if (!quiet) osdm(M_SAVE_NA); return; }
    int was = PAUSED && !quiet;
    if (was) UNPAUSE();
    unsigned hdr[4 + NCHK + 2] = {0x53584d4c /* LMXS */, 2, ss_total, (unsigned)G_WIDE};
    world_id(hdr + 4);
    { unsigned short st[8]; fill(st, 0, sizeof st); if (p_GetLocalTime) p_GetLocalTime(st);
      hdr[4 + NCHK] = st[3] | (st[1] << 8); hdr[4 + NCHK + 1] = (st[4] << 8) | st[5]; }
    gather(ss_a);
    ss_name_n(nm, n);
    HANDLE h = I_CreateFileA(nm, 0x40000000, 0, 0, 2 /* CREATE_ALWAYS */, 0x80, 0);
    int ok = 0;
    if (h != (HANDLE)-1) {
        DWORD w1 = 0, w2 = 0;
        ok = I_WriteFile(h, hdr, sizeof hdr, &w1, 0) && I_WriteFile(h, ss_a, ss_total, &w2, 0) && w2 == ss_total;
        I_CloseHandle(h);
    }
    if (was) PAUSE();
    slot_dirty(n);
    if (quiet) { lw_log("Autozapis: %s", ok ? "ok" : "blad"); return; }
    osdm(ok ? M_SAVED : M_SAVE_ERR, n);
}
static void save_state(void) { save_state_n(g_slot, 0); }

static void load_state_n(int n) {
    char nm[32], t[64];
    if (!ss_a || !in_level()) { osdm(M_LOAD_NA); return; }
    ss_name_n(nm, n);
    HANDLE h = I_CreateFileA(nm, 0x80000000, 1, 0, 3 /* OPEN_EXISTING */, 0x80, 0);
    if (h == (HANDLE)-1) { if (n) osdm(M_NOSLOT, n); else osdm(M_NOAUTO); return; }
    unsigned hdr[4 + NCHK + 2], cur[NCHK];
    DWORD r1 = 0, r2 = 0;
    int ok = p_ReadFile(h, hdr, sizeof hdr, &r1, 0) && r1 == sizeof hdr && hdr[0] == 0x53584d4c && hdr[1] == 2 && hdr[2] == ss_total;
    if (ok) ok = p_ReadFile(h, ss_c, ss_total, &r2, 0) && r2 == ss_total;
    I_CloseHandle(h);
    if (!ok) { osdm(M_BADFILE); return; }
    world_id(cur);
    for (int i = 0; i < NCHK; i++) if (cur[i] != hdr[4 + i]) { osdm(M_OTHERLVL); return; }
    if (PAUSED) UNPAUSE();
    /* P: stan obecny, R: po zwolnieniu ekranu; bajty zmienione przez zwolnienie zostaja jak w R */
    gather(ss_a);
    keep_com();
    RELEASE_DISPLAY(0);
    gather(ss_b);
    for (unsigned i = 0; i < ss_total; i++) if (ss_a[i] != ss_b[i]) ss_c[i] = ss_b[i];
    scatter(ss_c);
    apply_table(G_WIDE);   /* stan mogl byc zapisany w innych proporcjach */
    int okd = INIT_DISPLAY(HWND_G, 1);
    lw_display_info("wczytanie stanu", okd);
    if (!okd) { ((BOOL (__stdcall *)(HWND))*(void **)0x5a8a30)(HWND_G); return; }
    if (WINDOWED) { if (g_fs) fs_geometry(); else lw_resize(); }
    fill(KEYS, 0, 0x110);
    if (n) osdm(M_LOADED, n); else osdm(M_LOADAUTO);
}
static void load_state(void) { load_state_n(g_slot); }
/* wyjscie z gry (WM_CLOSE, przed pytaniem): autozapis */
void __cdecl lw_on_exit(void) {
    if (PAUSED && !g_ui_open) return;
    save_state_n(0, 1);
}


enum {
    ID_43 = 0x8020, ID_169 = 0x8021, ID_1610 = 0x8022,
    ID_SCALE = 0x8030, ID_FILTER = 0x8040, ID_SMOOTH = 0x8050, ID_FPS = 0x8051, ID_FS = 0x8052,
    ID_KEYS = 0x8060, ID_CKBD = 0x8061, ID_CPAD = 0x8062, ID_PAUSEI = 0x8063,
    ID_SAVE = 0x8070, ID_LOAD = 0x8071, ID_SLOT = 0x8072, ID_LOADA = 0x8076,
    ID_RGDI = 0x8056, ID_RDD = 0x8057, ID_RGL = 0x8058, ID_RVK = 0x8059, ID_INTS = 0x8055, ID_PADMENU = 0x8064,
};

/* ================= menu w grze (Start na padzie / F1) ================= */
int ui_box(int x0, int y0, int cols, int rows, int h0, int h1);
int ui_text(int x, int y, const unsigned char *s);
FN(BOOL, PostMessageA, (HWND, unsigned, unsigned, long));
enum { U_RESUME, U_RATIO, U_SCALE, U_FILTER, U_SMOOTH, U_FPS, U_FS, U_PAD, U_PAUSEI, U_LANG, U_SLOT, U_SAVE, U_LOAD, U_KEYS, U_QUIT, U_GFX, U_BACK, U_RENDER, U_INTS, U_PADB, U_B0, U_B1, U_B2, U_B3, U_B4, U_B5, U_B6, U_BDEF, U_AUTO, U_MUSVOL, U_SCREEN, U_N };
static const unsigned char page_main[] = {U_RESUME, U_GFX, U_PAD, U_PADB, U_PAUSEI, U_MUSVOL, U_LANG, U_SLOT, U_SAVE, U_LOAD, U_AUTO, U_KEYS, U_QUIT};
static const unsigned char page_gfx[] = {U_SCREEN, U_RATIO, U_SCALE, U_INTS, U_FILTER, U_SMOOTH, U_FPS, U_FS, U_RENDER, U_BACK};
static const unsigned char page_pad[] = {U_B0, U_B1, U_B2, U_B3, U_B4, U_B5, U_B6, U_BDEF, U_BACK};
static int ui_page;
#define GFX_SKIP (g_port != 3)       /* pozycja "Ekran" tylko na 3DS */
#define PAGE_N (ui_page == 2 ? (int)sizeof page_pad : ui_page ? (int)sizeof page_gfx - GFX_SKIP : (int)sizeof page_main)
#define PAGE_IT(k) (ui_page == 2 ? page_pad[k] : ui_page ? page_gfx[(k) + GFX_SKIP] : page_main[k])
static int ui_wait = -1, ui_wait_rel; static DWORD ui_wait_t;
#define ID_UI_OPEN  0x8080
#define ID_UI_CLOSE 0x8081
#define ID_UI_LOAD  0x8082
#define ID_UI_LOADA 0x8083
static int ui_sel, ui_paused_by_us;
static unsigned ui_prev, ui_rep_t;
static void post(unsigned id) { if (p_PostMessageA) p_PostMessageA(HWND_G, 0x111, id, 0); }

static const char *btn_name(int b, int L, char *tmp) {
    static const char *const xn[10] = {"A", "B", "X", "Y", "LB", "RB", "BACK", "START", "LS", "RS"};
    static const char *const sn[14] = {"SQUARE", "CROSS", "CIRCLE", "TRIANGLE", "L1", "R1", "L2", "R2", "SHARE", "OPTIONS", "L3", "R3", "PS", "TOUCH"};
    if (pad_sony && b < 14) return b < 4 ? ui_sony[L][b] : sn[b];
    if (!pad_sony && b < 10) return xn[b];
    SPRINTF(tmp, "P%d", b + 1); return tmp;
}
static const char *ui_value(int i, int L, char *tmp) {
    switch (i) {
    case U_RATIO:  return G_WIDE == 1 ? "16:9" : G_WIDE == 2 ? "16:10" : "4:3";
    case U_SCALE:  SPRINTF(tmp, "%dX", g_scale); return tmp;
    case U_FILTER: return g_filter == 0 ? ui_v_f0[L] : g_filter == 1 ? ui_v_f1[L] : g_filter == 2 ? ui_v_f2[L] : g_filter == 3 ? ui_v_f3[L] : ui_v_f4[L];
    case U_SMOOTH: return g_smooth ? ui_v_yes[L] : ui_v_no[L];
    case U_FPS:    return g_fps ? ui_v_yes[L] : ui_v_no[L];
    case U_FS:     return g_fs ? ui_v_yes[L] : ui_v_no[L];
    case U_PAD:    return g_pad ? ui_v_pad[L] : ui_v_kbd[L];
    case U_PAUSEI: return g_pause_inactive ? ui_v_yes[L] : ui_v_no[L];
    case U_SLOT:   slot_info(g_slot, tmp, L); return tmp;
    case U_AUTO:   slot_info(0, tmp, L); return tmp;
    case U_MUSVOL: SPRINTF(tmp, "%d", g_musvol); return tmp;
    case U_RENDER: return g_render == 3 ? "VULKAN" : g_render == 2 ? "OPENGL" : g_render ? "DIRECTDRAW" : "GDI";
    case U_INTS:   return g_ints ? ui_v_yes[L] : ui_v_no[L];
    case U_SCREEN: return g_screen == 1 ? ui_v_sc1[L] : g_screen == 2 ? ui_v_sc2[L] : ui_v_sc0[L];
    case U_B0: case U_B1: case U_B2: case U_B3: case U_B4: case U_B5: case U_B6:
        if (ui_wait == i - U_B0) return ui_v_press[L];
        return btn_name(pad_btn(i - U_B0), L, tmp);
    case U_LANG:   { unsigned l = (unsigned)*(int *)0x464570; return l < 5 ? ui_langs[l] : "?"; }
    }
    return 0;
}

/* zmiana wartosci: d = -1 / +1, 0 = zatwierdz */
static void ui_do(int d) {
    int i = PAGE_IT(ui_sel);
    switch (i) {
    case U_RESUME: if (!d) post(ID_UI_CLOSE); break;
    case U_GFX:    if (d >= 0) { ui_page = 1; ui_sel = 0; } break;
    case U_BACK:   if (d <= 0) { ui_sel = ui_page == 2 ? 3 : 1; ui_page = 0; } break;
    case U_PADB:   if (d >= 0) { ui_page = 2; ui_sel = 0; } break;
    case U_MUSVOL: if (d) { int v = g_musvol + (d < 0 ? -1 : 1); if (v < 0) v = 0; if (v > 10) v = 10; g_musvol = v; prof_set("MusicVolume", v); music_set_volume(v * 10); } break;
    case U_RENDER: post(ID_RGDI + (g_render + (d < 0 ? 3 : 1)) % 4); break;
    case U_INTS:   post(ID_INTS); break;
    case U_SCREEN: g_screen = (g_screen + (d < 0 ? 2 : 1)) % 3; prof_set("Screen", g_screen); break;
    case U_B0: case U_B1: case U_B2: case U_B3: case U_B4: case U_B5: case U_B6:
        if (!d) { ui_wait = i - U_B0; ui_wait_rel = 0; ui_wait_t = p_GetTickCount() + 5000; } break;
    case U_BDEF:   if (!d) { for (int k = 0; k < PB_N; k++) g_pb[k] = -1; pad_save(); osdm(M_PADDEF); } break;
    case U_AUTO:   if (!d) post(ID_UI_LOADA); break;
    case U_RATIO:  post(ID_43 + (G_WIDE + (d < 0 ? 2 : 1)) % 3); break;
    case U_SCALE:  { int s = g_scale + (d < 0 ? -1 : 1); if (s < 1) s = 4; if (s > 4) s = 1; post(ID_SCALE + s - 1); } break;
    case U_FILTER: { int f = (g_filter + (d < 0 ? 4 : 1)) % 5; post(ID_FILTER + f); } break;
    case U_SMOOTH: post(ID_SMOOTH); break;
    case U_FPS:    post(ID_FPS); break;
    case U_FS:     post(ID_FS); break;
    case U_PAD:    post(g_pad ? ID_CKBD : ID_CPAD); break;
    case U_PAUSEI: post(ID_PAUSEI); break;
    case U_LANG:   { int l = *(int *)0x464570 + (d < 0 ? -1 : 1); if (l < 0) l = 4; if (l > 4) l = 0; post(0x800f + l); } break;
    case U_SLOT:   { int s = g_slot + (d < 0 ? -1 : 1); if (s < 1) s = 4; if (s > 4) s = 1; post(ID_SLOT + s - 1); } break;
    case U_SAVE:   if (!d) post(ID_SAVE); break;
    case U_LOAD:   if (!d) post(ID_UI_LOAD); break;
    case U_KEYS:   if (!d) { post(ID_UI_CLOSE); post(ID_KEYS); } break;
    case U_QUIT:   if (!d) { post(ID_UI_CLOSE); post(0x8008); } break;
    }
}
static void ui_move(int d) { ui_sel = (ui_sel + d + PAGE_N) % PAGE_N; }
static void ui_cancel(void) { if (ui_wait >= 0) { ui_wait = -1; return; } if (ui_page) { ui_sel = ui_page == 2 ? 3 : 1; ui_page = 0; } else post(ID_UI_CLOSE); }

/* wolane w kazdej wyswietlanej klatce (box_present) */
void __cdecl lw_ui_draw(void) {
    if (game_lang() != menu_lang) menu_translate();
    /* pad: Start otwiera/zamyka, w menu krzyzak/galka + X/O */
    if (p_joyGetPosEx && g_pad) {
        struct { DWORD size, flags, x, y, z, r, u, v, buttons, bnum, pov, res1, res2; } j;
        fill(&j, 0, sizeof j); j.size = sizeof j; j.flags = 0xff;
        if (!joy_wait && !p_joyGetPosEx(0, &j)) {
            unsigned cross = pad_bit(0), circle = pad_bit(1), start = pad_bit(6);
            if (ui_wait >= 0) {   /* czekamy na przycisk do przypisania */
                if (!ui_wait_rel) { if (!j.buttons) ui_wait_rel = 1; }
                else if (j.buttons) {
                    int bi = 0; while (!(j.buttons & (1u << bi))) bi++;
                    for (int k = 0; k < PB_N; k++) if (k != ui_wait && pad_btn(k) == bi) g_pb[k] = pad_btn(ui_wait);   /* zamiana */
                    g_pb[ui_wait] = bi; ui_wait = -1; pad_save();
                    ui_prev = 0xffffffff;   /* nie traktuj tego wcisniecia jako akcji w menu */
                }
                if (ui_wait >= 0 && (int)(p_GetTickCount() - ui_wait_t) > 0) ui_wait = -1;
                goto draw;
            }
            unsigned st = 0;   /* bity: 1 gora 2 dol 4 lewo 8 prawo 16 X 32 O 64 Start */
            if (j.y < 16000) st |= 1;
            if (j.y > 49000) st |= 2;
            if (j.x < 16000) st |= 4;
            if (j.x > 49000) st |= 8;
            if (j.pov != 0xffff && j.pov <= 36000) {
                if (j.pov >= 31500 || j.pov <= 4500) st |= 1;
                if (j.pov >= 13500 && j.pov <= 22500) st |= 2;
                if (j.pov >= 22500 && j.pov <= 31500) st |= 4;
                if (j.pov >= 4500 && j.pov <= 13500) st |= 8;
            }
            if (j.buttons & cross) st |= 16;
            if (j.buttons & circle) st |= 32;
            if (j.buttons & start) st |= 64;
            unsigned edge = st & ~ui_prev, now = p_GetTickCount();
            if (edge & 15) ui_rep_t = now + 350;
            else if ((st & 15) && (int)(now - ui_rep_t) >= 0) { edge |= st & 15; ui_rep_t = now + 110; }
            ui_prev = st;
            if (edge & 64) post(g_ui_open ? ID_UI_CLOSE : ID_UI_OPEN);
            else if (g_ui_open) {
                if (edge & 1) ui_move(-1);
                if (edge & 2) ui_move(1);
                if (edge & 4) ui_do(-1);
                if (edge & 8) ui_do(1);
                if (edge & 16) ui_do(0);
                if (edge & 32) ui_cancel();
            }
        }
    }
draw:
    if (!g_ui_open) return;
    int L = *(int *)0x464570; if (L < 0 || L >= UI_NLANG) L = 0;
    int n = PAGE_N, lh = 12;
    int W = SCREEN_W, cols = 14, rows = (16 + n * lh + 4 + 15) / 16;
    int x0 = (W - cols * 16) / 2, y0 = (240 - rows * 16) / 2 + 4;
    int ty = y0 + 4;
    int hy = ty + 16 + ui_sel * lh;
    ui_box(x0, y0, cols, rows, hy - 6, hy + 6);
    char tmp[24];
    const char *title = ui_page == 2 ? ui_v_padt[L] : ui_page ? ui_v_gfx[L] : ui_v_title[L];
    int tl = 0; while (title[tl]) tl++;
    ui_text(x0 + (cols * 16 - tl * 8) / 2, ty, (const unsigned char *)title);
    for (int k = 0; k < n; k++) {
        int i = PAGE_IT(k), y = ty + 16 + k * lh;
        ui_text(x0 + 8, y, (const unsigned char *)ui_lab[L][i]);
        const char *v = ui_value(i, L, tmp);
        if (v) { int m = 0; while (v[m]) m++; ui_text(x0 + cols * 16 - 8 - m * 8, y, (const unsigned char *)v); }
    }
}

static void ui_open(void) {
    if (g_ui_open) return;
    g_ui_open = 1;
    ui_sel = 0;
    ui_page = 0;
    ui_paused_by_us = 0;
    if (!PAUSED) { PAUSE(); ui_paused_by_us = PAUSED; }
    lw_log("Menu w grze: otwarte (pauza %d)", ui_paused_by_us);
}
static void ui_close(void) {
    if (!g_ui_open) return;
    g_ui_open = 0;
    if (ui_paused_by_us && PAUSED) UNPAUSE();
    ui_paused_by_us = 0;
    pad_block = 1;
    fill(KEYS, 0, 0x100);
}
static int ui_key(int vk) {
    switch (vk) {
    case 0x26: ui_move(-1); return 1;              /* gora */
    case 0x28: ui_move(1); return 1;               /* dol */
    case 0x25: ui_do(-1); return 1;                /* lewo */
    case 0x27: ui_do(1); return 1;                 /* prawo */
    case 0x0d: case 0x20: ui_do(0); return 1;      /* Enter / spacja */
    case 0x1b: ui_cancel(); return 1;              /* Esc */
    case 0x70: post(ID_UI_CLOSE); return 1;        /* F1 */
    }
    return 0;
}

/* ================= menu ================= */
static void chk(unsigned id, int on) { p_CheckMenuItem(HMENU_G, id, on ? 8 : 0); }
static void menu_sync(void) {
    void *m = HMENU_G;
    if (!m || !p_CheckMenuRadioItem) return;
    p_CheckMenuRadioItem(m, ID_43, ID_1610, ID_43 + G_WIDE, 0);
    p_CheckMenuRadioItem(m, ID_SCALE, ID_SCALE + 3, ID_SCALE + g_scale - 1, 0);
    p_CheckMenuRadioItem(m, ID_FILTER, ID_FILTER + 4, ID_FILTER + g_filter, 0);
    p_CheckMenuRadioItem(m, ID_CKBD, ID_CPAD, ID_CKBD + g_pad, 0);
    p_CheckMenuRadioItem(m, ID_SLOT, ID_SLOT + 3, ID_SLOT + g_slot - 1, 0);
    p_CheckMenuRadioItem(m, ID_RGDI, ID_RVK, ID_RGDI + g_render, 0);
    chk(ID_INTS, g_ints);
    chk(ID_SMOOTH, g_smooth); chk(ID_FPS, g_fps); chk(ID_FS, g_fs); chk(ID_PAUSEI, g_pause_inactive);
}
/* gorny pasek menu w jezyku gry */
static int menu_lang = -1;
static void menu_translate(void) {
    void *m = HMENU_G;
    if (!m || !p_SetMenuItemInfoW || !p_GetSubMenu) return;
    int L = game_lang();
    if (L == menu_lang) return;
    menu_lang = L;
    for (int i = 0; i < MENU_N; i++) {
        struct { unsigned size, mask, type, state, id; void *sub, *bc, *bu; unsigned long data; const unsigned short *text; unsigned cch; void *bmp; } mi;
        fill(&mi, 0, sizeof mi);
        mi.size = sizeof mi; mi.mask = 0x40; /* MIIM_STRING */ mi.text = ui_menu_txt[L][i];
        if (ui_menu_key[i].kind == 'c') p_SetMenuItemInfoW(m, ui_menu_key[i].a, 0, &mi);
        else {
            void *parent = m; unsigned pos = ui_menu_key[i].a;
            if (ui_menu_key[i].depth == 2) { parent = p_GetSubMenu(m, ui_menu_key[i].a); pos = ui_menu_key[i].b; }
            if (parent) p_SetMenuItemInfoW(parent, pos, 1, &mi);
        }
    }
    if (p_DrawMenuBar && HWND_G && !g_fs) p_DrawMenuBar(HWND_G);
}
void __cdecl lw_menu_init(void) { menu_lang = -1; menu_translate(); menu_sync(); }

void __cdecl mod_command(int id) {
    if (id >= ID_43 && id <= ID_1610) set_wide(id - ID_43);
    else if (id >= ID_SCALE && id < ID_SCALE + 4) {
        g_scale = id - ID_SCALE + 1; prof_set("Scale", g_scale); lw_resize();
    } else if (id >= ID_FILTER && id < ID_FILTER + 5) { g_filter = id - ID_FILTER; prof_set("Filter", g_filter); }
    else if (id == ID_SMOOTH) { g_smooth ^= 1; prof_set("Smooth", g_smooth); }
    else if (id == ID_FPS) { g_fps ^= 1; prof_set("ShowFPS", g_fps); }
    else if (id == ID_FS) set_fs(!g_fs);
    else if (id == ID_KEYS) { g_props_page = 1; ((void (__fastcall *)(void *, int))0x40e2c0)((void *)0x469d70, 0); g_props_page = 0; }
    else if (id == ID_CKBD || id == ID_CPAD) {
        g_pad = id - ID_CKBD; prof_set("Gamepad", g_pad);
        osdm(g_pad ? M_CTRLPAD : M_CTRLKBD);
    } else if (id == ID_PAUSEI) { g_pause_inactive ^= 1; prof_set("PauseInactive", g_pause_inactive); }
    else if (id == ID_SAVE) save_state();
    else if (id == ID_LOADA) { if (g_ui_open) ui_close(); load_state_n(0); }
    else if (id == ID_LOAD) { if (g_ui_open) ui_close(); load_state(); }
    else if (id == ID_UI_LOAD) { ui_close(); load_state(); }
    else if (id == ID_UI_LOADA) { ui_close(); load_state_n(0); }
    else if (id >= ID_RGDI && id <= ID_RVK) { g_render = id - ID_RGDI; prof_set("Render", g_render); gpu_warned = 0; if (g_render != 2) gl_hide(); if (g_render != 3) vk_hide();
        osdm(M_RENDER, g_render == 3 ? L"Vulkan" : g_render == 2 ? L"OpenGL" : g_render ? L"DirectDraw" : L"GDI"); }
    else if (id == ID_INTS) { g_ints ^= 1; prof_set("IntScale", g_ints); }
    else if (id == ID_PADMENU) { ui_open(); ui_page = 2; ui_sel = 0; }
    else if (id == ID_UI_OPEN) ui_open();
    else if (id == ID_UI_CLOSE) ui_close();
    else if (id >= ID_SLOT && id < ID_SLOT + 4) {
        char t[32]; g_slot = id - ID_SLOT + 1; prof_set("Slot", g_slot);
        osdm(M_SLOT, g_slot);
    }
    menu_sync();
}

/* WM_KEYDOWN; 1 = obsluzone */
int __cdecl mod_key(int vk, unsigned lparam) {
    if (g_ui_open && ui_key(vk)) return 1;
    if (vk == 0x70) { if (!(lparam & 0x40000000)) post(ID_UI_OPEN); return 1; }   /* F1: menu w grze */
    if (vk == 0x0d) { if (!(lparam & 0x40000000)) post(ID_UI_OPEN); return 1; }   /* Enter: tez menu w grze */
    if (lparam & 0x40000000) return vk == 0x72 || vk == 0x73 || vk == 0x74 || vk == 0x78 || (vk >= 0x75 && vk <= 0x77) || (vk == 0x1b && g_fs_esc);
    switch (vk) {
    case 0x72: mod_command(ID_43 + (G_WIDE + 1) % 3); return 1;   /* F3: 4:3 -> 16:9 -> 16:10 */
    case 0x73: mod_command(ID_FS); return 1;                     /* F4 */
    case 0x74: mod_command(ID_SAVE); return 1;                   /* F5 */
    case 0x78: mod_command(ID_LOAD); return 1;                   /* F9 */
    case 0x75: case 0x76: case 0x77: return 1;                   /* stare F6-F8: wylaczone */
    case 0x1b: g_fs_esc = g_fs; if (g_fs) { set_fs(0); return 1; } return 0;     /* Esc: najpierw wyjdz z pelnego ekranu */
    }
    return 0;
}
void __cdecl lw_altenter(void) { set_fs(!g_fs); }

/* ================= start ================= */
static HANDLE mod(const char *n) {
    HANDLE h = I_GetModuleHandleA(n);
    if (!h && p_LoadLibraryA) h = p_LoadLibraryA(n);
    return h;
}
#define GP(dll, name) p_##name = (void *)I_GetProcAddress(dll, #name)

void __cdecl lw_init(void) {
    HANDLE k = I_GetModuleHandleA("KERNEL32.dll");
    GP(k, LoadLibraryA); GP(k, GetLocalTime); GP(k, IsBadReadPtr); GP(k, IsBadCodePtr); GP(k, VirtualAlloc); GP(k, ReadFile); GP(k, GetTickCount);
    HANDLE u = mod("USER32.dll"), g = mod("GDI32.dll"), w = mod("WINMM.dll");
    GP(u, GetDC); GP(u, ReleaseDC); GP(u, GetClientRect); GP(u, GetWindowRect); GP(u, SetWindowPos);
    GP(u, AdjustWindowRectEx); GP(u, GetWindowLongA); GP(u, SetWindowLongA); GP(u, SetMenu);
    GP(u, CheckMenuItem); GP(u, CheckMenuRadioItem); GP(u, MonitorFromWindow); GP(u, GetMonitorInfoA);
    GP(u, PostMessageA); GP(u, GetSubMenu); GP(u, SetMenuItemInfoW); p_wvsprintfW = (void *)I_GetProcAddress(u, "wvsprintfW"); GP(u, ClientToScreen); GP(u, GetSystemMetrics); GP(u, ShowCursor); GP(u, IsZoomed); GP(u, IsIconic); GP(u, GetActiveWindow); GP(u, DrawMenuBar);
    GP(g, StretchDIBits); GP(g, TextOutW); GP(g, SetStretchBltMode); GP(g, SetBrushOrgEx); GP(g, TextOutA);
    GP(g, SetBkMode); GP(g, SetTextColor); GP(g, SetBkColor); GP(g, PatBlt);
    GP(w, joyGetPosEx); GP(w, joyGetDevCapsA);

    G_WIDE = prof_get("Widescreen", -1);
    if (G_WIDE < 0 || G_WIDE > 2) {   /* pierwsze uruchomienie: proporcje wg ekranu (Steam Deck 1280x800 -> 16:10) */
        int cx = p_GetSystemMetrics ? p_GetSystemMetrics(0) : 0, cy = p_GetSystemMetrics ? p_GetSystemMetrics(1) : 0;
        G_WIDE = (cy > 0 && cx * 100 / cy >= 150 && cx * 100 / cy < 170) ? 2 : 1;
        lw_log("Pierwsze uruchomienie: ekran %dx%d -> tryb %d", cx, cy, G_WIDE);
    }
    G_D = SCREEN_W - 320;
    g_scale = prof_get("Scale", 2); if (g_scale < 1 || g_scale > 4) g_scale = 2;
    g_filter = prof_get("Filter", 0); if (g_filter < 0 || g_filter > 4) g_filter = 0;
    g_smooth = prof_get("Smooth", 0) & 1;
    g_fps = prof_get("ShowFPS", 0) & 1;
    g_pad = prof_get("Gamepad", 1) & 1;
    g_pause_inactive = prof_get("PauseInactive", 1) & 1;
    g_slot = prof_get("Slot", 1); if (g_slot < 1 || g_slot > 4) g_slot = 1;
    g_musvol = prof_get("MusicVolume", 10); if (g_musvol < 0 || g_musvol > 10) g_musvol = 10;
    g_render = prof_get("Render", 0); if (g_render < 0 || g_render > 3) g_render = 0;
    g_ints = prof_get("IntScale", 0) & 1;
    g_screen = prof_get("Screen", 0); if (g_screen < 0 || g_screen > 2) g_screen = 0;
    g_fs_start = prof_get("Fullscreen", 0) & 1;
    { char k[8]; for (int i = 0; i < PB_N; i++) { SPRINTF(k, "PadB%d", i); g_pb[i] = prof_get(k, -1); if (g_pb[i] < -1 || g_pb[i] > 31) g_pb[i] = -1; } }
    apply_table(G_WIDE);
    CLIENT_W = SCREEN_W * g_scale; CLIENT_H = 240 * g_scale;

    fb = p_VirtualAlloc(0, 424 * 240 * 4, 0x3000, 4);
    lut16 = p_VirtualAlloc(0, 65536 * 4, 0x3000, 4);
    ob = p_VirtualAlloc(0, 424 * 4 * 240 * 4 * 4, 0x3000, 4);
    ss_total = 0;
    for (int i = 0; i < SS_N; i++) ss_total += ss_ranges[i][1] - ss_ranges[i][0];
    ss_a = p_VirtualAlloc(0, ss_total, 0x3000, 4);
    ss_b = p_VirtualAlloc(0, ss_total, 0x3000, 4);
    ss_c = p_VirtualAlloc(0, ss_total, 0x3000, 4);
    lw_log("Ustawienia: skala %dx, filtr %d, wygladzanie %d, FPS %d, pad %d (joyGetPosEx %s), pauza w tle %d, slot %d, zapis stanu %u B",
           g_scale, g_filter, g_smooth, g_fps, g_pad, p_joyGetPosEx ? "ok" : "brak", g_pause_inactive, g_slot, ss_total);
}
