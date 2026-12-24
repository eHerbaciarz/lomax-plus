/* Lomax: rysowanie tekstu z polskimi znakami (CP1250) - Herbaciarz
 *
 * Font gry (bank 'CSET') ma tylko A-Z, 0-9 i interpunkcje; kazdy glif to
 * osobna powierzchnia DirectDraw 16x8 (litera w wierszach 0-6, wiersz 7 pusty).
 * Polskie litery tworzymy w locie: nowa powierzchnia 16x10 (kreska/kropka
 * w 2 wierszach nad litera, rysowana 2 px wyzej) albo 16x9 (ogonek pod
 * litera), kolory pobrane z glifu 'A', wiec dziala w 8/16/32 bpp.
 */
typedef int (__cdecl *fi_t)(int *);
typedef int (__cdecl *fii_t)(int *, int);
typedef void (__cdecl *draw_t)(void *, unsigned, short, short);
typedef long (__stdcall *getdesc_t)(void *, void *);
typedef long (__stdcall *lock_t)(void *, void *, void *, unsigned, void *);
typedef long (__stdcall *unlock_t)(void *, void *);
typedef long (__stdcall *ck_t)(void *, unsigned, void *);
typedef long (__stdcall *create_t)(void *, void *, void **, void *);
typedef unsigned long (__stdcall *rel_t)(void *);

#define F_ALPHA   ((fi_t)0x416920)
#define F_SETANIM ((fii_t)0x416110)
#define F_ANIMUPD ((fi_t)0x4163a0)
#define F_BANK    ((fi_t)0x416430)
#define F_DRAW    ((draw_t)0x40a7b0)
#define FLAGS_G   (*(unsigned *)0x59f1e8)
#define DDRAW     (*(void **)0x469a08)
#define SKIPDRAW2 (*(int *)0x461c8c)
int in_box(int x, int y);
int last_cset, last_win2;
void text_defer(void *d, short x, short y);

void __cdecl lw_log(const char *fmt, ...);
#define VT(o, off) ((*(void ***)(o))[(off) / 4])

enum { P_A, P_C, P_E, P_L, P_N, P_O, P_S, P_Z, P_ZD, P_COLON, NPL };
static const char pl_base[NPL] = {'A', 'C', 'E', 'L', 'N', 'O', 'S', 'Z', 'Z', '.'};
/* typ: 1 kreska, 2 ogonek, 3 kropka, 4 przekreslenie, 5 dwukropek (kropka powielona wyzej) */
static const char pl_type[NPL] = {2, 1, 2, 4, 1, 1, 1, 1, 3, 5};
static int glyph(int c);
#define BASE_GI(i) glyph(pl_base[i])

static unsigned pl_desc[NPL][14];
static void *pl_src[NPL];     /* powierzchnia glifu bazowego, z ktorej zrobiono kopie */
static void *pl_surf[NPL];

static int glyph(int c) {
    if (c >= '0' && c <= '9') return c - 0x16;
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a';
    switch (c) {
    case '!': return '&'; case '\'': return '*'; case '(': return '+';
    case ')': return ','; case '+': return '('; case ',': return '%';
    case '-': return ')'; case '.': return '$'; case '/': return '-';
    case '?': return '\'';
    }
    return -1;
}

static int polish(int c) {
    switch (c) {
    case 0xA5: case 0xB9: return P_A;
    case 0xC6: case 0xE6: return P_C;
    case 0xCA: case 0xEA: return P_E;
    case 0xA3: case 0xB3: return P_L;
    case 0xD1: case 0xF1: return P_N;
    case 0xD3: case 0xF3: return P_O;
    case 0x8C: case 0x9C: return P_S;
    case 0x8F: case 0x9F: return P_Z;
    case 0xAF: case 0xBF: return P_ZD;
    case ':': return P_COLON;
    }
    return -1;
}

static void zero(void *p, int n) { char *c = p; while (n--) *c++ = 0; }

