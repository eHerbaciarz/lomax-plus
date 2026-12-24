/* src/font.c: tekst, polskie litery, okienka podpowiedzi, skladanie okienek na obraz */
#include "wspolne.h"
#include "../src/font.c"

int g_port, g_screen, g_ui_used; void *g_ui_surf;
static void (*rys)(void);
void lw_ui_draw(void) { if (rys) rys(); }
void lw_log(const char *f, ...) { (void)f; }

#define BANK 0x510000
#define OKNO 0x520000
static struct { unsigned *d; int x, y; } a_rys[256]; static int a_rys_n, a_usun, a_wybor;
static int f_alpha(int *o) { return 0; }
static int f_setanim(int *o, int id) { a_wybor = id; return 0; }
static int f_upd(int *o) { return 0; }
static int f_bank(int *o) { return a_wybor == 0x43534554 ? BANK : OKNO; }
static void f_draw(void *d, unsigned fl, short x, short y) { if (a_rys_n < 256) { a_rys[a_rys_n].d = d; a_rys[a_rys_n].x = x; a_rys[a_rys_n++].y = y; } }
static void f_usun(int *o) { a_usun++; }
static unsigned f_set(const char *n) { return 0; }
static long STD d_create(void *t, unsigned char *sd, void **o, void *x) { *o = nowa(MEM(int, sd + 0xc), MEM(int, sd + 8), MEM(int, sd + 0x54), 0xf800, 0x7e0, 0x1f, 0); return 0; }
static unsigned *opis(int b, int i) { return (unsigned *)(b + i * 0x38 + 0x48); }
static void opisz(unsigned *d, surf_t *s) { d[5] = (unsigned)s; MEM(short, (char *)d + 0xc) = (short)s->w; MEM(short, (char *)d + 0xe) = (short)s->h; }
#define KLUCZ 0x1234
static surf_t *tyl; static int ob_[0x60];
static void przed(void) {
    static void *vt[32]; static struct { void **vt; } dd; vt[6] = d_create; dd.vt = vt;
    memset((void *)0x400000, 0, 0x1bc000); wczytaj_sekcje();
    skok(0x416920, f_alpha); skok(0x416110, f_setanim); skok(0x4163a0, f_upd); skok(0x416430, f_bank); skok(0x40a7b0, f_draw); skok(0x412b80, f_usun); skok(0x4162d0, f_set);
    DDRAW = &dd; MEM(int, 0x5be800) = T_NR; MEM(int, 0x498f1c) = 0x4f0000; MEM(int, 0x4777c8) = 0x530000;
    tyl = S565(T_W, T_H); memset(tyl->px, 0xff, tyl->pitch * tyl->h); BACKBUF = tyl;
    for (int i = 0; i < 48; i++) { surf_t *s = S565(16, 8); for (int k = 0; k < 128; k++) ((unsigned short *)s->px)[k] = KLUCZ;
        unsigned short *p = (unsigned short *)s->px; p[16 + 2] = 1; p[3] = 2; p[5] = 3; p[6] = 4; s->ck[0] = s->ck[1] = KLUCZ; opisz(opis(BANK, i), s); }
    for (int i = 0; i < 10; i++) opisz(opis(OKNO, i), S565(16, 16));
    memset(pl_src, 0, sizeof pl_src); memset(pl_surf, 0, sizeof pl_surf);
    memset(ob_, 0, sizeof ob_); a_rys_n = a_usun = blty_n = dq_n = 0; box_on = pbox_on = ui_on = 0; last_cset = last_win2 = 0; rys = 0; g_port = g_screen = 0; g_ui_surf = 0;
}
static void podpowiedz(int linii) {
    MEM(short, 0x4770b8) = 0; MEM(short, 0x4770ba) = (short)linii; char *s = (char *)0x530000; for (int i = 0; i < linii; i++) { strcpy(s, "ABC"); s += 4; }
    ob_[0xf] = 64; ob_[0x10] = 80;
}
static void t_litery(void) {
    text_draw(ob_, 40, 50, (const unsigned char *)"Az 09!");
    static const int g[] = {0, 25, 26, 35, '&'}, x[] = {40, 48, 64, 72, 80};
    ROWNE(a_rys_n, 5); for (int i = 0; i < 5; i++) { ROWNE(a_rys[i].d, opis(BANK, g[i])); ROWNE(a_rys[i].x, x[i]); ROWNE(a_rys[i].y, 46); }
}
static void t_polskie(void) {
    static const unsigned char s[] = "\xA5\xC6\xCA\xA3\xD1\xD3\x8C\x8F\xAF"; static const int h[] = {9, 10, 9, 8, 10, 10, 10, 10, 10}, dy[] = {0, -2, 0, 0, -2, -2, -2, -2, -2};
    text_draw(ob_, 0, 20, s); ROWNE(a_rys_n, 9);
    for (int i = 0; i < 9; i++) { char *d = (char *)a_rys[i].d; ROWNE(a_rys[i].x, 8 * i); ROWNE(MEM(short, d + 0xe), h[i]); ROWNE(MEM(short, d + 0x12), dy[i]); ROWNE(((surf_t *)a_rys[i].d[5])->ck[0], KLUCZ); }
    surf_t *a = (surf_t *)a_rys[1].d[5]; unsigned short *p = (unsigned short *)a->px; ROWNE(p[5], 1); ROWNE(p[6], 4); ROWNE(p[0], KLUCZ); ROWNE(p[3 * 16 + 2], 1);   /* kreska nad C, litera 2 px nizej */
    unsigned *b = a_rys[0].d; a_rys_n = 0; text_draw(ob_, 0, 20, (const unsigned char *)"\xB9"); ROWNE(a_rys[0].d, b);   /* male a z ogonkiem: ten sam glif, bez ponownego budowania */
}
static void t_dwukropek(void) { text_draw(ob_, 0, 20, (const unsigned char *)"4:3"); ROWNE(a_rys_n, 3); ROWNE(MEM(short, (char *)a_rys[1].d + 0xe), 12); ROWNE(MEM(short, (char *)a_rys[1].d + 0x12), -4); }
static void t_bez_przesuniecia(void) {   /* kamera na planszy: napisy ekranowe na oryginalnym miejscu */
    ob_[0x16] = 0x40; static const int cam[] = {0, 1, 500, 9000};
    for (int i = 0; i < 4; i++) { MEM(int, 0x4f0004) = cam[i]; a_rys_n = 0; text_draw(ob_, 100, 50, (const unsigned char *)"A"); ROWNE(a_rys[0].x, 100); }
}
#if T_D
static void t_waska_plansza(void) {      /* kamera < 0: plansza wezsza niz ekran stoi na srodku, napisy ekranowe razem z nia */
    MEM(int, 0x4f0004) = -52; text_draw(ob_, 100, 50, (const unsigned char *)"A"); ROWNE(a_rys[0].x, 100);     /* obiekt planszy: przesuwa go juz kamera */
    ob_[0x16] = 0x40; text_draw(ob_, 100, 50, (const unsigned char *)"A"); ROWNE(a_rys[1].x, 152);
    ob_[0x16] = 0x80; ob_[6] = 0x4245f0; text_draw(ob_, 100, 50, (const unsigned char *)"A"); ROWNE(a_rys[2].x, 204);   /* KREDYTY do prawej krawedzi */
}
static void t_podpowiedz_waska(void) {
    static const int fl[] = {0, 0x40, 0x80};
    for (int i = 0; i < 3; i++) for (int cam = -52; cam < 0; cam += 13) {
        przed(); podpowiedz(3); ob_[0x16] = fl[i]; MEM(int, 0x4f0004) = cam; hint_draw(ob_);
        SPR(a_rys[0].x == box_x0 + 8, "flagi %#x, kamera %d: tekst od x=%d, ramka od x=%d", fl[i], cam, a_rys[0].x, box_x0);
    }
}
#endif
static void t_podpowiedz(void) {
    static const int wiersze[] = {0, 1, 1, 2, 2, 3, 4}; 
    for (int n = 1; n <= 6; n++) {
        przed(); podpowiedz(n); hint_draw(ob_);
        ROWNE(box_on, 1); ROWNE(box_x0, 56 + T_HINT_DX); ROWNE(box_x1, 264 + T_HINT_DX); ROWNE(box_y0, 72); ROWNE(box_y1, 80 + 16 * wiersze[n] + 8); ROWNE(ob_[0xf], 64);
        ROWNE(a_rys_n, 3 * n); for (int k = 0; k < n; k++) { ROWNE(a_rys[3 * k].x, 64 + T_HINT_DX); if (k) ROWNE(a_rys[3 * k].y - a_rys[3 * k - 3].y, 10); }
        int gora = a_rys[0].y, dol = a_rys[3 * n - 1].y + 7; SPR(gora >= box_y0 && dol <= box_y1, "%d linii: tekst %d-%d, ramka %d-%d", n, gora, dol, box_y0, box_y1);
        SPR(box_x0 + box_x1 == T_W, "okienko nie jest na srodku: %d..%d", box_x0, box_x1);
    }
}
static void t_podpowiedz_warunki(void) {
    podpowiedz(2); ob_[0x22] = 3; hint_draw(ob_); hint_draw(ob_); ROWNE(a_rys_n, 0); hint_draw(ob_); ROWNE(a_rys_n, 6);
    a_rys_n = 0; ob_[0x20] = 1; hint_draw(ob_); ROWNE(a_usun, 1); ROWNE(a_rys_n, 0);
}
static void t_tekst_nad_tlem(void) {   /* od drugiej klatki tekst okienka idzie na wierzch przyciemnienia */
    podpowiedz(2); hint_draw(ob_); box_present(); a_rys_n = blty_n = 0;
    hint_draw(ob_); ROWNE(a_rys_n, 0); int ramka = 2 * 14 + 2 * 1; ROWNE(dq_n, 6 + ramka); box_present(); ROWNE(blty_n, 6 + ramka); ROWNE(dq_n, 0);
    text_draw(ob_, 10, 200, (const unsigned char *)"A"); ROWNE(a_rys_n, 1);   /* HUD poza okienkiem rysuje gra */
}
static void t_przyciemnienie(void) {
    podpowiedz(2); hint_draw(ob_); box_present(); unsigned short *p = (unsigned short *)tyl->px; int zle = 0;
    for (int y = 0; y < T_H; y++) for (int x = 0; x < T_W; x++) { int w = x >= 56 + T_HINT_DX && x < 264 + T_HINT_DX && y >= 72 && y < 104; unsigned ma = w ? (11 << 11 | 23 << 5 | 11) : 0xffff; zle += p[y * T_W + x] != ma; }
    ROWNE(zle, 0); ROWNE(tyl->lock, 0);
}
static void krawedzie(void) { unsigned *d = opis(OKNO, 0); defer(d, T_W - 6, 100); defer(d, -5, 100); defer(d, 100, T_H - 4); defer(d, 100, -3); defer(d, T_W, 10); defer(d, 10, T_H); defer(d, T_W - 16, T_H - 16); }
static void t_przycinanie(void) {
    rys = krawedzie; box_present(); static const int k[5][8] = {{T_W - 6, 100, T_W, 116, 0, 0, 6, 16}, {0, 100, 11, 116, 5, 0, 16, 16}, {100, T_H - 4, 116, T_H, 0, 0, 16, 4}, {100, 0, 116, 13, 0, 3, 16, 16}, {T_W - 16, T_H - 16, T_W, T_H, 0, 0, 16, 16}};
    ROWNE(blty_n, 5); for (int i = 0; i < 5; i++) for (int j = 0; j < 4; j++) { ROWNE(blty[i].d[j], k[i][j]); ROWNE(blty[i].s[j], k[i][4 + j]); }
}
static void t_3ds(void) {   /* port 3DS, dwa ekrany: okienko na dolnym (320x240), gorny nietkniety */
    surf_t *dol = S565(320, 240); g_port = 3; g_ui_surf = dol; podpowiedz(2); hint_draw(ob_); box_present();
    ROWNE(g_ui_used, 1); SPR(blty_n > 1 && blty[0].brak_d && blty[0].dst == dol, "brak czyszczenia dolnego ekranu"); ROWNE(tyl->blt, 0); ROWNE(blty[1].d[0], 48); ROWNE(((unsigned short *)tyl->px)[80 * T_W + 100], 0xffff);
}
static void t_mapa(void) {   /* mapa swiata: 186 linii grafiki; w trybach szerokich klatka zjezdza na dol, 4:3 i inne swiaty bez zmian */
    static unsigned char cam[0x100]; unsigned short *p = (unsigned short *)tyl->px;
    MEM(void *, 0x498f1c) = cam; MEM(short, cam + 0x42) = 1000; MEM(short, cam + 0xe) = 0; MEM(int, 0x4645c0) = 22;
    for (int swiat = 5; swiat <= 6; swiat++) {
        MEM(unsigned char, 0x46645a + 22 * 24) = swiat;
        for (int y = 0; y < T_H; y++) for (int x = 0; x < T_W; x++) p[y * T_W + x] = y < 186 ? y + 1 : 0;
        box_present(); int d = T_D && swiat == 6 ? 54 : 0, zle = 0;
        for (int y = 0; y < T_H; y++) for (int x = 0; x < T_W; x++) zle += p[y * T_W + x] != (y >= d && y - d < 186 ? y - d + 1 : 0);
        ROWNE(zle, 0);
    }
    MEM(short, cam + 0x42) = 1500; MEM(short, cam + 0xe) = 40; ROWNE(map_gap(), T_D ? 1 : 0);   /* poczatek sceny: mapa wypelnia ekran */
    MEM(void *, 0x498f1c) = 0; ROWNE(map_gap(), 0); ROWNE(tyl->lock, 0);
}
int main(void) {
    mapuj();
    TEST(t_litery, "font: litery, cyfry, odstep 8 px");
    TEST(t_polskie, "font: 9 polskich liter");
    TEST(t_dwukropek, "font: dwukropek");
    TEST(t_bez_przesuniecia, "napisy ekranowe bez przesuniecia, gdy kamera >= 0");
    TEST(t_podpowiedz, "podpowiedz: polozenie, srodek, odstep linii 10 px");
    TEST(t_podpowiedz_warunki, "podpowiedz: opoznienie i znikanie");
    TEST(t_tekst_nad_tlem, "podpowiedz: tekst nad przyciemnieniem");
    TEST(t_przyciemnienie, "podpowiedz: przyciemnia tylko okienko");
    TEST(t_przycinanie, "okienka przyciete do krawedzi obrazu");
    TEST(t_mapa, "mapa swiata: bez czarnego pasa na dole");
    TEST(t_3ds, "3DS: okienko na dolnym ekranie");
#if T_D
    TEST(t_waska_plansza, "waska plansza: napisy ekranowe przesuniete razem z nia");
    TEST(t_podpowiedz_waska, "waska plansza: tekst podpowiedzi zostaje w ramce");
#endif
    return koniec();
}
