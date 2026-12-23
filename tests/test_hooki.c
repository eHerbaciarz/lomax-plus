/* Kod maszynowy z wydanej latki (patch/lomax-plus.bin), wykonywany naprawde: hooki i podmienione instrukcje */
#include "wspolne.h"
#include "hooki.h"   /* H_xxx: cele skokow odczytane z latki */
#define KAM 0x4f0000
typedef struct { unsigned eax, ebx, ecx, edx, esi, edi; } reg_t;
static unsigned cel, zap_esp;
/* wywolanie z ustawionymi rejestrami; stos[0] to pierwsze slowo za adresem powrotu */
static void wolaj(unsigned va, reg_t *r, unsigned *stos, int n) {
    static unsigned buf[64]; static reg_t *rp; memset(buf, 0, sizeof buf); if (stos) memcpy(buf + 8, stos, n * 4); cel = va; rp = r;
    unsigned *sp = buf + 8; static unsigned *spp; spp = sp;
    __asm__ volatile("pushal\n mov %%esp,%0\n mov %1,%%ebp\n mov %2,%%esp\n mov 0(%%ebp),%%eax\n mov 4(%%ebp),%%ebx\n mov 8(%%ebp),%%ecx\n mov 12(%%ebp),%%edx\n mov 16(%%ebp),%%esi\n mov 20(%%ebp),%%edi\n"
        "call *%3\n mov %1,%%ebp\n mov %%eax,0(%%ebp)\n mov %%ebx,4(%%ebp)\n mov %%ecx,8(%%ebp)\n mov %%edx,12(%%ebp)\n mov %%esi,16(%%ebp)\n mov %%edi,20(%%ebp)\n mov %0,%%esp\n popal\n"
        : "+m"(zap_esp) : "m"(rp), "m"(spp), "m"(cel) : "memory", "cc");
    if (stos) memcpy(stos, buf + 8, n * 4);
}
static void przed(void) {
    memset((void *)0x400000, 0, 0x1bc000); wczytaj_sekcje(); MEM(int, 0x5be800) = T_NR; MEM(int, 0x5be80c) = T_D; MEM(int, 0x498f1c) = KAM;
    DLA_TABELI(va, n, kol) memcpy((void *)va, kol + n * T_NR, n);
}
static void t_paralaksa(void) {
#if T_D == 0
    static const int x[] = {-50, 0, 1, 104, 640, 5000}, m[] = {0, 100, 640, 3000};
    for (int i = 0; i < 6; i++) for (int k = 0; k < 4; k++) {
        MEM(short, 0x4f1030) = (short)m[k]; reg_t r = {(unsigned)x[i], 1, 2, 3, 0x4f1000, 5}; wolaj(H_PARALAKSA, &r, 0, 0);
        ROWNE(MEM(int, 0x4f1004), x[i]); ROWNE(r.ebx, 0x64); ROWNE(r.eax, x[i]); ROWNE(r.ecx, 2); ROWNE(r.edx, 3); ROWNE(r.edi, 5);
    }
#else
    static const int m[] = {0, 50, T_D, T_D + 1, 200, 640, 3000, 20000};   /* zakres przewijania warstwy (szerokosc - 320) */
    for (int k = 0; k < ROZM(m); k++) for (int x = -60, pop = -1000; x <= m[k] + 40; x += 1 + m[k] / 500) {
        MEM(short, 0x4f1030) = (short)m[k]; reg_t r = {(unsigned)x, 1, 2, 3, 0x4f1000, 5}; wolaj(H_PARALAKSA, &r, 0, 0); int y = MEM(int, 0x4f1004);
        ROWNE(r.ebx, 0x64); ROWNE(r.edx, 3); ROWNE(r.esi, 0x4f1000); ROWNE(r.edi, 5);
        if (x <= 0 || m[k] <= T_D) { ROWNE(y, x); continue; }                  /* warstwa za waska na poprawke: jak w oryginale */
        if (x <= m[k]) SPR(y >= 0 && y + T_W <= m[k] + 320, "x=%d zakres=%d: widok %d..%d poza grafika warstwy", x, m[k], y, y + T_W);
        if (x == m[k]) ROWNE(y, m[k] - T_D);
        SPR(y >= pop, "x=%d zakres=%d: warstwa cofa sie z %d na %d", x, m[k], pop, y); pop = y;
    }
#endif
}
static void t_copyright(void) { MEM(int, 0x4f103c) = 90; reg_t r = {0x4f1000, 1, 2, 3, 4, 5}; wolaj(H_COPYRIGHT, &r, 0, 0); ROWNE(MEM(int, 0x4f101c), 0x41c460); ROWNE(MEM(int, 0x4f103c), 90 + T_D / 2); ROWNE(r.ecx, 2); }
static void t_obiekty_ekranowe(void) {
    static const int cam[] = {0, 1, 300, 8000}; static const unsigned fn[] = {0x42a370, 0x427940, 0x4245f0, 0x410000};
    for (int c = 0; c < 4; c++) for (int f = 0; f < 4; f++) for (int fl = 0; fl < 0x100; fl += 0x40) {
        MEM(int, KAM + 4) = cam[c]; MEM(int, 0x4f1058) = fl; MEM(unsigned, 0x4f1018) = fn[f];
        unsigned st[24]; for (int i = 0; i < 24; i++) st[i] = 1000 + i; st[(0x4c - 4) / 4] = 0x4f1000; unsigned przedt[24]; memcpy(przedt, st, sizeof st);
        reg_t r = {7, 1, 2, 3, 4, 5}; wolaj(H_OBIEKTY, &r, st, 24); ROWNE(r.eax, 0xffffff38); SPR(!memcmp(st, przedt, sizeof st), "cam %d: pozycja obiektu przesunieta", cam[c]);
    }
}
static void t_gracz(void) {   /* oryginal: mov eax,[eax+4]; sub ecx,eax */
    static const int cam[] = {0, 1, 500}; MEM(short, KAM + 0x30) = 1000;
    for (int c = 0; c < 3; c++) for (int x = -20; x < 900; x += 77) { MEM(int, KAM + 4) = cam[c]; MEM(int, 0x59f23c) = 111; reg_t r = {KAM, 1, (unsigned)x, 3, 4, 5}; wolaj(H_GRACZ, &r, 0, 0);
        ROWNE(r.eax, cam[c]); ROWNE(r.ecx, x - cam[c]); ROWNE(r.edx, 3); ROWNE(MEM(int, 0x59f23c), 111); }
}
static void t_kamera(void) {
    int n = 0; DLA_TABELI(va, dl, kol) if (va == 0x412105) { n = (int)dl; MEM(unsigned char, va + dl) = 0xc3; } SPR(n > 0, "brak kamery w tabeli");
    if (!n) return;
    static const int max[] = {T_D, T_D + 1, 320, 1000, 5000};
    for (int m = 0; m < 5; m++) for (int x = -300; x < 5400; x += 7) {
        MEM(short, KAM + 0x30) = (short)max[m]; MEM(int, KAM + 4) = x; reg_t r = {0, 1, 2, 3, 4, 5}; wolaj(0x412105, &r, 0, 0);
        int k = max[m] - T_D, ma = x < 0 ? 0 : x > k ? k : x; SPR(MEM(int, KAM + 4) == ma, "x=%d max=%d: jest %d, ma byc %d", x, max[m], MEM(int, KAM + 4), ma);
    }
}
#if T_D
static void t_kamera_waska(void) {       /* plansza wezsza niz ekran: na srodku, niezaleznie od gracza */
    DLA_TABELI(va, dl, kol) if (va == 0x412105) MEM(unsigned char, va + dl) = 0xc3;
    static const int k[][2] = {{0, -52}, {4, -50}, {50, -27}, {103, -1}, {104, 0}};
    for (int i = 0; i < 5; i++) for (int x = -100; x <= 200; x += 50) { MEM(short, KAM + 0x30) = (short)k[i][0]; MEM(int, KAM + 4) = x; reg_t r = {0, 1, 2, 3, 4, 5}; wolaj(0x412105, &r, 0, 0); ROWNE(MEM(int, KAM + 4), k[i][1]); }
}
static void t_gracz_waska(void) {        /* gracz nie wychodzi poza plansze: x 16..maxScroll+304, jak w 4:3 */
    static const int k[][2] = {{0, -52}, {50, -27}};
    for (int i = 0; i < 2; i++) for (int x = -40; x < 440; x += 8) {
        int p = k[i][0] + 304, ma = x < 16 ? 16 : x > p ? p : x; MEM(short, KAM + 0x30) = (short)k[i][0]; MEM(int, KAM + 4) = k[i][1]; MEM(int, 0x59f23c) = x;
        reg_t r = {KAM, 1, (unsigned)x, 3, 4, 5}; wolaj(H_GRACZ, &r, 0, 0); ROWNE(MEM(int, 0x59f23c), ma); ROWNE(MEM(short, 0x59f246), ma); ROWNE(r.edx, 3);
        SPR((int)r.ecx >= 16 && (int)r.ecx <= 304 + T_D, "x=%d: oryginalna granica gry nadpisze pozycje (%d)", x, (int)r.ecx);
    }
}
static void t_obiekty_waska(void) {      /* funkcja obiektu, flagi -> o ile w prawo przy kamerze -52 */
    static const struct { unsigned fn, fl; int o; } k[] = {{0x410000, 0x40, 52}, {0x410000, 0x80, 52}, {0x410000, 0, 0}, {0x42a370, 0x40, 0}, {0x427940, 0x40, 0}, {0x427eff, 0x40, 0}, {0x427f00, 0x40, 52}, {0x4245f0, 0x40, 104}};
    MEM(int, KAM + 4) = -52;
    for (int i = 0; i < ROZM(k); i++) {
        MEM(unsigned, 0x4f1058) = k[i].fl; MEM(unsigned, 0x4f1018) = k[i].fn; unsigned st[24] = {0}; st[(0x4c - 4) / 4] = 0x4f1000; st[(0x20 - 4) / 4] = 100;
        reg_t r = {7, 1, 2, 3, 4, 5}; wolaj(H_OBIEKTY, &r, st, 24); ROWNE(r.eax, 0xffffff38); SPR((short)st[(0x20 - 4) / 4] == 100 + k[i].o, "obiekt %#x: x=%d, ma byc %d", k[i].fn, (short)st[7], 100 + k[i].o);
    }
}
#endif
static void t_mnozenie(void) {
    static const struct { unsigned va; int rej; } k[] = {{0x40c3cf, 0}, {0x412330, 4}, {0x42401e, 5}, {0x42b8a7, 5}};
    for (int i = 0; i < 4; i++) for (int v = -40; v < 200; v += 13) { MEM(unsigned char, k[i].va + 6) = 0xc3; reg_t r = {0, 0, 0, 0, 0, 0}; ((unsigned *)&r)[k[i].rej] = (unsigned)v; wolaj(k[i].va, &r, 0, 0); ROWNE(r.eax, v * T_W); }
}
int main(void) {
    mapuj();
    TEST(t_paralaksa, "paralaksa: polozenie warstwy");
    TEST(t_copyright, "ekran tytulowy: napis Copyright");
    TEST(t_obiekty_ekranowe, "obiekty ekranowe (HUD, napisy) bez przesuniecia");
    TEST(t_gracz, "granica ruchu gracza: kamera na planszy");
    TEST(t_kamera, "kamera: zakres 0..prawy koniec planszy");
    TEST(t_mnozenie, "instrukcje x * szerokosc ekranu");
#if T_D
    TEST(t_kamera_waska, "waska plansza: kamera na srodku");
    TEST(t_gracz_waska, "waska plansza: granice ruchu gracza");
    TEST(t_obiekty_waska, "waska plansza: HUD, napisy i KREDYTY");
#endif
    return koniec();
}