static unsigned getpx(unsigned char *p, int pitch, int bpp, int x, int y) {
    unsigned char *q = p + y * pitch + x * bpp; unsigned v = 0;
    for (int i = 0; i < bpp; i++) v |= (unsigned)q[i] << (8 * i);
    return v;
}
static void putpx(unsigned char *p, int pitch, int bpp, int x, int y, unsigned v) {
    unsigned char *q = p + y * pitch + x * bpp;
    for (int i = 0; i < bpp; i++) q[i] = (unsigned char)(v >> (8 * i));
}

/* kolory fontu odczytane z glifu 'A' (te same pozycje w kazdej glebi) */
static unsigned cKEY, cL, cM, cD, cS;

static int read_palette(unsigned *descA) {
    void *s = (void *)descA[5];
    unsigned char sd[0x6c]; zero(sd, sizeof sd); *(unsigned *)sd = 0x6c;
    if (((lock_t)VT(s, 0x64))(s, 0, sd, 1, 0)) return 0;
    unsigned char *p = *(unsigned char **)(sd + 0x24);
    int pitch = *(int *)(sd + 0x10), bpp = *(int *)(sd + 0x54) / 8;
    if (bpp < 1) bpp = 1;
    cKEY = getpx(p, pitch, bpp, 0, 0);
    cL = getpx(p, pitch, bpp, 2, 1);
    cM = getpx(p, pitch, bpp, 3, 0);
    cD = getpx(p, pitch, bpp, 5, 0);
    cS = getpx(p, pitch, bpp, 6, 0);
    ((unlock_t)VT(s, 0x80))(s, 0);
    return 1;
}

typedef struct { signed char x, y; char c; } px_t;
/* wspolrzedne wzgledem lewego gornego rogu litery (wiersz 0 = gora litery) */
static const px_t ACUTE[] = {{5,-2,'L'},{6,-2,'S'},{4,-1,'M'},{5,-1,'S'},{0,0,0}};
static const px_t DOT[]   = {{4,-2,'L'},{5,-2,'S'},{4,-1,'S'},{0,0,0}};
static const px_t OG_A[]  = {{5,7,'M'},{6,7,'S'},{6,8,'L'},{7,8,'S'},{0,0,0}};
static const px_t OG_E[]  = {{4,7,'M'},{5,7,'S'},{5,8,'L'},{6,8,'S'},{0,0,0}};
static const px_t STROKE[]= {{5,2,'L'},{6,2,'S'},{3,3,'M'},{4,3,'L'},{5,3,'S'},{0,0,0}};

static unsigned col(char c) {
    return c == 'L' ? cL : c == 'M' ? cM : c == 'D' ? cD : cS;
}

