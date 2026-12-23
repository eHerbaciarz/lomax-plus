/* Wzorce dla trybu 16:9 (424x240). Liczby wpisane recznie - opis w tryb_43.h. */
#define T_NAZWA      "16:9"
#define T_NR         1
#define T_W          424
#define T_H          240
#define T_D          104
#define T_NAST       2            /* F3: 16:9 -> 16:10 */
#define T_MENU_X0    100
#define T_HINT_DX    52

/* okno klienta -> obraz: cw, ch, rowne piksele, dx, dy, dw, dh */
static const int t_okna[][7] = {
    { 848,  480, 0,    0,   0,  848,  480},
    {1272,  720, 0,    0,   0, 1272,  720},
    {1696,  960, 0,    0,   0, 1696,  960},
    {1280,  720, 0,    4,   0, 1272,  720},   /* 424:240 to nie rowno 16:9 - zostaja waskie pasy */
    {1920, 1080, 0,    6,   0, 1908, 1080},
    {2560, 1440, 0,    8,   0, 2544, 1440},
    {3440, 1440, 0,  448,   0, 2544, 1440},   /* 21:9 */
    {1280,  800, 0,    0,  38, 1280,  724},   /* Steam Deck */
    {1280,  960, 0,    0, 118, 1280,  724},   /* monitor 4:3: pasy gora/dol */
    { 640,  480, 0,    0,  59,  640,  362},
    {1920, 1080, 1,  112,  60, 1696,  960},   /* rowne piksele: 4x */
    {1280,  720, 1,    4,   0, 1272,  720},   /* 3x */
    { 700,  500, 1,  138, 130,  424,  240},   /* 1x */
};
