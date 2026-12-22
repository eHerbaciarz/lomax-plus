/* Lomax Plus port - natywne zamienniki funkcji Lomax Plus (szybciej niz emulacja x86)
 * Lomax Plus >= 0.6.6 zapisuje pod 0x5be900 tablice 'LPPT' z adresami funkcji i zmiennych. */
#include "ddraw.h"
#include "host.h"
#include <stdlib.h>
#include <string.h>

#define PT_ADDR 0x5be900u
static uint32_t pt_present, pt_osd_text, pt_osd_until, pt_fps, pt_filter, pt_smooth, pt_ints;
static uint32_t pt_port, pt_screen, pt_ui_surf, pt_ui_used, g_ui_obj;
static uint32_t *g_px; static int g_pxn;

static void plus_osd(void)
{
    /* komunikat OSD z Lomax Plus (UTF-16) */
    if (pt_osd_text && rd16(pt_osd_text) && (int32_t)(rd32(pt_osd_until) - host_ticks()) > 0) {
        char u[300]; int j = 0;
        for (int i = 0; i < 95 && rd16(pt_osd_text + i * 2) && j < 290; i++) {
            uint16_t ch = rd16(pt_osd_text + i * 2);
            if (ch < 0x80) u[j++] = (char)ch;
            else if (ch < 0x800) { u[j++] = (char)(0xc0 | (ch >> 6)); u[j++] = (char)(0x80 | (ch & 63)); }
            else { u[j++] = (char)(0xe0 | (ch >> 12)); u[j++] = (char)(0x80 | ((ch >> 6) & 63)); u[j++] = (char)(0x80 | (ch & 63)); }
        }
        u[j] = 0;
        host_osd(u, -1);
    } else host_osd("", -1);
    host_osd(NULL, pt_fps && rd32(pt_fps) ? 1 : 0);
}

/* odpowiednik lw_present: klatka z powierzchni gry prosto na ekran hosta */
static uint32_t n_lw_present(Cpu *c)
{
    (void)c;
    if (!rd32(0x461c64)) return 0;                                /* tylko tryb okienkowy */
    uint32_t src = rd32(0x461c6c) ? rd32(0x469edc) : rd32(0x469a0c);
    Surf *s = src ? SF(src) : NULL;
    if (!s) return 0;
    int wide = (int)rd32(0x5be800);
    int W = wide == 1 ? 424 : wide == 2 ? 384 : 320;
    int w = s->w < W ? s->w : W, h = s->h < 240 ? s->h : 240;
    if (pt_filter) host_set_video((int)rd32(pt_filter), (int)rd32(pt_smooth), (int)rd32(pt_ints));
    /* 3DS: tryb ekranow i dolny ekran z menu / okienkami */
    int scr = 0;
    if (g_ui_obj) {
        scr = (int)rd32(pt_screen);
        host_set_screen(scr);
        Surf *u = SF(g_ui_obj);
        if (scr == 0 && u) host_bottom16((const uint16_t *)gp(u->bits), u->w, u->h, u->pitch / 2, (int)rd32(pt_ui_used));
    }
    /* 3D: wlaczone suwakiem, wylaczone w pauzie (menu Lomax Plus czytelne) */
    float st = (rd32(0x52c5f8) || scr == 2) ? 0.0f : host_stereo();
    if (st != g_stereo) g_stereo = st;
    if (g_stereo > 0 && s->rbits && s->bpp == 16) {
        /* krawedzie odsloniete przez przesuniecie warstw: czarne w obu oczach */
        int m = (int)(14.0f * g_stereo + 1.0f);
        for (int y = 0; y < h; y++) {
            uint16_t *L = (uint16_t *)gp(s->bits + y * s->pitch), *R = (uint16_t *)(s->rbits + y * s->pitch);
            for (int x = 0; x < m && x < w; x++) { L[x] = R[x] = 0; L[w - 1 - x] = R[w - 1 - x] = 0; }
        }
    }
    if (g_stereo > 0 && s->rbits && s->bpp == 16 &&
        host_present_stereo16((const uint16_t *)gp(s->bits), (const uint16_t *)s->rbits, w, h, s->pitch / 2)) { plus_osd(); return 1; }
    if (s->bpp == 16 && host_present16((const uint16_t *)gp(s->bits), w, h, s->pitch / 2)) { plus_osd(); return 1; }
    if (g_pxn < w * h) { free(g_px); g_px = malloc(w * h * 4); g_pxn = w * h; }
    if (s->bpp == 16) {
        static uint32_t lut[65536]; static int lut_ok;
        if (!lut_ok) { for (int v = 0; v < 65536; v++) { uint32_t r = (v >> 11) & 31, g = (v >> 5) & 63, b = v & 31;
                       lut[v] = ((r << 3 | r >> 2) << 16) | ((g << 2 | g >> 4) << 8) | (b << 3 | b >> 2); } lut_ok = 1; }
        for (int y = 0; y < h; y++) {
            const uint16_t *row = (const uint16_t *)gp(s->bits + y * s->pitch);
            uint32_t *d = g_px + y * w;
            for (int x = 0; x < w; x++) d[x] = lut[row[x]];
        }
    } else if (s->bpp == 32) {
        for (int y = 0; y < h; y++) memcpy(g_px + y * w, gp(s->bits + y * s->pitch), w * 4);
    } else {
        Surf *pr = SF(rd32(0x46aaac));
        uint32_t *pal = (pr && pr->pal) ? pal_rgb[OBJ(pr->pal)] : NULL;
        for (int y = 0; y < h; y++) {
            const uint8_t *row = gp(s->bits + y * s->pitch);
            for (int x = 0; x < w; x++) g_px[y * w + x] = pal ? pal[row[x]] : row[x] * 0x010101u;
        }
    }
    plus_osd();
    host_present(g_px, w, h, w);
    return 1;
}