static int build(int base, int i) {
    unsigned *bd = (unsigned *)(base + BASE_GI(i) * 0x38 + 0x48);
    void *src = (void *)bd[5];
    if (!src || !DDRAW) return 0;
    int type = pl_type[i];
    int top = (type == 1 || type == 3) ? 2 : 0;
    int H = (type == 2) ? 9 : 8 + top;
    if (type == 5) {   /* dwukropek: glif kropki bywa niski - dodaj 4 wiersze nad nim */
        unsigned char s0[0x6c]; zero(s0, sizeof s0); *(unsigned *)s0 = 0x6c;
        if (((getdesc_t)VT(src, 0x58))(src, s0)) return 0;
        top = 4; H = *(int *)(s0 + 8) + top;
    }

    unsigned char sd[0x6c]; zero(sd, sizeof sd); *(unsigned *)sd = 0x6c;
    if (((getdesc_t)VT(src, 0x58))(src, sd)) return 0;
    int W = *(int *)(sd + 0xc);
    unsigned char nd[0x6c]; zero(nd, sizeof nd);
    *(unsigned *)nd = 0x6c;
    *(unsigned *)(nd + 4) = 1 | 2 | 4 | 0x1000;
    *(int *)(nd + 8) = H;
    *(int *)(nd + 0xc) = W;
    for (int k = 0; k < 32; k++) nd[0x48 + k] = sd[0x48 + k];
    *(unsigned *)(nd + 0x68) = *(unsigned *)(sd + 0x68);
    void *ns = 0;
    if (((create_t)VT(DDRAW, 0x18))(DDRAW, nd, &ns, 0) || !ns) return 0;

    unsigned char ss[0x6c]; zero(ss, sizeof ss); *(unsigned *)ss = 0x6c;
    unsigned char ds[0x6c]; zero(ds, sizeof ds); *(unsigned *)ds = 0x6c;
    if (((lock_t)VT(src, 0x64))(src, 0, ss, 1, 0)) { ((rel_t)VT(ns, 8))(ns); return 0; }
    if (((lock_t)VT(ns, 0x64))(ns, 0, ds, 1, 0)) {
        ((unlock_t)VT(src, 0x80))(src, 0); ((rel_t)VT(ns, 8))(ns); return 0;
    }
    unsigned char *sp = *(unsigned char **)(ss + 0x24), *dp = *(unsigned char **)(ds + 0x24);
    int spitch = *(int *)(ss + 0x10), dpitch = *(int *)(ds + 0x10);
    int bpp = *(int *)(ss + 0x54) / 8; if (bpp < 1) bpp = 1;
    int sh = *(int *)(ss + 8);
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            int sy = y - top;
            unsigned v = (sy >= 0 && sy < sh) ? getpx(sp, spitch, bpp, x, sy) : cKEY;
            putpx(dp, dpitch, bpp, x, y, v);
        }
    if (type == 5) {   /* dwukropek: kazdy piksel kropki powtorzony 4 wiersze wyzej */
        for (int y = 0; y < sh; y++)
            for (int x = 0; x < W; x++) {
                unsigned v = getpx(sp, spitch, bpp, x, y);
                if (v != cKEY) putpx(dp, dpitch, bpp, x, y + top - 4, v);
            }
    }
    const px_t *a = type == 1 ? ACUTE : type == 3 ? DOT : type == 4 ? STROKE : type == 5 ? DOT + 3
                  : (pl_base[i] == 'A' ? OG_A : OG_E);
    for (; a->c; a++) {
        int x = a->x, y = a->y + top;
        if (x >= 0 && x < W && y >= 0 && y < H) putpx(dp, dpitch, bpp, x, y, col(a->c));
    }
    ((unlock_t)VT(ns, 0x80))(ns, 0);
    ((unlock_t)VT(src, 0x80))(src, 0);

    unsigned ck[2];
    if (((ck_t)VT(src, 0x40))(src, 8, ck) == 0) ((ck_t)VT(ns, 0x74))(ns, 8, ck);

    if (pl_surf[i]) ((rel_t)VT(pl_surf[i], 8))(pl_surf[i]);
    for (int k = 0; k < 14; k++) pl_desc[i][k] = bd[k];
    *(short *)((char *)pl_desc[i] + 0xe) = (short)H;
    *(short *)((char *)pl_desc[i] + 0x12) = (short)(*(short *)((char *)bd + 0x12) - top);
    pl_desc[i][5] = pl_desc[i][6] = (unsigned)ns;
    pl_desc[i][8] = 0;
    pl_desc[i][10] = 0xffffffff;
    pl_surf[i] = ns;
    pl_src[i] = src;
    return 1;
}

static void *pl_get(int base, int i) {
    unsigned *bd = (unsigned *)(base + BASE_GI(i) * 0x38 + 0x48);
    if (pl_src[i] != (void *)bd[5] || !pl_surf[i]) {
        if (!read_palette((unsigned *)(base + 0x48))) return 0;
        if (!build(base, i)) { lw_log("Font: nie udalo sie zbudowac polskiej litery %d", i); pl_src[i] = 0; return 0; }
        lw_log("Font: zbudowano polska litere %d", i);
    }
    return pl_desc[i];
}

