/* src/mod.c: przelaczanie proporcji, okno, prezentacja klatki, filtry, klawisze, pad, menu, zapis stanu */
#include "wspolne.h"
#include "../src/mod.c"

/* ================= atrapy ================= */
static int a_cw, a_ch, a_ekr_w, a_ekr_h, a_menu, a_tick, a_zoom;
static RECT a_poz; static int a_poz_n; static unsigned a_poz_fl; static long a_styl;
static struct { int dx, dy, dw, dh, iw, ih, tryb; const void *img; int n; } a_dib;
static RECT a_pasy[8]; static int a_pasy_n;
static struct { int n, wynik, iw, ih, dx, dy, dw, dh, mode; } a_gl, a_vk;
static int a_rel, a_init, a_init_wynik, a_pauza, a_odpauza, a_glosnosc;
static struct { char k[24]; int v; } a_rej[64]; static int a_rej_n;
static unsigned a_post[64]; static int a_post_n;
static struct { char n[32]; unsigned char *d; unsigned len, poz; } a_plik[8];
static struct { DWORD size, flags, x, y, z, r, u, v, buttons, bnum, pov, res1, res2; } a_joy; static int a_joy_blad; static unsigned a_vid;
static struct { int x, y; char s[40]; } a_txt[64]; static int a_txt_n;
static struct { int x0, y0, cols, rows, h0, h1, n; } a_ramka;
static unsigned a_com[4]; static unsigned a_com_vt[4];

void lw_log(const char *f, ...) { (void)f; }
void lw_display_info(const char *w, int ok) { (void)w; (void)ok; }
void music_set_volume(int v) { a_glosnosc = v; }
void gl_hide(void) {} void vk_hide(void) {} HDC gl_dc(void) { return 0; }
int gl_present(HWND p, const unsigned *i, int iw, int ih, int dx, int dy, int dw, int dh, int cw, int ch, int sm, const char *t1, const unsigned short *t2, int mode) {
    a_gl.n++; a_gl.iw = iw; a_gl.ih = ih; a_gl.dx = dx; a_gl.dy = dy; a_gl.dw = dw; a_gl.dh = dh; a_gl.mode = mode; return a_gl.wynik; }
int vk_present(HWND p, const unsigned *i, int iw, int ih, int dx, int dy, int dw, int dh, int cw, int ch, int sm, const char *t1, const unsigned short *t2, int mode) {
    a_vk.n++; a_vk.iw = iw; a_vk.ih = ih; a_vk.dx = dx; a_vk.dy = dy; a_vk.dw = dw; a_vk.dh = dh; a_vk.mode = mode; return a_vk.wynik; }
int ui_box(int x0, int y0, int c, int r, int h0, int h1) { a_ramka.x0 = x0; a_ramka.y0 = y0; a_ramka.cols = c; a_ramka.rows = r; a_ramka.h0 = h0; a_ramka.h1 = h1; a_ramka.n++; return 1; }
int ui_text(int x, int y, const unsigned char *s) { if (a_txt_n < 64) { a_txt[a_txt_n].x = x; a_txt[a_txt_n].y = y; snprintf(a_txt[a_txt_n].s, 40, "%s", (const char *)s); a_txt_n++; } return 1; }

static int rej(const char *k, int d) { for (int i = 0; i < a_rej_n; i++) if (!strcmp(a_rej[i].k, k)) return a_rej[i].v; return d; }
static void rej_u(const char *k, int v) { for (int i = 0; i < a_rej_n; i++) if (!strcmp(a_rej[i].k, k)) { a_rej[i].v = v; return; } strcpy(a_rej[a_rej_n].k, k); a_rej[a_rej_n++].v = v; }
static int FAST f_gpi(void *t, int e, const char *s, const char *k, int d) { return rej(k, d); }
static int FAST f_wpi(void *t, int e, const char *s, const char *k, int v) { rej_u(k, v); return 1; }
static void f_release(int x) { a_rel++; }
static int f_init(HWND h, int x) { a_init++; return a_init_wynik; }
static void f_pauza(void) { a_pauza++; PAUSED = 1; }
static void f_odpauza(void) { a_odpauza++; PAUSED = 0; }

static BOOL STD w_zero(HWND h) { return a_zoom; }
static BOOL STD w_icon(HWND h) { return 0; }
static BOOL STD w_client(HWND h, RECT *r) { r->left = r->top = 0; r->right = a_cw; r->bottom = a_ch; return 1; }
static BOOL STD w_rect(HWND h, RECT *r) { r->left = 11; r->top = 22; r->right = 500; r->bottom = 400; return 1; }
static BOOL STD w_adj(RECT *r, DWORD st, BOOL menu, DWORD ex) { r->left -= 8; r->right += 8; r->top -= 31 + (menu ? 20 : 0); r->bottom += 8; return 1; }
static BOOL STD w_pos(HWND h, HWND a, int x, int y, int cx, int cy, unsigned f) { a_poz.left = x; a_poz.top = y; a_poz.right = cx; a_poz.bottom = cy; a_poz_fl = f; a_poz_n++; return 1; }
static long STD w_getl(HWND h, int i) { return a_styl; }
static long STD w_setl(HWND h, int i, long v) { long o = a_styl; a_styl = v; return o; }
static BOOL STD w_setmenu(HWND h, void *m) { a_menu = m != 0; return 1; }
static DWORD STD w_chk(void *m, unsigned a, unsigned b) { return 0; }
static int a_radio[0x100];
static BOOL STD w_radio(void *m, unsigned a, unsigned b, unsigned c, unsigned f) { a_radio[a & 0xff] = (int)c; return 1; }
static void *STD w_mon(HWND h, DWORD f) { return (void *)1; }
static BOOL STD w_moninfo(void *m, void *i) { RECT *r = (RECT *)((char *)i + 4); r->left = 0; r->top = 0; r->right = a_ekr_w; r->bottom = a_ekr_h; return 1; }
static int STD w_kursor(BOOL b) { return 0; }
static HDC STD g_getdc(HWND h) { return (HDC)5; }
static int STD g_reldc(HWND h, HDC d) { return 1; }
static int STD g_dib(HDC d, int dx, int dy, int dw, int dh, int sx, int sy, int sw, int sh, const void *b, const void *bi, unsigned u, DWORD rop) {
    a_dib.n++; a_dib.dx = dx; a_dib.dy = dy; a_dib.dw = dw; a_dib.dh = dh; a_dib.iw = sw; a_dib.ih = sh; a_dib.img = b; return sh; }
