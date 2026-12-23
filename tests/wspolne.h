/* Lomax Plus - testy: wspolne narzedzia (pamiec gry pod stalymi adresami, atrapy, asercje).
 * Program testu jest 32-bitowy; adresy 0x400000-0x7dffff udaja zaladowany LOMAX_PLUS.EXE. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include TRYB_H

#define STD __attribute__((stdcall))
#define FAST __attribute__((fastcall))
#define MEM(t, a) (*(t *)(a))
#define ROZM(a) ((int)(sizeof(a) / sizeof *(a)))

static int t_bledy, t_zle, t_ok, t_znane;
#define SPR(war, ...) do { if (!(war)) { if (t_bledy++ < 5) { printf("      %s:%d: %s -> ", __FILE__, __LINE__, #war); printf(__VA_ARGS__); printf("\n"); } } } while (0)
#define ROWNE(a, b) do { long a_ = (long)(a), b_ = (long)(b); SPR(a_ == b_, "jest %ld (0x%lx), ma byc %ld (0x%lx)", a_, a_, b_, b_); } while (0)

static void przed(void);   /* swiezy stan przed kazdym testem */
static void uruchom(const char *nazwa, void (*f)(void), int znany) {
    t_bledy = 0; przed(); f();
    if (!t_bledy) { t_ok++; printf("  OK    %s%s\n", nazwa, znany ? "   <- znany blad juz NIE wystepuje, zmien ZNANY na TEST" : ""); if (znany) { t_ok--; t_zle++; } }
    else if (znany) { t_znane++; printf("  ZNANY %s\n", nazwa); }
    else { t_zle++; printf("  BLAD  %s\n", nazwa); }
}
#define TEST(f, opis) uruchom(opis, f, 0)
#define ZNANY(f, opis) uruchom(opis, f, 1)   /* test poprawny, blad w kodzie moda jeszcze nienaprawiony */
static int koniec(void) { printf("WYNIK ok=%d bledy=%d znane=%d\n", t_ok, t_zle, t_znane); return t_zle ? 1 : 0; }

static void mapuj(void) {
    void *want = (void *)0x400000;
    if (mmap(want, 0x3e0000, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0) != want) { perror("mmap 0x400000"); exit(2); }
}
/* sekcja .lwide wyjeta z patch/lomax-plus.bin: hooki, tabela przelaczania, kod moda z wydania */
static void wczytaj_sekcje(void) {
    FILE *f = fopen(SEKCJA, "rb");
    if (!f || fread((void *)0x5bc000, 1, 0x20000, f) != 0x20000) { perror(SEKCJA); exit(2); }
    fclose(f);
}
static void skok(unsigned va, const void *fn) { MEM(unsigned char, va) = 0xe9; MEM(int, va + 1) = (int)((unsigned)fn - (va + 5)); }

/* tabela: va, n, wartosci 4:3 / 16:9 / 16:10 */
#define DLA_TABELI(va, n, kol) \
    for (unsigned p_ = 0x5bd000, va, n; (va = MEM(unsigned, p_)) && (n = MEM(unsigned, p_ + 4), 1); p_ = (p_ + 8 + 3 * n + 3) & ~3u) \
        for (const unsigned char *kol = (const unsigned char *)(p_ + 8); kol; kol = 0)

/* ---- atrapa powierzchni DirectDraw ---- */
typedef struct surf { void **vt; int w, h, bpp, pitch; unsigned m[3]; unsigned char *px; int lock, blt, rel; unsigned ck[2]; void *pal; } surf_t;
static void *surf_vt[64];
typedef struct { surf_t *dst, *src; int d[4], s[4]; unsigned fl; int brak_d; } blt_rec;
static blt_rec blty[4096]; static int blty_n;
static void s_opis(surf_t *s, unsigned char *sd) {
    MEM(int, sd + 8) = s->h; MEM(int, sd + 0xc) = s->w; MEM(int, sd + 0x10) = s->pitch; MEM(void *, sd + 0x24) = s->px;
    MEM(int, sd + 0x54) = s->bpp; for (int i = 0; i < 3; i++) MEM(unsigned, sd + 0x58 + 4 * i) = s->m[i];
}
static long STD s_lock(surf_t *s, void *r, void *sd, unsigned f, void *e) { (void)r; (void)f; (void)e; s->lock++; s_opis(s, sd); return 0; }
static long STD s_unlock(surf_t *s, void *p) { (void)p; s->lock--; return 0; }
static long STD s_getdesc(surf_t *s, void *sd) { s_opis(s, sd); return 0; }
static long STD s_zero1(surf_t *s) { (void)s; return 0; }
static unsigned long STD s_release(surf_t *s) { s->rel++; return 0; }
static long STD s_getck(surf_t *s, unsigned f, unsigned *k) { (void)f; k[0] = s->ck[0]; k[1] = s->ck[1]; return 0; }
static long STD s_setck(surf_t *s, unsigned f, unsigned *k) { (void)f; s->ck[0] = k[0]; s->ck[1] = k[1]; return 0; }
static long STD s_getpal(surf_t *s, void **p) { *p = s->pal; return s->pal ? 0 : -1; }
static long STD s_blt(surf_t *d, int *dr, surf_t *s, int *sr, unsigned fl, void *fx) {
    (void)fx; d->blt++;
    if (blty_n < ROZM(blty)) { blt_rec *b = &blty[blty_n++]; memset(b, 0, sizeof *b); b->dst = d; b->src = s; b->fl = fl; b->brak_d = !dr;
        if (dr) memcpy(b->d, dr, 16); if (sr) memcpy(b->s, sr, 16); }
    return 0;
}
static surf_t *nowa(int w, int h, int bpp, unsigned r, unsigned g, unsigned b, int zapas) {
    if (!surf_vt[25]) { surf_vt[2] = s_release; surf_vt[5] = s_blt; surf_vt[16] = s_getck; surf_vt[20] = s_getpal; surf_vt[22] = s_getdesc;
        surf_vt[24] = s_zero1; surf_vt[25] = s_lock; surf_vt[27] = s_zero1; surf_vt[29] = s_setck; surf_vt[32] = s_unlock; }
    surf_t *s = calloc(1, sizeof *s); s->vt = surf_vt; s->w = w; s->h = h; s->bpp = bpp; s->pitch = w * bpp / 8 + zapas;
    s->m[0] = r; s->m[1] = g; s->m[2] = b; s->px = calloc(1, s->pitch * h); return s;
}
#define S565(w, h) nowa(w, h, 16, 0xf800, 0x7e0, 0x1f, 0)