int __cdecl text_draw(int *obj, short x, short y, const unsigned char *s) {
    int a = F_ALPHA(obj);
    F_SETANIM(obj, 0x43534554);
    F_ANIMUPD(obj);
    unsigned flags = FLAGS_G | ((unsigned)a << 24);
    int base = F_BANK(obj);
    if (base) last_cset = base;
    /* obiekty ekranowe na wysrodkowanej planszy (ekran kontynuacji) */
    if (obj && (obj[0x16] & 0xc0)) {
        int camx = *(int *)(*(int *)0x498f1c + 4);
        if (camx < 0) {
            x += (short)(-camx);
            if (obj[7] == 0x424660 || obj[6] == 0x4245f0) x += (short)(-camx);   /* KREDYTY: do prawej krawedzi */
        }
    }
    for (; *s; s++, x += 8) {
        int c = *s, p = polish(c);
        void *d = 0;
        if (p >= 0) {
            d = pl_get(base, p);
            if (!d) { int g = glyph(pl_base[p]); d = (void *)(base + g * 0x38 + 0x48); }
        } else {
            int g = glyph(c);
            if (g >= 0) d = (void *)(base + g * 0x38 + 0x48);
        }
        if (d) {
            if (in_box(x, y) && !SKIPDRAW2) text_defer(d, x, (short)(y - 4));
            else F_DRAW(d, flags, x, (short)(y - 4));
        }
    }
    return 0;
}

/* ---------------- okienko z tekstem: jednolite, polprzezroczyste tlo ----------------
 * Ramka WIN2 i tekst wewnatrz okienka nie ida do listy rysowania gry, tylko do
 * listy odroczonej. Tuz przed wyswietleniem klatki (hook na poczatku FUN_004059c0)
 * przyciemniamy prostokat okienka w buforze tylnym (kazdy kanal * 3/8), a potem
 * nakladamy ramke i tekst bezposrednio Bltem z kluczem koloru.
 */
typedef long (__stdcall *blt_t)(void *, int *, void *, int *, unsigned, void *);
#define BACKBUF   (*(void **)0x469a0c)
#define STRETCHBUF (*(void **)0x469edc)
#define USE_STRETCH (*(int *)0x461c6c)
#define SKIPDRAW  (*(int *)0x461c8c)
#define SCREEN_W  (*(int *)0x5be800 == 1 ? 424 : *(int *)0x5be800 == 2 ? 384 : 320)

typedef struct { unsigned *d; short x, y; } defer_t;
static defer_t dq[1024];
static int dq_n;
static int box_on, box_x0, box_y0, box_x1, box_y1;          /* ta klatka */
static int pbox_on, pbox_x0, pbox_y0, pbox_x1, pbox_y1;     /* poprzednia klatka */

static void defer(unsigned *d, short x, short y) {
    if (dq_n < 1024) { dq[dq_n].d = d; dq[dq_n].x = x; dq[dq_n].y = y; dq_n++; }
}

/* uzywane przez text_draw: czy tekst lezy w okienku */
int in_box(int x, int y) {
    return pbox_on && x >= pbox_x0 - 4 && x < pbox_x1 + 4 && y >= pbox_y0 - 8 && y < pbox_y1 + 8;
}
void text_defer(void *d, short x, short y) { defer((unsigned *)d, x, y); }

void __cdecl box_draw(int *obj, int cols, int rows) {
    int a = F_ALPHA(obj);
    int W = cols << 4, H = rows << 4;
    short x0 = (short)obj[0xf], y0 = (short)obj[0x10];
    unsigned flags = FLAGS_G | ((unsigned)a << 24);
    F_SETANIM(obj, 0x57494e32);
    F_ANIMUPD(obj);
    int b = F_BANK(obj);
    if (b) last_win2 = b;
    if (SKIPDRAW || !b) return;
    box_on = 1;
    box_x0 = x0 - 8; box_y0 = y0 - 8; box_x1 = x0 + W + 8; box_y1 = y0 + H + 8;
    short top = y0 - 16, left = x0 - 16;
    int i, j;
#define D(off, X, Y) defer((unsigned *)(b + (off)), (short)(X), (short)(Y))
    D(0x48, left, top);
    for (i = 0; i < W; i += 16) D(0x128, x0 + i, top);
    D(0x80, x0 + i, top);
    for (j = 0; j < H; j += 16) { D(0x1d0, left, y0 + j); D(0x160, x0 + i, y0 + j); }
    D(0xf0, left, y0 + j);
    for (i = 0; i < W; i += 16) D(0x198, x0 + i, y0 + j);
    D(0xb8, x0 + i, y0 + j);
#undef D
    (void)flags;
}