static int STD g_mode(HDC d, int m) { a_dib.tryb = m; return 0; }
static BOOL STD g_brush(HDC d, int x, int y, void *p) { return 1; }
static BOOL STD g_texta(HDC d, int x, int y, const char *s, int n) { return 1; }
static BOOL STD g_textw(HDC d, int x, int y, const unsigned short *s, int n) { return 1; }
static int STD g_bk(HDC d, int m) { return 0; }
static DWORD STD g_col(HDC d, DWORD m) { return 0; }
static BOOL STD g_pat(HDC d, int x, int y, int w, int h, DWORD r) { if (a_pasy_n < 8) { RECT q = {x, y, x + w, y + h}; a_pasy[a_pasy_n++] = q; } return 1; }
static BOOL STD w_post(HWND h, unsigned m, unsigned w, long l) { if (a_post_n < 64) a_post[a_post_n++] = w; return 1; }
static BOOL STD w_c2s(HWND h, void *p) { ((long *)p)[0] += 100; ((long *)p)[1] += 50; return 1; }
static int STD w_metr(int i) { return i ? a_ekr_h : a_ekr_w; }
static unsigned STD j_get(unsigned i, void *p) { if (a_joy_blad) return 167; memcpy(p, &a_joy, sizeof a_joy); return 0; }
static unsigned STD j_caps(unsigned i, void *p, unsigned n) { memset(p, 0, n); *(unsigned short *)p = (unsigned short)a_vid; return 0; }
static int STD u_fmtw(unsigned short *o, const unsigned short *f, void *ap) {
    char *a = ap; int n = 0;
    for (; *f; f++) {
        if (*f != '%') { o[n++] = *f; continue; }
        f++;
        if (*f == 'd') { char t[16]; sprintf(t, "%d", *(int *)a); for (char *c = t; *c; c++) o[n++] = (unsigned char)*c; }
        else if (*f == 's') for (const unsigned short *s = *(const unsigned short **)a; *s; s++) o[n++] = *s;
        a += 4;
    }
    o[n] = 0; return n;
}
static DWORD STD k_tick(void) { return (DWORD)a_tick; }
static void *STD k_alloc(void *p, DWORD n, DWORD a, DWORD b) { return calloc(1, n); }
static void STD k_czas(void *p) { unsigned short t[8] = {2026, 12, 4, 24, 18, 5, 0, 0}; memcpy(p, t, 16); }
static BOOL STD k_badr(const void *p, unsigned n) { unsigned v = (unsigned)p; return !((v >= (unsigned)a_com && v < (unsigned)(a_com + 4)) || (v >= (unsigned)a_com_vt && v < (unsigned)(a_com_vt + 4))); }
static BOOL STD k_badc(const void *p) { return 0; }
static int plik(const char *n, int nowy) {
    for (int i = 0; i < 8; i++) if (a_plik[i].n[0] && !strcmp(a_plik[i].n, n)) return i;
    if (nowy) for (int i = 0; i < 8; i++) if (!a_plik[i].n[0]) { strcpy(a_plik[i].n, n); return i; }
    return -1;
}
static HANDLE STD k_create(const char *n, DWORD acc, DWORD sh, void *s, DWORD disp, DWORD fl, HANDLE t) {
    int i = plik(n, disp == 2); if (i < 0) return (HANDLE)-1;
    if (disp == 2) a_plik[i].len = 0;
    a_plik[i].poz = 0; return (HANDLE)(i + 1);
}
static BOOL STD k_write(HANDLE h, const void *b, DWORD n, DWORD *w, void *o) { int i = (int)h - 1; a_plik[i].d = realloc(a_plik[i].d, a_plik[i].len + n); memcpy(a_plik[i].d + a_plik[i].len, b, n); a_plik[i].len += n; *w = n; return 1; }
static BOOL STD k_read(HANDLE h, void *b, DWORD n, DWORD *r, void *o) { int i = (int)h - 1; unsigned z = a_plik[i].len - a_plik[i].poz; if (n > z) n = z; memcpy(b, a_plik[i].d + a_plik[i].poz, n); a_plik[i].poz += n; *r = n; return 1; }
static BOOL STD k_close(HANDLE h) { return 1; }
static HANDLE STD k_modul(const char *n) { return (HANDLE)1; }
static void *STD k_proc(HANDLE h, const char *n) {
    static const struct { const char *n; void *f; } t[] = {
        {"VirtualAlloc", k_alloc}, {"ReadFile", k_read}, {"GetTickCount", k_tick}, {"GetDC", g_getdc}, {"ReleaseDC", g_reldc},
        {"GetClientRect", w_client}, {"GetWindowRect", w_rect}, {"SetWindowPos", w_pos}, {"AdjustWindowRectEx", w_adj}, {"GetWindowLongA", w_getl},
        {"SetWindowLongA", w_setl}, {"SetMenu", w_setmenu}, {"CheckMenuItem", w_chk}, {"CheckMenuRadioItem", w_radio}, {"MonitorFromWindow", w_mon},
        {"GetMonitorInfoA", w_moninfo}, {"ShowCursor", w_kursor}, {"IsZoomed", w_zero}, {"IsIconic", w_icon}, {"StretchDIBits", g_dib},
        {"SetStretchBltMode", g_mode}, {"SetBrushOrgEx", g_brush}, {"TextOutA", g_texta}, {"TextOutW", g_textw}, {"SetBkMode", g_bk},
        {"SetTextColor", g_col}, {"SetBkColor", g_col}, {"PatBlt", g_pat}, {"GetLocalTime", k_czas}, {"IsBadReadPtr", k_badr}, {"IsBadCodePtr", k_badc},
        {"ClientToScreen", w_c2s}, {"GetSystemMetrics", w_metr}, {"joyGetPosEx", j_get}, {"joyGetDevCapsA", j_caps}, {"PostMessageA", w_post}, {"wvsprintfW", u_fmtw}};
    for (int i = 0; i < ROZM(t); i++) if (!strcmp(t[i].n, n)) return t[i].f;
    return 0;
}

