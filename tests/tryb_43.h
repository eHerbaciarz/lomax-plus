/* Wzorce dla trybu 4:3 (oryginal, 320x240). Testy C nie maja w sobie zadnych liczb zaleznych od
 * proporcji - wszystko bierze sie stad, wiec 16:9 to nowy plik tryb_169.h, a nie nowe testy.
 * Liczby sa wpisane recznie (nie liczone wzorem z mod.c), zeby test nie powtarzal bledu z kodu. */
#define T_NAZWA      "4:3"
#define T_NR         0            /* G_WIDE */
#define T_W          320
#define T_H          240
#define T_D          0            /* SCREEN_W - 320 */
#define T_NAST       1            /* tryb po F3 */
#define T_MENU_X0    48           /* lewa krawedz menu w grze (14 pol po 16 px) */
#define T_HINT_DX    0            /* przesuniecie okienka podpowiedzi */

/* okno klienta -> obraz: cw, ch, rowne piksele, dx, dy, dw, dh */
static const int t_okna[][7] = {
    { 640,  480, 0,    0,   0,  640,  480},
    { 960,  720, 0,    0,   0,  960,  720},
    {1280,  960, 0,    0,   0, 1280,  960},
    {1280,  720, 0,  160,   0,  960,  720},   /* ekran 16:9: pasy po bokach */
    {1920, 1080, 0,  240,   0, 1440, 1080},
    {2560, 1440, 0,  320,   0, 1920, 1440},
    {1280,  800, 0,  107,   0, 1066,  800},   /* Steam Deck */
    { 600,  480, 0,    0,  15,  600,  450},   /* okno wezsze niz 4:3: pasy gora/dol */
    {1920, 1080, 1,  320,  60, 1280,  960},   /* rowne piksele: 4x */
    {1280,  720, 1,  160,   0,  960,  720},   /* 3x */
    { 700,  500, 1,   30,  10,  640,  480},   /* 2x */
};