static void darken(void *surf, int x0, int y0, int x1, int y1, int mul) {
    unsigned char sd[0x6c]; zero(sd, sizeof sd); *(unsigned *)sd = 0x6c;
    long r = ((lock_t)VT(surf, 0x64))(surf, 0, sd, 1, 0);
    if (r) return;
    unsigned char *p = *(unsigned char **)(sd + 0x24);
    int pitch = *(int *)(sd + 0x10), bpp = *(int *)(sd + 0x54) / 8;
    int sw = *(int *)(sd + 0xc), sh = *(int *)(sd + 8);
    unsigned m[3] = {*(unsigned *)(sd + 0x58), *(unsigned *)(sd + 0x5c), *(unsigned *)(sd + 0x60)};
    if (x0 < 0) x0 = 0; if (y0 < 0) y0 = 0; if (x1 > sw) x1 = sw; if (y1 > sh) y1 = sh;
    if (bpp >= 2) {
        for (int y = y0; y < y1; y++)
            for (int x = x0; x < x1; x++) {
                unsigned v = getpx(p, pitch, bpp, x, y), o = 0;
                for (int c = 0; c < 3; c++) {
                    unsigned ch = v & m[c];
                    /* * 3/8 w obrebie maski kanalu */
                    unsigned lo = m[c] & (~m[c] + 1);           /* najnizszy bit maski */
                    unsigned val = ch / lo;
                    val = (val * mul) >> 3;
                    o |= (val * lo) & m[c];
                }
                putpx(p, pitch, bpp, x, y, o);
            }
    }
    ((unlock_t)VT(surf, 0x80))(surf, 0);
}

/* ---------------- mapa swiata bez czarnego pasa na dole ----------------
 * MAP.WLD (Lomax i Zly Ed naprzeciwko siebie, gra oddala plansze): grafika mapy ma tylko 186 linii, a ekran 240,
 * wiec im dalej kamera, tym szerszy czarny pas pod mapa (w oryginale tez). Warstwy nie da sie przewinac ponizej
 * zera (zawija sie), dlatego w trybach szerokich gotowa klatka zjezdza w dol o wysokosc pasa; na gorze jest
 * czarne niebo. 4:3 zostaje jak w oryginale. */
#define WORLD_G   (*(unsigned char *)(0x46645a + *(int *)0x4645c0 * 24))
#define W_MAP     6
#define MAP_H     186
int map_gap(void) {
    int cam = *(int *)0x498f1c;                 /* glowna warstwa: +0xe przewiniecie Y, +0x42 skala (1000 = 1:1) */
    if (!*(int *)0x5be800 || WORLD_G != W_MAP || !cam) return 0;
    int z = *(short *)(cam + 0x42);
    if (z < 1000 || z > 2500) return 0;
    int gap = 240 - (MAP_H * z / 1000 - *(short *)(cam + 0xe));
    return gap > 0 && gap <= 80 ? gap : 0;
}
static void map_down(void *surf) {
    int gap = map_gap();
    if (!gap) return;
    unsigned char sd[0x6c]; zero(sd, sizeof sd); *(unsigned *)sd = 0x6c;
    if (((lock_t)VT(surf, 0x64))(surf, 0, sd, 1, 0)) return;
    unsigned char *p = *(unsigned char **)(sd + 0x24);
    int pitch = *(int *)(sd + 0x10), n = *(int *)(sd + 0xc) * (*(int *)(sd + 0x54) / 8), h = *(int *)(sd + 8);
    if (h > 240) h = 240;
    for (int k = 0; k < 6; k++) {               /* kafle w skali sa zaokraglane: do 4 pustych linii wiecej */
        unsigned char *r = p + (h - 1 - gap) * pitch; int i = 0;
        while (i < n && !r[i]) i++;
        if (i < n) break;
        gap++;
    }
    for (int y = h - 1; y >= 0; y--) {
        unsigned char *d = p + y * pitch, *s = d - gap * pitch;
        int i = 0;
        if (y >= gap) { for (; i + 4 <= n; i += 4) *(unsigned *)(d + i) = *(unsigned *)(s + i); for (; i < n; i++) d[i] = s[i]; }
        else zero(d, n);
    }
    ((unlock_t)VT(surf, 0x80))(surf, 0);
}