/* ================= stan poczatkowy ================= */
static surf_t *ekran;
static void atrapy(void) {
    skok(0x4578b6, f_gpi); skok(0x4551b7, f_wpi); skok(0x408520, f_release); skok(0x407930, f_init); skok(0x404a40, f_odpauza); skok(0x4049d0, f_pauza);
    I_CreateFileA = k_create; I_WriteFile = k_write; I_CloseHandle = k_close; I_GetModuleHandleA = k_modul; I_GetProcAddress = k_proc; SPRINTF = (wsprintf_t)sprintf;
}
static void przed(void) {
    memset((void *)0x400000, 0xcc, 0x1bc000);                /* smieci: widac kazdy zbedny zapis */
    wczytaj_sekcje();
    DLA_TABELI(va, n, kol) memcpy((void *)va, kol, n);       /* oryginalne bajty gry */
    atrapy();
    for (int i = 0; i < 8; i++) free(a_plik[i].d);
    memset(a_plik, 0, sizeof a_plik); a_rej_n = a_post_n = a_txt_n = a_pasy_n = a_poz_n = blty_n = 0;
    memset(&a_dib, 0, sizeof a_dib); memset(&a_gl, 0, sizeof a_gl); memset(&a_vk, 0, sizeof a_vk); memset(&a_ramka, 0, sizeof a_ramka);
    a_gl.wynik = a_vk.wynik = 1; a_init_wynik = 1; a_rel = a_init = a_pauza = a_odpauza = 0; a_menu = 1; a_tick = 100000; a_zoom = 0; a_styl = 0x10cf0000;
    a_ekr_w = 1920; a_ekr_h = 1080; a_cw = 2 * T_W; a_ch = 2 * T_H; a_joy_blad = 0; a_vid = 0x45e;
    memset(&a_joy, 0, sizeof a_joy); a_joy.x = a_joy.y = a_joy.r = 32768; a_joy.pov = 0xffff;
    WINDOWED = 1; USE_STRETCH = 0; HWND_G = (HWND)7; HMENU_G = (void *)8; PAUSED = 0; PRIMARY = 0; STRETCHBUF = 0; FPS_G = 60;
    *(void **)0x469a08 = 0; *(int *)0x464570 = 0; *(int *)0x498f1c = 0x4f0000; *(int *)0x59f1dc = 1;
    memset(KEYS, 0, 0x110); for (int i = 0; i < 13; i++) CONTROLS[i] = 0x20 + i;
    ekran = S565(T_W, T_H); BACKBUF = ekran;
    /* zmienne moda jak po starcie programu */
    osd_text[0] = 0; osd_until = 0; g_fs = g_fs_start = g_fs_esc = 0; saved_style = 0; g_ui_open = 0; ui_page = ui_sel = 0; ui_wait = -1; ui_prev = 0; pad_block = pad_known = pad_sony = joy_wait = 0;
    gpu_warned = 0; dd_surf = dd_owner = 0; lut_m[0] = lut_m[1] = lut_m[2] = 0; menu_lang = 0; g_port = 0; memset(si_cache, 0, sizeof si_cache); memset(si_t, 0, sizeof si_t);
    free(fb); free(ob); free(lut16); free(ss_a); free(ss_b); free(ss_c); fb = ob = lut16 = 0; ss_a = ss_b = ss_c = 0;
    rej_u("Widescreen", T_NR);
    lw_init();
}
static void pompa(void) { for (int i = 0; i < a_post_n; i++) if (a_post[i] >= 0x8020) mod_command((int)a_post[i]); a_post_n = 0; }
static int osd_jest(const char *s) { char b[96]; int i = 0; for (; osd_text[i] && i < 95; i++) b[i] = osd_text[i] < 0x80 ? (char)osd_text[i] : '?'; b[i] = 0; return strstr(b, s) != 0; }
static int tabela_ma(int k) { int zle = 0; DLA_TABELI(va, n, kol) zle += memcmp((void *)va, kol + n * k, n) != 0; return !zle; }