/* ---------- wczytanie EXE: LOMAX_PLUS.EXE albo LOMAX.EXE + wbudowana latka ---------- */
extern const uint8_t lp_patch_bin[], lp_game_pl[];
extern const uint32_t lp_patch_bin_size, lp_game_pl_size;
extern const char *g_exe_name;
static uint32_t crc32b(const uint8_t *p, long n)
{
    static uint32_t t[256];
    if (!t[1]) for (uint32_t i = 0; i < 256; i++) { uint32_t c = i; for (int k = 0; k < 8; k++) c = c & 1 ? 0xedb88320u ^ (c >> 1) : c >> 1; t[i] = c; }
    uint32_t c = 0xffffffffu;
    while (n--) c = t[(c ^ *p++) & 0xff] ^ (c >> 8);
    return ~c;
}
static uint8_t *file_read(const char *name, long *n)
{
    char p[600]; snprintf(p, sizeof p, "%s/%s", g_gamedir, name);
    extern void path_fix_case(char *p, int skip); path_fix_case(p, (int)strlen(g_gamedir) + 1);
    FILE *f = fopen(p, "rb"); if (!f) return NULL;
    fseek(f, 0, SEEK_END); *n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *b = malloc(*n + 1);
    if (fread(b, 1, *n, f) != (size_t)*n) { free(b); fclose(f); return NULL; }
    fclose(f); return b;
}
static uint32_t rdle(const uint8_t *p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24); }