/* ---------------- okienko podpowiedzi (FUN_00433df0) z wiekszym odstepem linii ---------------- */
#define HINT_STEP 10      /* oryginal: 8 px */
void __cdecl box_draw(int *obj, int cols, int rows);
void __cdecl hint_draw(int *obj) {
    int idx = (obj[0x21] + *(int *)0x464570 * 0x5a) * 4;
    int n = *(short *)(0x4770ba + idx);
    const unsigned char *s = (const unsigned char *)(*(short *)(0x4770b8 + idx) + *(int *)0x4777c8);
    if (obj[0x20]) { ((void (__cdecl *)(int *))0x412b80)(obj); return; }
    int c = obj[0x22];
    if (c > 0) obj[0x22] = --c;
    if (c) return;
    if (n <= 0) return;
    int T = HINT_STEP * (n - 1) + 7;            /* wysokosc bloku tekstu */
    int rows = (T + 8) / 16; if (rows < 1) rows = 1;
    int y0 = obj[0x10];
    int dx = (SCREEN_W - 320) / 2;              /* 16:9: okienko na srodek */
    obj[0xf] += dx;
    int top = y0 + (rows * 16 - T) / 2;         /* gorna krawedz pierwszej linii */
    /* waska plansza: text_draw przesuwa napisy ekranowe o -camx, a ramka stoi - odejmij to przesuniecie */
    int cam = *(int *)(*(int *)0x498f1c + 4), sx = (obj[0x16] & 0xc0) && cam < 0 ? cam : 0;
    for (int k = 0; k < n; k++) {
        text_draw(obj, (short)(obj[0xf] + sx), (short)(top + 4 + k * HINT_STEP), s);
        while (*s++) ;
    }
    box_draw(obj, 0xc, rows);
    obj[0xf] -= dx;
}

/* ---------------- menu w grze (pod Start / F1), rysowane jak okienka gry ---------------- */
void __cdecl lw_ui_draw(void);
static int ui_on, ui_x0, ui_y0, ui_x1, ui_y1, ui_h0, ui_h1;
static int ui_obj[0x48];

int ui_bank(unsigned id) {
    unsigned set = ((unsigned (__cdecl *)(const char *))0x4162d0)("Cset");
    int b = 0;
    if (set && *(int *)0x498f1c) {
        ui_obj[0] = (int)set;
        if (ui_obj[2] && *(unsigned *)(ui_obj[2] + 4) != id) ui_obj[2] = 0;
        ((int (__cdecl *)(int *, unsigned))0x416140)(ui_obj, id);
        if (ui_obj[2] && *(unsigned *)(ui_obj[2] + 4) == id) b = F_BANK(ui_obj);
    }
    if (!b) b = id == 0x43534554 ? last_cset : last_win2;
    return b;
}
/* ramka WIN2 cols x rows pol 16x16 od (x0,y0); podswietlony wiersz h0..h1 */
int ui_box(int x0, int y0, int cols, int rows, int h0, int h1) {
    int b = ui_bank(0x57494e32);
    int W = cols << 4, H = rows << 4, i, j;
    ui_on = 1; ui_x0 = x0 - 8; ui_y0 = y0 - 8; ui_x1 = x0 + W + 8; ui_y1 = y0 + H + 8; ui_h0 = h0; ui_h1 = h1;
    if (!b) return 0;
    short top = y0 - 16, left = x0 - 16;
#define D(off, X, Y) defer((unsigned *)(b + (off)), (short)(X), (short)(Y))
    D(0x48, left, top);
    for (i = 0; i < W; i += 16) D(0x128, x0 + i, top);
    D(0x80, x0 + i, top);
    for (j = 0; j < H; j += 16) { D(0x1d0, left, y0 + j); D(0x160, x0 + i, y0 + j); }
    D(0xf0, left, y0 + j);
    for (i = 0; i < W; i += 16) D(0x198, x0 + i, y0 + j);
    D(0xb8, x0 + i, y0 + j);
#undef D
    return 1;
}
int ui_text(int x, int y, const unsigned char *s) {
    int base = ui_bank(0x43534554);
    if (!base) return 0;
    for (; *s; s++, x += 8) {
        int c = *s, p = polish(c);
        void *d = 0;
        if (p >= 0) {
            d = pl_get(base, p);
            if (!d) { int g = glyph(pl_base[p]); d = (void *)(base + g * 0x38 + 0x48); }
        } else {
            int g = glyph(c);
            if (g >= 0) d = (void *)(base + g * 0x38 + 0x48);
        }
        if (d) defer((unsigned *)d, (short)x, (short)(y - 4));
    }
    return 1;
}