/* ================= start i przelaczanie ================= */
static void t_start(void) {
    ROWNE(G_WIDE, T_NR); ROWNE(G_D, T_D); ROWNE(SCREEN_W, T_W);
    ROWNE(CLIENT_W, 2 * T_W); ROWNE(CLIENT_H, 2 * T_H); SPR(tabela_ma(T_NR), "tabela nie ma wartosci " T_NAZWA);
}
static void t_start_nie_zmienia_wyboru(void) {
    static const int e[][2] = {{1280, 800}, {1920, 1080}, {1024, 768}, {3440, 1440}};
    for (int i = 0; i < 4; i++) { a_ekr_w = e[i][0]; a_ekr_h = e[i][1]; lw_init(); ROWNE(G_WIDE, T_NR); }
}
static void t_start_pierwszy(void) {
    static const int e[][3] = {{1280, 800, 2}, {1920, 1200, 2}, {1920, 1080, 1}, {1024, 768, 1}, {0, 0, 1}};
    for (int i = 0; i < 5; i++) { a_rej_n = 0; a_ekr_w = e[i][0]; a_ekr_h = e[i][1]; lw_init(); ROWNE(G_WIDE, e[i][2]); }
}
static void t_start_zle_ustawienia(void) {
    static const char *const k[] = {"Scale", "Filter", "Slot", "MusicVolume", "Render", "Screen", "PadB0"};
    for (int v = -5; v <= 999; v += 1004) {
        for (int i = 0; i < 7; i++) rej_u(k[i], v);
        lw_init();
        ROWNE(g_scale, 2); ROWNE(g_filter, 0); ROWNE(g_slot, 1); ROWNE(g_musvol, 10); ROWNE(g_render, 0); ROWNE(g_screen, 0); ROWNE(g_pb[0], -1);
    }
}
static unsigned char kopia[0x1bc000];
static void t_przelaczanie_wraca(void) {
    memcpy(kopia, (void *)0x400000, sizeof kopia);
    int inne = 0;
    for (int m = 0; m < 3; m++) {
        if (m == T_NR) continue;
        mod_command(ID_43 + m); ROWNE(G_WIDE, m); SPR(tabela_ma(m), "tryb %d: tabela niezastosowana", m); inne++;
        mod_command(ID_43 + T_NR); ROWNE(G_WIDE, T_NR); ROWNE(G_D, T_D);
        for (unsigned i = 0; i < sizeof kopia; i++) if (((unsigned char *)0x400000)[i] != kopia[i]) SPR(0, "bajt %#x zmieniony po powrocie z trybu %d", 0x400000 + i, m);
    }
    ROWNE(a_rel, 2 * inne); ROWNE(a_init, 2 * inne); ROWNE(rej("Widescreen", -1), T_NR);
}
static void t_przelaczanie_tylko_tabela(void) {
    static unsigned char wolno[0x1bc000]; memset(wolno, 0, sizeof wolno);
    DLA_TABELI(va, n, kol) memset(wolno + va - 0x400000, 1, n);
    memset(wolno + 0x61ce0, 1, 8);                            /* CLIENT_W/H - rozmiar okna */
    memcpy(kopia, (void *)0x400000, sizeof kopia);
    mod_command(ID_43 + T_NAST);
    for (unsigned i = 0; i < sizeof kopia; i++) if (((unsigned char *)0x400000)[i] != kopia[i] && !wolno[i]) SPR(0, "zapis poza tabela: %#x", 0x400000 + i);
}
static void t_f3(void) {
    ROWNE(mod_key(0x72, 0), 1); ROWNE(G_WIDE, T_NAST);
    ROWNE(mod_key(0x72, 0x40000000), 1); ROWNE(G_WIDE, T_NAST);   /* przytrzymany F3 nie przelacza dalej */
    mod_key(0x72, 0); mod_key(0x72, 0); ROWNE(G_WIDE, T_NR); ROWNE(a_radio[0x20], ID_43 + T_NR); SPR(osd_jest(T_NAZWA), "brak komunikatu");
}
static void t_ten_sam_tryb(void) { mod_command(ID_43 + T_NR); ROWNE(a_rel, 0); ROWNE(a_init, 0); }

/* ================= okno ================= */
static void t_skala_okna(void) {
    for (int s = 1; s <= 4; s++) {
        mod_command(ID_SCALE + s - 1);
        ROWNE(CLIENT_W, T_W * s); ROWNE(CLIENT_H, T_H * s);
        ROWNE(a_poz.right, T_W * s + 16); ROWNE(a_poz.bottom, T_H * s + 59);   /* + ramka, belka i menu z atrapy */
        ROWNE(rej("Scale", -1), s);
    }
}
static void t_pelny_ekran(void) {
    mod_key(0x73, 0); ROWNE(g_fs, 1); ROWNE(a_poz.right, 1920); ROWNE(a_poz.bottom, 1080); ROWNE(a_menu, 0); ROWNE(rej("Fullscreen", -1), 1);
    ROWNE(mod_key(0x1b, 0), 1); ROWNE(g_fs, 0); ROWNE(a_menu, 1); ROWNE(a_styl, 0x10cf0000); ROWNE(a_poz.right, 2 * T_W + 16); ROWNE(CLIENT_W, 2 * T_W);
    ROWNE(mod_key(0x1b, 0), 0);                              /* w oknie Esc zostaje dla gry */
}