int plus_load_exe(uint8_t **out, long *n)
{
    uint8_t *b;
    if (strcmp(g_exe_name, "LOMAX.EXE") && (b = file_read(g_exe_name, n))) { *out = b; lp_log("EXE: %s\n", g_exe_name); return 1; }
    long sn; uint8_t *src = file_read("LOMAX.EXE", &sn);
    if (!src) return 0;
    const uint8_t *pt = lp_patch_bin; long pn = (long)lp_patch_bin_size;
    uint32_t scrc = crc32b(src, sn), tcrc = rdle(pt + 4), tsize = rdle(pt + 8), nk = rdle(pt + 12);
    int known = 0;
    for (uint32_t i = 0; i < nk; i++) if (rdle(pt + 16 + i * 4) == scrc) known = 1;
    if (rdle(pt) != 0x3142504cu || !known) {
        lp_log("EXE: LOMAX.EXE (CRC %08x) - nieznana wersja, uruchamiam bez Lomax Plus\n", scrc);
        *out = src; *n = sn; return 1;
    }
    uint8_t *o = calloc(1, tsize);
    memcpy(o, src, sn < (long)tsize ? sn : (long)tsize);
    for (long q = 16 + nk * 4; q + 8 <= pn;) {
        uint32_t off = rdle(pt + q), len = rdle(pt + q + 4); q += 8;
        if (off + len > tsize || q + len > pn) { free(o); *out = src; *n = sn; return 1; }
        memcpy(o + off, pt + q, len); q += len;
    }
    free(src);
    if (crc32b(o, tsize) != tcrc) lp_log("EXE: uwaga - CRC po latce sie nie zgadza\n");
    lp_log("EXE: LOMAX.EXE + wbudowana latka Lomax Plus\n");
    *out = o; *n = tsize;
    return 1;
}

/* GAME.TXT: polski tekst w miejsce pierwszej sekcji (jak instalator) -> plik GAME_LP.TXT */
int plus_game_txt(void)
{
    long gn; uint8_t *g = file_read("GAME.TXT", &gn);
    if (!g) return 0;
    long pl = (long)lp_game_pl_size;
    long at = -1, cnt = 0;
    for (long i = 0; i < gn; i++) if (g[i] == '@') { if (at < 0) at = i; cnt++; }
    if (at < 0 || cnt < 4 || (gn >= 16 && !memcmp(g, lp_game_pl, 16))) { free(g); return 0; }
    char p[600]; snprintf(p, sizeof p, "%s/GAME_LP.TXT", g_gamedir);
    FILE *f = fopen(p, "wb");
    if (!f) { free(g); return 0; }
    fwrite(lp_game_pl, 1, pl, f); fwrite(g + at, 1, gn - at, f); fclose(f);
    free(g);
    lp_log("GAME.TXT: polski tekst -> GAME_LP.TXT\n");
    return 1;
}

void port_plus_init(void)
{
    if (rd32(PT_ADDR) != 0x5450504cu) { lp_log("Lomax Plus: brak tablicy portu (starsza wersja) - present emulowany\n"); return; }
    pt_present = rd32(PT_ADDR + 8); pt_osd_text = rd32(PT_ADDR + 12); pt_osd_until = rd32(PT_ADDR + 16); pt_fps = rd32(PT_ADDR + 20);
    if (rd32(PT_ADDR + 4) >= 2) { pt_filter = rd32(PT_ADDR + 32); pt_smooth = rd32(PT_ADDR + 36); pt_ints = rd32(PT_ADDR + 40); }
    if (rd32(PT_ADDR + 4) >= 3 && host_has_dual()) {
        extern uint32_t dd_new_surface(int w, int h, int bpp);
        extern int dd_mode_bpp(void);
        pt_port = rd32(PT_ADDR + 44); pt_screen = rd32(PT_ADDR + 48); pt_ui_surf = rd32(PT_ADDR + 52); pt_ui_used = rd32(PT_ADDR + 56);
        g_ui_obj = dd_new_surface(320, 240, dd_mode_bpp());
        wr32(pt_port, 3);
        wr32(pt_ui_surf, g_ui_obj);
        lp_log("Lomax Plus: dwa ekrany (dolny: menu i okienka)\n");
    }
    uint32_t t = native_thunk("lw_present", n_lw_present, 0);
    /* skok do thunka na poczatku funkcji gry */
    int32_t rel = (int32_t)(t - (pt_present + 5));
    wr8(pt_present, 0xe9); wr32(pt_present + 1, (uint32_t)rel);
    lp_log("Lomax Plus: natywny present (lw_present @%08x)\n", pt_present);
}