extern int g_port, g_screen, g_ui_used;
extern void *g_ui_surf;
void __cdecl box_present(void) {
    void *bb = USE_STRETCH ? STRETCHBUF : BACKBUF;
    int xo = 0, sw = SCREEN_W;
    if (bb) map_down(bb);
    lw_ui_draw();
    /* 3DS, oba ekrany: menu i okienka gry na osobnej powierzchni 320x240 (dolny ekran) */
    if (g_port == 3 && g_screen == 0 && g_ui_surf) {
        g_ui_used = box_on || ui_on || dq_n;
        if (g_ui_used) {
            bb = g_ui_surf; xo = (SCREEN_W - 320) / 2; sw = 320;
            unsigned fx[25]; zero(fx, sizeof fx); fx[0] = 100; fx[20] = 0x52cf;     /* szaroniebieskie tlo (RGB565): widac podswietlenie */
            ((blt_t)VT(bb, 0x14))(bb, 0, 0, 0, 0x400 | 0x1000000, fx);   /* COLORFILL */
        } else bb = 0;
    }
    if (bb && box_on) darken(bb, box_x0 - xo, box_y0, box_x1 - xo, box_y1, 3);
    if (bb && ui_on) {
        if (ui_h1 > ui_h0) {
            darken(bb, ui_x0 - xo, ui_y0, ui_x1 - xo, ui_h0, 3);
            darken(bb, ui_x0 - xo, ui_h0, ui_x1 - xo, ui_h1, 6);
            darken(bb, ui_x0 - xo, ui_h1, ui_x1 - xo, ui_y1, 3);
        } else darken(bb, ui_x0 - xo, ui_y0, ui_x1 - xo, ui_y1, 3);
    }
    ui_on = 0;
    if (bb) {
        for (int k = 0; k < dq_n; k++) {
            unsigned *d = dq[k].d;
            void *src = (void *)d[5];
            if (!src) continue;
            int w = *(short *)((char *)d + 0xc), h = *(short *)((char *)d + 0xe);
            int x = dq[k].x - xo + *(short *)((char *)d + 0x10), y = dq[k].y + *(short *)((char *)d + 0x12);
            int sr[4] = {0, 0, w, h}, dr[4] = {x, y, x + w, y + h};
            if (dr[0] < 0) { sr[0] -= dr[0]; dr[0] = 0; }
            if (dr[1] < 0) { sr[1] -= dr[1]; dr[1] = 0; }
            if (dr[2] > sw) { sr[2] -= dr[2] - sw; dr[2] = sw; }
            if (dr[3] > 240) { sr[3] -= dr[3] - 240; dr[3] = 240; }
            if (sr[2] <= sr[0] || sr[3] <= sr[1]) continue;
            ((blt_t)VT(bb, 0x14))(bb, dr, src, sr, 0x8000 | 0x1000000, 0); /* KEYSRC | WAIT */
        }
    }
    dq_n = 0;
    pbox_on = box_on; pbox_x0 = box_x0; pbox_y0 = box_y0; pbox_x1 = box_x1; pbox_y1 = box_y1;
    box_on = 0;
}