/* ================= prezentacja klatki ================= */
static void t_prostokat(void) {
    for (int i = 0; i < ROZM(t_okna); i++) {
        const int *t = t_okna[i]; a_cw = t[0]; a_ch = t[1]; g_ints = t[2]; ROWNE(lw_present(), 1);
        SPR(a_dib.dx == t[3] && a_dib.dy == t[4] && a_dib.dw == t[5] && a_dib.dh == t[6], "okno %dx%d int=%d: jest %d,%d %dx%d", t[0], t[1], t[2], a_dib.dx, a_dib.dy, a_dib.dw, a_dib.dh);
        ROWNE(a_dib.iw, T_W); ROWNE(a_dib.ih, T_H);
    }
}
static void t_proporcje_kazde_okno(void) {
    for (int w = T_W; w <= 2600; w += 37) for (int h = T_H; h <= 1500; h += 29) for (int q = 0; q < 2; q++) {
        a_cw = w; a_ch = h; g_ints = q; a_dib.n = 0; if (!lw_present()) { SPR(w == T_W && h == T_H, "%dx%d: brak obrazu", w, h); continue; }
        int bl = a_dib.dw * T_H - a_dib.dh * T_W; if (bl < 0) bl = -bl;
        SPR(bl < T_W, "%dx%d: zle proporcje %dx%d", w, h, a_dib.dw, a_dib.dh);
        SPR(a_dib.dw <= w && a_dib.dh <= h && a_dib.dx == (w - a_dib.dw) / 2 && a_dib.dy == (h - a_dib.dh) / 2, "%dx%d: obraz poza oknem lub nie na srodku", w, h);
        if (q) SPR(a_dib.dw % T_W == 0 && a_dib.dh % T_H == 0, "%dx%d: nierowne piksele", w, h);
        else SPR(a_dib.dw == w || a_dib.dh == h, "%dx%d: obraz nie wypelnia okna", w, h);
    }
}
static void t_czarne_pasy(void) {
    static unsigned char m[1100][2000];
    for (int i = 0; i < ROZM(t_okna); i++) {
        a_cw = t_okna[i][0]; a_ch = t_okna[i][1]; g_ints = t_okna[i][2]; if (a_cw > 2000 || a_ch > 1100) continue;
        a_pasy_n = 0; lw_present(); memset(m, 0, sizeof m);
        for (int k = 0; k < a_pasy_n; k++) for (int y = a_pasy[k].top; y < a_pasy[k].bottom; y++) for (int x = a_pasy[k].left; x < a_pasy[k].right; x++) if (x >= 0 && y >= 0 && x < a_cw && y < a_ch) m[y][x] = 1;
        int zle = 0;
        for (int y = 0; y < a_ch; y++) for (int x = 0; x < a_cw; x++) { int ob_ = x >= a_dib.dx && x < a_dib.dx + a_dib.dw && y >= a_dib.dy && y < a_dib.dy + a_dib.dh; zle += ob_ == m[y][x]; }
        SPR(!zle, "okno %dx%d: %d px niezamalowanych albo pas na obrazie", a_cw, a_ch, zle);
    }
}
static void t_1x_rysuje_gra(void) {
    a_cw = T_W; a_ch = T_H; ROWNE(lw_present(), 0); ROWNE(a_dib.n, 0); ROWNE(ekran->lock, 0);
    int *op[] = {&g_filter, &g_smooth, &g_fps};
    for (int i = 0; i < 3; i++) { *op[i] = 1; ROWNE(lw_present(), 1); *op[i] = 0; }
    WINDOWED = 0; a_cw = 2 * T_W; ROWNE(lw_present(), 0);    /* stary tryb pelnoekranowy gry */
}
static void t_kolory(void) {
    unsigned short *p = (unsigned short *)ekran->px;
    p[0] = 0xffff; p[1] = 0xf800; p[2] = 0x07e0; p[3] = 0x001f; p[T_W - 1] = 0x8410; p[T_W * T_H - 1] = 0xffff;
    ROWNE(lw_present(), 1); ROWNE(ekran->lock, 0);
    ROWNE(fb[0], 0xffffff); ROWNE(fb[1], 0xff0000); ROWNE(fb[2], 0xff00); ROWNE(fb[3], 0xff); ROWNE(fb[T_W - 1], 0x848284); ROWNE(fb[T_W * T_H - 1], 0xffffff); ROWNE(fb[4], 0);
    surf_t *s = nowa(T_W, T_H, 16, 0x7c00, 0x3e0, 0x1f, 24); BACKBUF = s;   /* 555 i pitch wiekszy niz szerokosc */
    *(unsigned short *)(s->px + s->pitch) = 0x7fff; *(unsigned short *)(s->px + 2) = 0x7c00; lw_present(); ROWNE(fb[T_W], 0xffffff); ROWNE(fb[1], 0xff0000);
    s = nowa(T_W, T_H, 32, 0xff0000, 0xff00, 0xff, 0); BACKBUF = s; ((unsigned *)s->px)[T_W + 5] = 0x123456; lw_present(); ROWNE(fb[T_W + 5], 0x123456);
    s = nowa(T_W, T_H, 24, 0xff0000, 0xff00, 0xff, 0); BACKBUF = s; memcpy(s->px + 9, "\x56\x34\x12", 3); lw_present(); ROWNE(fb[3], 0x123456);
}
static long STD pal_get(void *t, DWORD a, DWORD b, DWORD n, unsigned char *e) { for (int i = 0; i < 256; i++) { e[i * 4] = (unsigned char)i; e[i * 4 + 1] = (unsigned char)(255 - i); e[i * 4 + 2] = 7; } return 0; }
static void t_paleta(void) {
    static void *vt[8]; static struct { void **vt; } p; vt[2] = s_zero1; vt[4] = pal_get; p.vt = vt;
    surf_t *s = nowa(T_W, T_H, 8, 0, 0, 0, 0); s->pal = &p; PRIMARY = s; BACKBUF = s; s->px[T_W - 1] = 200; lw_present();
    ROWNE(fb[T_W - 1], 0xc83707); ROWNE(fb[0], 0x00ff07);
}
static void t_bufor_innej_szerokosci(void) {
    surf_t *s = S565(424, 240); BACKBUF = s; for (int i = 0; i < 424 * 240; i++) ((unsigned short *)s->px)[i] = (i % 424) < T_W ? 0xffff : 0xf800;
    lw_present(); int zle = 0; for (int i = 0; i < T_W * T_H; i++) zle += fb[i] != 0xffffff; ROWNE(zle, 0);
    if (T_W < 424) ROWNE(fb[T_W * T_H], 0);                  /* nic za ostatnia linia */
}

/* ================= filtry ================= */
static void wzor(void) { for (int i = 0; i < T_W * T_H; i++) fb[i] = (unsigned)i * 2654435761u >> 8; }
static void t_ostre(void) {
    wzor(); g_filter = 4;
    for (int k = 1; k <= 6; k++) {
        int kk = k < 2 ? 2 : k > 4 ? 4 : k, zle = 0; run_filter(k); ROWNE(ow, T_W * kk); ROWNE(oh, T_H * kk);
        for (int y = 0; y < oh; y++) for (int x = 0; x < ow; x++) zle += ob[y * ow + x] != fb[y / kk * T_W + x / kk]; ROWNE(zle, 0);
    }
}
static void t_scale2x(void) {
    memset(fb, 0, T_W * T_H * 4); g_filter = 3; fb[10 * T_W + 10] = fb[11 * T_W + 11] = fb[10 * T_W + 50] = fb[11 * T_W + 49] = 0xffffff;    /* dwa ukosy */
    run_filter(2); ROWNE(ow, 2 * T_W); ROWNE(oh, 2 * T_H);
    ROWNE(ob[20 * ow + 20], 0xffffff); ROWNE(ob[21 * ow + 22], 0xffffff); ROWNE(ob[22 * ow + 21], 0xffffff);   /* wygladzone rogi ukosu */
    ROWNE(ob[21 * ow + 99], 0xffffff); ROWNE(ob[22 * ow + 100], 0xffffff);
    ROWNE(ob[20 * ow + 22], 0); ROWNE(ob[23 * ow + 20], 0);
    for (int i = 0; i < T_W * T_H; i++) fb[i] = 0x336699; run_filter(2); int zle = 0; for (int i = 0; i < ow * oh; i++) zle += ob[i] != 0x336699; ROWNE(zle, 0);
}
static void t_linie_crt(void) {
    for (int i = 0; i < T_W * T_H; i++) fb[i] = 0xffffff;
    for (int k = 2; k <= 4; k++) {
        g_filter = 1; run_filter(k); ROWNE(ow, T_W); ROWNE(oh, T_H * k); ROWNE(ob[0], 0xffffff); ROWNE(ob[(k - 1) * ow], 0x9f9f9f); ROWNE(ob[(T_H * k - 1) * ow + T_W - 1], 0x9f9f9f);
        g_filter = 2; run_filter(k); ROWNE(ow, T_W * k); ROWNE(oh, T_H * k); ROWNE(ob[0], 0xffafaf); ROWNE(ob[1], 0xafffaf); ROWNE(ob[2], 0xafafff); ROWNE(ob[(k - 1) * ow], 0x7f5757);
    }
}
static void t_filtr_prostokat(void) {   /* filtr nie zmienia polozenia obrazu w oknie */
    a_cw = t_okna[4][0]; a_ch = t_okna[4][1];
    for (int f = 0; f < 5; f++) { g_filter = f; lw_present(); ROWNE(a_dib.dx, t_okna[4][3]); ROWNE(a_dib.dw, t_okna[4][5]); ROWNE(a_dib.dh, t_okna[4][6]); ROWNE(a_dib.tryb, f == 4 ? 4 : 3); }
}

/* ================= rendery ================= */
static void t_gpu(void) {
    static const int tryb[5] = {0, 1, 2, 0, 3};
    a_cw = t_okna[4][0]; a_ch = t_okna[4][1];
    for (int f = 0; f < 5; f++) {
        g_filter = f; int k = f == 3 ? 2 : 1;                /* Scale2x liczy procesor */
        g_render = 2; ROWNE(lw_present(), 1); ROWNE(a_gl.iw, T_W * k); ROWNE(a_gl.ih, T_H * k); ROWNE(a_gl.dx, t_okna[4][3]); ROWNE(a_gl.dw, t_okna[4][5]); ROWNE(a_gl.mode, tryb[f]);
        g_render = 3; ROWNE(lw_present(), 1); ROWNE(a_vk.iw, T_W * k); ROWNE(a_vk.ih, T_H * k); ROWNE(a_vk.dx, t_okna[4][3]); ROWNE(a_vk.dw, t_okna[4][5]); ROWNE(a_vk.mode, tryb[f]);
    }
    ROWNE(a_dib.n, 0);
}
static void t_gpu_awaria(void) {
    g_render = 3; a_vk.wynik = 0; ROWNE(lw_present(), 1); ROWNE(a_dib.n, 1); ROWNE(a_dib.dw, 2 * T_W); SPR(osd_jest("Vulkan"), "brak komunikatu");
    osd_text[0] = 0; lw_present(); SPR(!osd_text[0], "komunikat ma byc tylko raz");
}
static long STD d_create(void *t, unsigned char *sd, void **o, void *x) { *o = nowa(MEM(int, sd + 0xc), MEM(int, sd + 8), 32, 0xff0000, 0xff00, 0xff, 0); return 0; }
static long STD d_vb(void *t, DWORD f, HANDLE h) { return 0; }
static void t_directdraw(void) {
    static void *vt[32]; static struct { void **vt; } dd; vt[6] = d_create; vt[22] = d_vb; dd.vt = vt; *(void **)0x469a08 = &dd;
    surf_t *pr = nowa(8, 8, 32, 0xff0000, 0xff00, 0xff, 0); PRIMARY = pr; g_render = 1; ((unsigned short *)ekran->px)[T_W - 1] = 0xffff;
    a_cw = t_okna[4][0]; a_ch = t_okna[4][1]; ROWNE(lw_present(), 1); ROWNE(a_dib.n, 0); ROWNE(blty[0].d[0], 100 + t_okna[4][3]); ROWNE(blty[0].d[2], 100 + t_okna[4][3] + t_okna[4][5]); ROWNE(blty[0].d[3], 50 + a_ch);
    ROWNE(blty[0].src->w, T_W); ROWNE(((unsigned *)blty[0].src->px)[T_W - 1], 0xffffff);
    ROWNE(blty_n, t_okna[4][3] ? 3 : 1);                     /* obraz + dwa pasy */
}

/* ================= menu w grze ================= */
static void t_menu_miejsce(void) {
    static const int stron[3] = {13, 9, 9};
    mod_command(ID_UI_OPEN); ROWNE(a_pauza, 1);
    for (int L = 0; L < 5; L++) for (int s = 0; s < 3; s++) for (int f = 0; f < 5; f++) {
        *(int *)0x464570 = L; ui_page = s; g_filter = f; g_musvol = 10; ui_sel = 0; a_txt_n = 0; g_render = f == 1 ? 1 : 0; pad_sony = f & 1; G_WIDE = T_NR; ui_wait = -1;
        lw_ui_draw(); ROWNE(a_ramka.x0, T_MENU_X0); ROWNE(a_ramka.cols, 14);
        SPR(a_ramka.y0 - 16 >= 0 && a_ramka.y0 + a_ramka.rows * 16 + 16 <= T_H, "ramka poza ekranem y0=%d rows=%d", a_ramka.y0, a_ramka.rows);
        int poz = 0;
        for (int i = 0; i < a_txt_n; i++) {
            int pr = a_txt[i].x + 8 * (int)strlen(a_txt[i].s);
            SPR(a_txt[i].x >= T_MENU_X0 && pr <= T_MENU_X0 + 224, "jezyk %d strona %d: \"%s\" wychodzi poza ramke", L, s, a_txt[i].s);
            if (a_txt[i].x == T_MENU_X0 + 8) { poz++; if (i + 1 < a_txt_n && a_txt[i + 1].y == a_txt[i].y) SPR(pr < a_txt[i + 1].x, "jezyk %d: \"%s\" nachodzi na \"%s\"", L, a_txt[i].s, a_txt[i + 1].s); }
        }
        ROWNE(poz, stron[s]);
    }
}
static void t_menu_proporcje(void) {
    mod_key(0x70, 0); pompa(); ROWNE(g_ui_open, 1);
    mod_key(0x28, 0); mod_key(0x0d, 0); ROWNE(ui_page, 1);    /* w dol, Enter: GRAFIKA */
    char t[24]; SPR(!strcmp(ui_value(U_RATIO, 0, t), T_NAZWA), "w menu jest %s", ui_value(U_RATIO, 0, t));
    ROWNE(PAGE_IT(ui_sel), U_RATIO);
    mod_key(0x27, 0); pompa(); ROWNE(G_WIDE, T_NAST); mod_key(0x25, 0); pompa(); ROWNE(G_WIDE, T_NR);
    mod_key(0x1b, 0); ROWNE(ui_page, 0); mod_key(0x1b, 0); pompa(); ROWNE(g_ui_open, 0); ROWNE(PAUSED, 0); ROWNE(a_odpauza, 1);
}
static void t_menu_pauza_gracza(void) { PAUSED = 1; mod_command(ID_UI_OPEN); mod_command(ID_UI_CLOSE); ROWNE(PAUSED, 1); ROWNE(a_odpauza, 0); }
static void t_menu_opcje(void) {
    mod_command(ID_UI_OPEN); ui_page = 1;
    ui_sel = 1; for (int i = 0; i < 4; i++) { ui_do(1); pompa(); } ROWNE(g_scale, 2); ui_do(-1); pompa(); ROWNE(g_scale, 1); ui_do(-1); pompa(); ROWNE(g_scale, 4);
    ui_sel = 3; for (int i = 0; i < 5; i++) { ROWNE(g_filter, i); ui_do(1); pompa(); } ROWNE(g_filter, 0); ui_do(-1); pompa(); ROWNE(g_filter, 4);
    ui_page = 0; ui_sel = 5; for (int i = 0; i < 12; i++) ui_do(-1); ROWNE(g_musvol, 0); ROWNE(a_glosnosc, 0); for (int i = 0; i < 12; i++) ui_do(1); ROWNE(g_musvol, 10); ROWNE(a_glosnosc, 100);
    ui_sel = 6; a_post_n = 0; ui_do(-1); ROWNE(a_post[0], 0x8013); *(int *)0x464570 = 4; ui_do(1); ROWNE(a_post[1], 0x800f);   /* jezyk: Polski <-> Espanol */
}

/* ================= pad ================= */
static int wcisniete(int c) { return KEYS[CONTROLS[c]] >> 7; }
static void pad_test(unsigned btn, int ctl) { memset(KEYS, 0, 0x110); a_joy.buttons = btn; lw_input_post(); for (int i = 0; i < 13; i++) SPR(wcisniete(i) == (i == ctl), "przycisk %#x: akcja %d = %d", btn, i, wcisniete(i)); a_joy.buttons = 0; }
static void t_pad_xbox(void) { static const int k[6][2] = {{0, 4}, {1, 5}, {2, 6}, {3, 9}, {5, 8}, {6, 7}}; for (int i = 0; i < 6; i++) pad_test(1u << k[i][0], k[i][1]); }
static void t_pad_sony(void) { a_vid = 0x54c; static const int k[6][2] = {{1, 4}, {2, 5}, {0, 6}, {3, 9}, {5, 8}, {8, 7}}; for (int i = 0; i < 6; i++) pad_test(1u << k[i][0], k[i][1]); }
static void t_pad_kierunki(void) {
    static const struct { DWORD x, y, pov; int l, r, u, d; } k[] = {{0, 32768, 0xffff, 1, 0, 0, 0}, {65535, 32768, 0xffff, 0, 1, 0, 0}, {32768, 0, 0xffff, 0, 0, 1, 0}, {32768, 65535, 0xffff, 0, 0, 0, 1},
        {32768, 32768, 0, 0, 0, 1, 0}, {32768, 32768, 9000, 0, 1, 0, 0}, {32768, 32768, 18000, 0, 0, 0, 1}, {32768, 32768, 27000, 1, 0, 0, 0}, {32768, 32768, 4500, 0, 1, 1, 0}, {32768, 32768, 0xffff, 0, 0, 0, 0}};
    for (int i = 0; i < ROZM(k); i++) { memset(KEYS, 0, 0x110); a_joy.x = k[i].x; a_joy.y = k[i].y; a_joy.pov = k[i].pov; lw_input_post();
        SPR(wcisniete(0) == k[i].l && wcisniete(1) == k[i].r && wcisniete(2) == k[i].u && wcisniete(3) == k[i].d, "przypadek %d", i); }
}
static void t_pad_menu_blokuje(void) {
    mod_command(ID_UI_OPEN); a_joy.buttons = 1; lw_input_post(); ROWNE(wcisniete(4), 0);
    mod_command(ID_UI_CLOSE); lw_input_post(); ROWNE(wcisniete(4), 0);   /* X trzymany po zamknieciu menu nie robi skoku */
    a_joy.buttons = 0; lw_input_post(); a_joy.buttons = 1; lw_input_post(); ROWNE(wcisniete(4), 1);
}

/* ================= zapis stanu ================= */
static unsigned char *POLE = (unsigned char *)0x4a5000;       /* dowolne miejsce w zakresie danych planszy */
static void t_stan_zapis_odczyt(void) {
    memcpy(POLE, "Lomax", 6); mod_key(0x74, 0); SPR(osd_jest("Zapisano stan 1"), "brak komunikatu"); ROWNE(a_plik[0].len, 120 + ss_total); ROWNE(MEM(int, a_plik[0].d + 12), T_NR);
    memcpy(POLE, "xxxxx", 6); mod_key(0x78, 0); SPR(!memcmp(POLE, "Lomax", 6), "stan nie wrocil"); ROWNE(a_rel, 1); ROWNE(a_init, 1); SPR(osd_jest("Wczytano stan 1"), "brak komunikatu");
    ROWNE(G_WIDE, T_NR); SPR(tabela_ma(T_NR), "tabela " T_NAZWA " zepsuta");
}
static void t_stan_odmowy(void) {
    memcpy(POLE, "aaaaa", 6); mod_key(0x78, 0); SPR(osd_jest("Brak zapisu"), "pusty slot");
    mod_key(0x74, 0); memcpy(POLE, "bbbbb", 6);
    MEM(unsigned, 0x49b880 + 0x18) ^= 1; mod_key(0x78, 0); SPR(osd_jest("z innej planszy"), "inna plansza"); MEM(unsigned, 0x49b880 + 0x18) ^= 1;
    unsigned len = a_plik[0].len; a_plik[0].len = len - 1; mod_key(0x78, 0); SPR(osd_jest("stary plik"), "uciety plik"); a_plik[0].len = len;
    a_plik[0].d[4] = 1; mod_key(0x78, 0); SPR(osd_jest("stary plik"), "stara wersja"); a_plik[0].d[4] = 2;
    MEM(int, 0x59f1dc) = 0; mod_key(0x78, 0); SPR(osd_jest("Wczytanie stanu niedost"), "poza plansza"); ROWNE(a_rel, 0);
    SPR(!memcmp(POLE, "bbbbb", 6), "odmowa nie moze zmienic gry");
}
static void t_stan_obiekty_systemowe(void) {
    unsigned *w = (unsigned *)POLE; *w = 0x11111111; mod_key(0x74, 0);
    a_com[0] = (unsigned)a_com_vt; a_com_vt[0] = 0x70000000; *w = (unsigned)a_com; mod_key(0x78, 0); ROWNE(*w, a_com);   /* wskaznik DirectDraw z tej sesji zostaje */
}
static void t_stan_sloty(void) {
    char o[24]; for (int s = 1; s <= 4; s++) { mod_command(ID_SLOT + s - 1); mod_key(0x74, 0); } ROWNE(plik("SAVESTATE_4.LMX", 0), 3);
    slot_info(3, o, 0); SPR(!strcmp(o, "3 24.12 18:05"), "jest \"%s\"", o); slot_info(0, o, 0); SPR(!strcmp(o, "PUSTY"), "jest \"%s\"", o);
    lw_on_exit(); SPR(plik("SAVESTATE_AUTO.LMX", 0) >= 0, "brak autozapisu"); slot_info(0, o, 0); a_tick += 1001; slot_info(0, o, 0); SPR(!strcmp(o, "24.12 18:05"), "jest \"%s\"", o);
}
static void t_stan_z_innego_trybu(void) {
    for (int m = 0; m < 3; m++) {
        if (m == T_NR) continue;
        mod_command(ID_43 + m); mod_key(0x74, 0); mod_command(ID_43 + T_NR); mod_key(0x78, 0); ROWNE(G_WIDE, T_NR);
        DLA_TABELI(va, n, kol) SPR(!memcmp((void *)va, kol + n * T_NR, n), "zapis z trybu %d: pod %#x zostala wartosc z tamtego trybu", m, va);
    }
}

int main(void) {
    mapuj();
    TEST(t_start, "start: tryb, szerokosc i okno");
    TEST(t_start_nie_zmienia_wyboru, "start: zapamietany tryb nie zalezy od monitora");
    TEST(t_start_pierwszy, "start: pierwszy raz dobiera tryb wg monitora");
    TEST(t_start_zle_ustawienia, "start: zle wartosci w rejestrze -> domyslne");
    TEST(t_przelaczanie_wraca, "przelaczanie: powrot do trybu odtwarza kazdy bajt gry");
    TEST(t_przelaczanie_tylko_tabela, "przelaczanie: zapisuje tylko miejsca z tabeli");
    TEST(t_f3, "F3: pelny cykl trybow");
    TEST(t_ten_sam_tryb, "wybor aktualnego trybu nie resetuje ekranu");
    TEST(t_skala_okna, "okno: skala 1x-4x");
    TEST(t_pelny_ekran, "okno: pelny ekran i powrot (F4, Esc)");
    TEST(t_prostokat, "obraz: polozenie dla typowych rozdzielczosci");
    TEST(t_proporcje_kazde_okno, "obraz: proporcje i srodek w dowolnym oknie");
    TEST(t_czarne_pasy, "obraz: czarne pasy dokladnie wokol obrazu");
    TEST(t_1x_rysuje_gra, "obraz: 1x bez opcji rysuje oryginalna gra");
    TEST(t_kolory, "obraz: kolory 16/24/32 bit i prawa krawedz");
    TEST(t_paleta, "obraz: paleta 8 bit");
    TEST(t_bufor_innej_szerokosci, "obraz: szerszy bufor jest przyciety");
    TEST(t_ostre, "filtr Ostre");
    TEST(t_scale2x, "filtr Scale2x");
    TEST(t_linie_crt, "filtry Linie i CRT");
    TEST(t_filtr_prostokat, "filtry nie przesuwaja obrazu");
    TEST(t_gpu, "OpenGL/Vulkan: rozmiar, polozenie, numer filtra");
    TEST(t_gpu_awaria, "OpenGL/Vulkan: awaria -> GDI i jeden komunikat");
    TEST(t_directdraw, "DirectDraw: polozenie i pasy");
    TEST(t_menu_miejsce, "menu: miesci sie na ekranie, 5 jezykow, 3 strony");
    TEST(t_menu_proporcje, "menu: zmiana proporcji i zamykanie");
    TEST(t_menu_pauza_gracza, "menu: nie zdejmuje pauzy wlaczonej wczesniej");
    TEST(t_menu_opcje, "menu: skala, filtr i glosnosc");
    TEST(t_pad_xbox, "pad Xbox: przyciski");
    TEST(t_pad_sony, "pad PlayStation: przyciski");
    TEST(t_pad_kierunki, "pad: galka i krzyzak");
    TEST(t_pad_menu_blokuje, "pad: menu blokuje sterowanie gra");
    TEST(t_stan_zapis_odczyt, "stan: zapis i odczyt");
    TEST(t_stan_odmowy, "stan: brak pliku, inna plansza, uszkodzony plik");
    TEST(t_stan_obiekty_systemowe, "stan: wskazniki DirectX z tej sesji zostaja");
    TEST(t_stan_sloty, "stan: sloty 1-4, autozapis, data");
    TEST(t_stan_z_innego_trybu, "stan: zapis z innych proporcji nie psuje obrazu");
    return koniec();
}
