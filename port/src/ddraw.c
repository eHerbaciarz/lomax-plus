/* Lomax Plus port - DirectDraw, DirectSound, DirectInput (HLE, obiekty COM z vtablami thunkow) */
#include "win32.h"
#include "host.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define A(i) arg(c, i)
#define DD_OK 0
#define E_NOINTERFACE 0x80004002u
#define DDERR_GENERIC 0x80004005u

/* ------------------------------------------------ COM */
#include "ddraw.h"
uint32_t make_vtbl(const Meth *m, int n)
{
    uint32_t v = s_alloc(n * 4);
    for (int i = 0; i < n; i++) wr32(v + i * 4, native_thunk(m[i].name, m[i].fn, m[i].nargs));
    return v;
}
uint32_t com_new(uint32_t vtbl, int idx)
{
    uint32_t o = g_alloc(16);
    wr32(o, vtbl); wr32(o + 4, (uint32_t)idx); wr32(o + 8, 1);
    return o;
}
uint32_t m_ok(Cpu *c) { (void)c; return DD_OK; }
uint32_t m_addref(Cpu *c) { uint32_t o = A(0); wr32(o + 8, rd32(o + 8) + 1); return rd32(o + 8); }

/* ================================================ DirectDraw */
Surf g_s[MAXS];
uint32_t pal_rgb[MAXP][256];       /* palety: XRGB */
static int pal_used[MAXP];
static uint32_t vt_dd, vt_surf, vt_pal, vt_clip;
extern int g_desk_bpp;
static int g_mode_w = 640, g_mode_h = 480, g_mode_bpp = 16;
int dd_mode_bpp(void) { return g_mode_bpp; }
static uint32_t g_primary;

Surf *SF(uint32_t o) { int i = OBJ(o); return (i >= 0 && i < MAXS && g_s[i].used) ? &g_s[i] : NULL; }

static uint32_t surf_create(int w, int h, int bpp, uint32_t caps)
{
    int i; for (i = 1; i < MAXS && g_s[i].used; i++);
    if (i == MAXS) return 0;
    Surf *s = &g_s[i]; free(s->rbits); memset(s, 0, sizeof *s);
    s->used = 1; s->w = w; s->h = h; s->bpp = bpp; s->caps = caps;
    s->pitch = ((w * bpp / 8) + 3) & ~3;
    s->bits = g_alloc(s->pitch * h + 16);
    s->obj = com_new(vt_surf, i);
    return s->obj;
}

uint32_t dd_new_surface(int w, int h, int bpp) { return surf_create(w, h, bpp, 0x40 | 0x800); }
int dd_mode_bpp(void);

static void fill_desc(Surf *s, uint32_t d)
{
    uint32_t sz = rd32(d); if (sz < 108) sz = 108;
    memset(gp(d + 4), 0, 104);
    wr32(d + 4, 0x100f | 0x1000);
    wr32(d + 8, s->h); wr32(d + 12, s->w); wr32(d + 16, s->pitch);
    wr32(d + 36, s->bits);
    uint32_t pf = d + 72;
    wr32(pf, 32);
    if (s->bpp == 8) { wr32(pf + 4, 0x20 | 0x40); wr32(pf + 12, 8); }
    else if (s->bpp == 16) { wr32(pf + 4, 0x40); wr32(pf + 12, 16); wr32(pf + 16, 0xf800); wr32(pf + 20, 0x07e0); wr32(pf + 24, 0x001f); }
    else { wr32(pf + 4, 0x40); wr32(pf + 12, 32); wr32(pf + 16, 0xff0000); wr32(pf + 20, 0xff00); wr32(pf + 24, 0xff); }
    wr32(d + 104, s->caps);
}

/* prezentacja powierzchni pierwotnej (tryb pelnoekranowy gry) */
static uint32_t *g_fb; static int g_fbn;
void surf_present(Surf *s)
{
    if (!s) return;
    if (g_fbn < s->w * s->h) { free(g_fb); g_fb = malloc(s->w * s->h * 4); g_fbn = s->w * s->h; }
    uint32_t *pal = s->pal ? pal_rgb[OBJ(s->pal)] : NULL;
    for (int y = 0; y < s->h; y++) {
        uint8_t *src = gp(s->bits + y * s->pitch);
        uint32_t *dst = g_fb + y * s->w;
        if (s->bpp == 8) { for (int x = 0; x < s->w; x++) dst[x] = pal ? pal[src[x]] : src[x] * 0x010101u; }
        else if (s->bpp == 32) memcpy(dst, src, s->w * 4);
        else for (int x = 0; x < s->w; x++) { uint16_t p = src[x * 2] | (src[x * 2 + 1] << 8); dst[x] = ((p & 0xf800) << 8) | ((p & 0x7e0) << 5) | ((p & 0x1f) << 3); }
    }
    host_present(g_fb, s->w, s->h, s->w);
}

/* IDirectDraw */
static uint32_t vt_dd2, vt_d3d, g_d3d_obj, g_dd2_obj;
static int guid_is(uint32_t g, uint32_t d1) { return rd32(g) == d1; }
static uint32_t dd_QueryInterface(Cpu *c)
{
    uint32_t g = A(1);
    if (guid_is(g, 0x3bba0080)) {                 /* IID_IDirect3D */
        if (!g_d3d_obj) g_d3d_obj = com_new(vt_d3d, 0);
        wr32(A(2), g_d3d_obj); return DD_OK;
    }
    if (guid_is(g, 0xb3a6f3e0)) {                 /* IID_IDirectDraw2 */
        if (!g_dd2_obj) g_dd2_obj = com_new(vt_dd2, 0);
        wr32(A(2), g_dd2_obj); return DD_OK;
    }
    if (guid_is(g, 0x6c14db80) || guid_is(g, 0) ) { wr32(A(2), A(0)); m_addref(c); return DD_OK; }   /* IDirectDraw / IUnknown */
    lp_log("QueryInterface(%08x-...) - brak\n", rd32(g));
    wr32(A(2), 0);
    return E_NOINTERFACE;
}
static uint32_t m_qi_self(Cpu *c) { wr32(A(2), A(0)); m_addref(c); return DD_OK; }
uint32_t d3d_surface_qi(uint32_t surf, int surf_idx, uint32_t guid);   /* d3d.c */
static uint32_t s_QueryInterface(Cpu *c)
{
    uint32_t r = d3d_surface_qi(A(0), OBJ(A(0)), A(1));
    if (r) { wr32(A(2), r); return DD_OK; }
    wr32(A(2), A(0)); m_addref(c); return DD_OK;
}
static uint32_t m_fail(Cpu *c) { (void)c; return DDERR_GENERIC; }

uint32_t d3d_CreateLight(Cpu *c), d3d_CreateMaterial(Cpu *c), d3d_CreateViewport(Cpu *c);
/* IDirect3D: jedno urzadzenie programowe (gra wtedy rysuje sama, bez 3D) */
static uint32_t d3d_EnumDevices(Cpu *c)
{
    uint32_t guid = s_alloc(16), name = s_str("Lomax Plus software"), desc = s_str("RGB Emulation");
    wr32(guid, 0xa4665c60); wr16(guid + 4, 0x2673); wr16(guid + 6, 0x11cf);
    uint32_t hw = g_alloc(252), hel = g_alloc(252);
    wr32(hw, 172); wr32(hel, 172);
    /* D3DDEVICEDESC (DX3): urzadzenie programowe RGB z teksturami, przezroczystoscia i alfa */
    wr32(hel + 4, 0xfff); wr32(hel + 8, 2); wr32(hel + 12, 0x7ff);
    wr32(hel + 16, 8); wr32(hel + 20, 1); wr32(hel + 24, 1);
    wr32(hel + 28, 16); wr32(hel + 32, 7); wr32(hel + 36, 2); wr32(hel + 40, 8);
    for (int k = 0; k < 2; k++) {
        uint32_t pc = hel + 44 + k * 56;
        wr32(pc, 56); wr32(pc + 4, 0x7f); wr32(pc + 8, 0x1ff); wr32(pc + 12, 0xff);
        wr32(pc + 16, 0x1fff); wr32(pc + 20, 0x1fff); wr32(pc + 24, 0xff); wr32(pc + 28, 0x1ffff);
        wr32(pc + 32, 1 | 4 | 8); wr32(pc + 36, 0x3f); wr32(pc + 40, 0xff); wr32(pc + 44, 0xf);
    }
    wr32(hel + 156, 0x800 | 0x400 | 0x200 | 0x100);   /* glebie renderowania */
    wr32(hel + 160, 0x400);                            /* z-bufor 16 bit */
    wr32(hel + 164, 0); wr32(hel + 168, 65535);
    guest_call(A(1), 6, guid, desc, name, hw, hel, A(2));
    g_free(hw); g_free(hel);
    return DD_OK;
}
static uint32_t dd_Release(Cpu *c) { (void)c; return 0; }
static uint32_t dd_CreateClipper(Cpu *c) { wr32(A(2), com_new(vt_clip, 0)); return DD_OK; }
static uint32_t dd_CreatePalette(Cpu *c)
{
    int i; for (i = 1; i < MAXP - 1 && pal_used[i]; i++);
    pal_used[i] = 1;
    uint32_t ents = A(2);
    for (int k = 0; k < 256; k++) { uint32_t e = rd32(ents + k * 4); pal_rgb[i][k] = ((e & 0xff) << 16) | (e & 0xff00) | ((e >> 16) & 0xff); }
    wr32(A(3), com_new(vt_pal, i));
    return DD_OK;
}
static uint32_t dd_CreateSurface(Cpu *c)
{
    uint32_t d = A(1);
    uint32_t fl = rd32(d + 4), caps = (fl & 1) ? rd32(d + 104) : 0;
    int w = (fl & 4) ? (int)rd32(d + 12) : g_mode_w, h = (fl & 2) ? (int)rd32(d + 8) : g_mode_h;
    int bpp = g_mode_bpp;
    if (fl & 0x1000) { uint32_t pff = rd32(d + 72 + 4); bpp = (pff & 0x20) ? 8 : (int)rd32(d + 72 + 12); }
    if (fl & 0x40) bpp = (int)rd32(d + 24);       /* z-bufor */
    uint32_t o;
    if (caps & 0x200) {
        w = g_mode_w; h = g_mode_h; bpp = g_mode_bpp;
        o = surf_create(w, h, bpp, caps | 0x4000);
        SF(o)->primary = 1; g_primary = o;
        if ((fl & 0x20) && rd32(d + 20)) {
            uint32_t b = surf_create(w, h, bpp, 0x4 | 0x4000);
            SF(o)->back = b; SF(b)->backbuf = 1;
        }
    } else o = surf_create(w, h, bpp, caps ? caps : 0x40);
    lp_log("DD CreateSurface %dx%d %dbpp caps=%x -> %08x\n", w, h, bpp, caps, o);
    wr32(A(2), o);
    return o ? DD_OK : DDERR_GENERIC;
}
static uint32_t dd_GetCaps(Cpu *c) { if (A(1)) { uint32_t n = rd32(A(1)); memset(gp(A(1) + 4), 0, n > 4 ? n - 4 : 0); } if (A(2)) { uint32_t n = rd32(A(2)); memset(gp(A(2) + 4), 0, n > 4 ? n - 4 : 0); } return DD_OK; }
static uint32_t dd_GetDisplayMode(Cpu *c)
{
    Surf tmp = { 1, g_mode_w, g_mode_h, g_mode_bpp, ((g_mode_w * g_mode_bpp / 8) + 3) & ~3 };
    fill_desc(&tmp, A(1)); wr32(A(1) + 36, 0);
    return DD_OK;
}
static uint32_t dd_SetCooperativeLevel(Cpu *c) { lp_log("DD SetCooperativeLevel %x\n", A(2)); return DD_OK; }
static uint32_t dd_SetDisplayMode(Cpu *c) { g_mode_w = (int)A(1); g_mode_h = (int)A(2); g_mode_bpp = (int)A(3); lp_log("DD SetDisplayMode %dx%dx%d\n", g_mode_w, g_mode_h, g_mode_bpp); return DD_OK; }
static uint32_t dd_EnumDisplayModes(Cpu *c)
{
    static const int modes[][3] = { {320, 240, 8}, {320, 200, 8}, {640, 480, 8}, {640, 480, 16}, {640, 480, 32} };
    uint32_t d = g_alloc(108);
    for (int i = 0; i < 5; i++) {
        Surf tmp = { 1, modes[i][0], modes[i][1], modes[i][2], modes[i][0] * modes[i][2] / 8 };
        wr32(d, 108); fill_desc(&tmp, d); wr32(d + 36, 0);
        if (!guest_call(A(4), 2, d, A(3))) break;
    }
    g_free(d);
    return DD_OK;
}
static uint32_t dd_WaitForVerticalBlank(Cpu *c) { (void)c; return DD_OK; }
static uint32_t dd_GetVerticalBlankStatus(Cpu *c) { wr32(A(1), 1); return DD_OK; }
static uint32_t dd_GetMonitorFrequency(Cpu *c) { wr32(A(1), 60); return DD_OK; }
static uint32_t dd_GetAvailableVidMem(Cpu *c) { if (A(2)) wr32(A(2), 0x800000); if (A(3)) wr32(A(3), 0x800000); return DD_OK; }

/* IDirectDrawSurface */
static uint32_t s_Release(Cpu *c)
{
    uint32_t o = A(0); uint32_t n = rd32(o + 8) - 1; wr32(o + 8, n);
    if (!n) { Surf *s = SF(o); if (s) { if (s->back) { Surf *b = SF(s->back); if (b) { g_free(b->bits); b->used = 0; } } g_free(s->bits); free(s->rbits); s->rbits = NULL; s->used = 0; if (o == g_primary) g_primary = 0; } }
    return n;
}
static uint32_t s_AddAttachedSurface(Cpu *c) { Surf *s = SF(A(0)); if (s) s->zbuf = A(1); return DD_OK; }
static uint32_t s_GetSurfaceDesc(Cpu *c) { Surf *s = SF(A(0)); if (!s) return DDERR_GENERIC; fill_desc(s, A(1)); return DD_OK; }
static uint32_t s_Lock(Cpu *c)
{
    Surf *s = SF(A(0)); if (!s) return DDERR_GENERIC;
    fill_desc(s, A(2));
    if (A(1)) { uint32_t r = A(1); wr32(A(2) + 36, s->bits + rd32(r + 4) * s->pitch + rd32(r) * s->bpp / 8); }
    s->locked = 1;
    return DD_OK;
}
static uint32_t s_Unlock(Cpu *c) { Surf *s = SF(A(0)); if (s) { s->locked = 0; if (s->primary) surf_present(s); } return DD_OK; }
static uint32_t s_GetAttachedSurface(Cpu *c) { Surf *s = SF(A(0)); if (!s || !s->back) return 0x887600ffu; wr32(A(2), s->back); wr32(s->back + 8, rd32(s->back + 8) + 1); return DD_OK; }
static uint32_t s_Flip(Cpu *c)
{
    Surf *s = SF(A(0)); if (!s) return DDERR_GENERIC;
    Surf *b = s->back ? SF(s->back) : NULL;
    if (b) { uint32_t t = s->bits; s->bits = b->bits; b->bits = t; b->pal = s->pal; }
    surf_present(s);
    return DD_OK;
}
static uint32_t s_SetPalette(Cpu *c) { Surf *s = SF(A(0)); if (s) { s->pal = A(1); if (s->back) SF(s->back)->pal = A(1); } return DD_OK; }
static uint32_t s_GetPalette(Cpu *c) { Surf *s = SF(A(0)); if (!s || !s->pal) return 0x887600edu; wr32(A(1), s->pal); return DD_OK; }
static uint32_t s_SetColorKey(Cpu *c) { Surf *s = SF(A(0)); if (s && A(2)) { s->has_ckey = 1; s->ckey_lo = rd32(A(2)); s->ckey_hi = rd32(A(2) + 4); } return DD_OK; }
static uint32_t s_GetColorKey(Cpu *c) { Surf *s = SF(A(0)); if (!s || !s->has_ckey) return 0x887600a0u; wr32(A(2), s->ckey_lo); wr32(A(2) + 4, s->ckey_hi); return DD_OK; }
static uint32_t s_IsLost(Cpu *c) { (void)c; return DD_OK; }
static uint32_t s_GetCaps(Cpu *c) { Surf *s = SF(A(0)); wr32(A(1), s ? s->caps : 0); return DD_OK; }
static uint32_t s_GetPixelFormat(Cpu *c) { Surf *s = SF(A(0)); if (!s) return DDERR_GENERIC; uint32_t d = g_alloc(108); wr32(d, 108); fill_desc(s, d); memcpy(gp(A(1)), gp(d + 72), 32); g_free(d); return DD_OK; }
uint32_t gdi_surface_dc(uint32_t surf);
void gdi_release_dc(uint32_t h);
static uint32_t s_GetDC(Cpu *c) { wr32(A(1), gdi_surface_dc(A(0))); return DD_OK; }
static uint32_t s_ReleaseDC(Cpu *c) { gdi_release_dc(A(1)); return DD_OK; }
static uint32_t s_GetBltStatus(Cpu *c) { (void)c; return DD_OK; }
static uint32_t s_GetFlipStatus(Cpu *c) { (void)c; return DD_OK; }

/* ---- wklejanie grafiki: wspolne dla obrazu gry (pamiec goscia) i bufora prawego oka (3D) */
typedef struct { uint8_t *bits; int pitch, w, h, bpp; } Plane;
static Plane plane_of(Surf *s) { Plane p = { gp(s->bits), s->pitch, s->w, s->h, s->bpp }; return p; }
static Plane plane_right(Surf *s) { Plane p = { s->rbits, s->pitch, s->w, s->h, s->bpp }; return p; }

static void blit_p(Plane d, int dx, int dy, int dw, int dh, Plane sp, int sx, int sy, int sw, int sh, int ckey, uint32_t key, int mirror)
{
    int bpp = d.bpp / 8;
    if (sp.bpp != d.bpp) { static int once; if (!once++) lp_log("blit: rozne bpp %d->%d\n", sp.bpp, d.bpp); return; }
    if (dw <= 0 || dh <= 0) return;
    for (int y = 0; y < dh; y++) {
        int ty = dy + y; if (ty < 0 || ty >= d.h) continue;
        int yy = (mirror & 4) ? dh - 1 - y : y;
        int fy = sy + (int)((int64_t)yy * sh / dh); if (fy < 0 || fy >= sp.h) continue;
        uint8_t *dr = d.bits + ty * d.pitch, *sr = sp.bits + fy * sp.pitch;
        if (dw == sw && !ckey && !(mirror & 2)) {
            int x0 = 0, x1 = dw;
            if (dx + x0 < 0) x0 = -dx; if (sx + x0 < 0) x0 = -sx;
            if (dx + x1 > d.w) x1 = d.w - dx; if (sx + x1 > sp.w) x1 = sp.w - sx;
            if (x1 > x0) memmove(dr + (dx + x0) * bpp, sr + (sx + x0) * bpp, (x1 - x0) * bpp);
            continue;
        }
        for (int x = 0; x < dw; x++) {
            int tx = dx + x; if (tx < 0 || tx >= d.w) continue;
            int xx = (mirror & 2) ? dw - 1 - x : x;
            int fx = sx + (int)((int64_t)xx * sw / dw); if (fx < 0 || fx >= sp.w) continue;
            if (bpp == 2) { uint16_t q; memcpy(&q, sr + fx * 2, 2); if (ckey && q == (uint16_t)key) continue; memcpy(dr + tx * 2, &q, 2); }
            else if (bpp == 1) { uint8_t q = sr[fx]; if (ckey && q == (uint8_t)key) continue; dr[tx] = q; }
            else { uint32_t q; memcpy(&q, sr + fx * 4, 4); if (ckey && (q & 0xffffff) == (key & 0xffffff)) continue; memcpy(dr + tx * 4, &q, 4); }
        }
    }
}
static void fill_p(Plane d, int dx, int dy, int dw, int dh, uint32_t col)
{
    for (int y = dy; y < dy + dh; y++) { if (y < 0 || y >= d.h) continue;
        for (int x = dx; x < dx + dw; x++) { if (x < 0 || x >= d.w) continue;
            uint8_t *q = d.bits + y * d.pitch + x * d.bpp / 8;
            if (d.bpp == 8) *q = (uint8_t)col; else if (d.bpp == 16) { uint16_t v = (uint16_t)col; memcpy(q, &v, 2); } else memcpy(q, &col, 4); } }
}

/* ---- 3D stereo (3DS): warstwy gry przesuwane w bok jak w ReClaw */
float g_stereo;                         /* sila 0..1 w tej klatce (0 = brak 3D) */
#define STEREO_MAX 14.0f                /* px przy pelnym suwaku */
#define LAYER_CALL 0x404e04u            /* powrot z Blt w petli warstw gry (edi = warstwa*4) */
static float layer_depth(int L)
{
    if (L < 144) { float d = (144 - L) / 112.0f; return d > 1 ? 1 : d; }   /* tla: w glab ekranu */
    if (L <= 160) return 0;                                               /* plaszczyzna akcji */
    float d = -(L - 160) / 95.0f; return d < -1 ? -1 : d;                 /* pierwszy plan, HUD: przed ekran */
}
static int stereo_off(float depth) { float v = depth * g_stereo * STEREO_MAX; return (int)(v + (v >= 0 ? 0.5f : -0.5f)); }
static void stereo_mark(Surf *d)
{
    if (d->rbits) return;
    d->rbits = calloc(1, d->pitch * d->h);
    if (d->rbits) memcpy(d->rbits, gp(d->bits), d->pitch * d->h);
}

static void blit(Surf *d, int dx, int dy, int dw, int dh, Surf *s, int sx, int sy, int sw, int sh, int ckey, int mirror)
{
    if (!s) return;
    int layer = rd32(cpu.r[ESP]) == LAYER_CALL ? (int)(cpu.r[EDI] / 4) : -1;
    if (g_stereo > 0 && (layer >= 0 || (s->rbits && !d->primary))) stereo_mark(d);
    if (g_stereo > 0 && d->rbits) {
        int off;
        if (layer >= 0) off = stereo_off(layer_depth(layer));
        else if (s->rbits) off = 0;                 /* kopia gotowej klatki (np. powiekszenie) */
        else off = stereo_off(-0.6f);               /* elementy spoza petli warstw: HUD */
        blit_p(plane_of(d), dx - off, dy, dw, dh, plane_of(s), sx, sy, sw, sh, ckey, s->ckey_lo, mirror);
        blit_p(plane_right(d), dx + off, dy, dw, dh, s->rbits ? plane_right(s) : plane_of(s), sx, sy, sw, sh, ckey, s->ckey_lo, mirror);
        return;
    }
    blit_p(plane_of(d), dx, dy, dw, dh, plane_of(s), sx, sy, sw, sh, ckey, s->ckey_lo, mirror);
}
static void rect_of(Surf *s, uint32_t r, int *x, int *y, int *w, int *h)
{
    if (!r) { *x = 0; *y = 0; *w = s ? s->w : 0; *h = s ? s->h : 0; return; }
    *x = (int)rd32(r); *y = (int)rd32(r + 4); *w = (int)rd32(r + 8) - *x; *h = (int)rd32(r + 12) - *y;
}
static uint32_t s_Blt(Cpu *c)
{
    Surf *d = SF(A(0)), *s = A(2) ? SF(A(2)) : NULL;
    uint32_t fl = A(4), fx = A(5);
    if (!d) return DDERR_GENERIC;
    int dx, dy, dw, dh; rect_of(d, A(1), &dx, &dy, &dw, &dh);
    if (getenv("LP_DBGLAYER") && host_ticks() > (uint32_t)atoi(getenv("LP_DBGLAYER"))) {
        static int n; if (n++ < 4000) lp_log("L ret=%08x edi=%x dst=%d,%d src=%dx%d\n", rd32(cpu.r[ESP]), cpu.r[EDI], dx, dy, s ? s->w : 0, s ? s->h : 0);
    }
    if (fl & 0x400) {           /* COLORFILL */
        uint32_t col = rd32(fx + 80);
        fill_p(plane_of(d), dx, dy, dw, dh, col);
        if (g_stereo > 0 && d->rbits) fill_p(plane_right(d), dx, dy, dw, dh, col);
    } else if (s) {
        int sx, sy, sw, sh; rect_of(s, A(3), &sx, &sy, &sw, &sh);
        int mir = (fl & 0x800) && fx ? (int)(rd32(fx + 4) & 6) : 0;
        if (fl & 0x10000) { s->ckey_lo = rd32(fx + 0x48); }          /* KEYSRCOVERRIDE: ddckSrcColorkey */
        blit(d, dx, dy, dw, dh, s, sx, sy, sw, sh, (fl & 0x18000) != 0, mir);
    }
    if (d->primary) surf_present(d);
    return DD_OK;
}
static uint32_t s_BltFast(Cpu *c)
{
    Surf *d = SF(A(0)), *s = SF(A(3));
    if (!d || !s) return DDERR_GENERIC;
    int sx, sy, sw, sh; rect_of(s, A(4), &sx, &sy, &sw, &sh);
    blit(d, (int)A(1), (int)A(2), sw, sh, s, sx, sy, sw, sh, (A(5) & 1) != 0, 0);
    if (d->primary) surf_present(d);
    return DD_OK;
}

/* IDirectDrawPalette */
static uint32_t p_SetEntries(Cpu *c)
{
    int i = OBJ(A(0)); uint32_t start = A(2), n = A(3), e = A(4);
    for (uint32_t k = 0; k < n && start + k < 256; k++) { uint32_t v = rd32(e + k * 4); pal_rgb[i][start + k] = ((v & 0xff) << 16) | (v & 0xff00) | ((v >> 16) & 0xff); }
    return DD_OK;
}
static uint32_t p_GetEntries(Cpu *c)
{
    int i = OBJ(A(0)); uint32_t start = A(2), n = A(3), e = A(4);
    for (uint32_t k = 0; k < n && start + k < 256; k++) { uint32_t v = pal_rgb[i][start + k]; wr32(e + k * 4, ((v >> 16) & 0xff) | (v & 0xff00) | ((v & 0xff) << 16)); }
    return DD_OK;
}

static uint32_t w_DirectDrawCreate(Cpu *c)
{
    wr32(A(1), com_new(vt_dd, 0));
    lp_log("DirectDrawCreate\n");
    return DD_OK;
}

/* ================================================ DirectSound (miksowanie programowe) */
typedef struct {
    int used, playing, loop;
    uint32_t buf, size; uint64_t pos_fp;   /* pozycja w probkach, 16.16 */
    int rate, ch, bits;
    int vol, pan;                 /* setne dB */
    uint32_t freq;
    float gl, gr;
    uint32_t obj;
} DSB;
#define MAXB 64
static DSB g_b[MAXB];
int g_out_rate = 44100;
static uint32_t vt_ds, vt_dsb;
static int g_audio_ok;

static void dsb_gain(DSB *b)
{
    float v = b->vol <= -10000 ? 0.f : powf(10.f, b->vol / 2000.f);
    float l = 1, r = 1;
    if (b->pan < 0) r = powf(10.f, b->pan / 2000.f); else if (b->pan > 0) l = powf(10.f, -b->pan / 2000.f);
    b->gl = v * l; b->gr = v * r;
}

static void mix(int16_t *out, int frames)
{
    static int32_t acc[4096 * 2];
    if (frames > 4096) frames = 4096;
    memset(acc, 0, frames * 8);
    for (int i = 0; i < MAXB; i++) {
        DSB *b = &g_b[i];
        if (!b->used || !b->playing || !b->size) continue;
        int bps = b->ch * b->bits / 8;
        uint32_t nsamp = b->size / bps;
        uint64_t step = ((uint64_t)(b->freq ? b->freq : b->rate) << 16) / g_out_rate;
        uint64_t pos = b->pos_fp;
        uint8_t *base = gp(b->buf);
        for (int f = 0; f < frames; f++) {
            uint32_t si = (uint32_t)(pos >> 16);
            if (si >= nsamp) { if (b->loop) { pos -= (uint64_t)nsamp << 16; si -= nsamp; } else { b->playing = 0; pos = 0; break; } }
            int l, r;
            uint8_t *p = base + si * bps;
            if (b->bits == 8) { l = (p[0] - 128) << 8; r = b->ch == 2 ? (p[1] - 128) << 8 : l; }
            else { l = (int16_t)(p[0] | (p[1] << 8)); r = b->ch == 2 ? (int16_t)(p[2] | (p[3] << 8)) : l; }
            acc[f * 2] += (int)(l * b->gl); acc[f * 2 + 1] += (int)(r * b->gr);
            pos += step;
        }
        b->pos_fp = pos;
        if ((pos >> 16) >= nsamp && !b->loop) { b->playing = 0; b->pos_fp = 0; }
    }
    extern void music_mix(int32_t *acc, int frames);
    music_mix(acc, frames);
    for (int f = 0; f < frames * 2; f++) { int v = acc[f]; out[f] = v > 32767 ? 32767 : v < -32768 ? -32768 : v; }
}

static DSB *BF(uint32_t o) { int i = OBJ(o); return (i >= 0 && i < MAXB && g_b[i].used) ? &g_b[i] : NULL; }

static uint32_t ds_CreateSoundBuffer(Cpu *c)
{
    uint32_t d = A(1);
    uint32_t fl = rd32(d + 4), bytes = rd32(d + 8), wf = rd32(d + 16);
    int i; for (i = 1; i < MAXB && g_b[i].used; i++);
    if (i == MAXB) return DDERR_GENERIC;
    DSB *b = &g_b[i]; memset(b, 0, sizeof *b);
    b->used = 1;
    if (fl & 1) { /* PRIMARYBUFFER */ b->size = 0; b->rate = 22050; b->ch = 2; b->bits = 16; }
    else {
        b->ch = rd16(wf + 2); b->rate = (int)rd32(wf + 4); b->bits = rd16(wf + 14);
        b->size = bytes; b->buf = g_alloc(bytes + 16);
    }
    dsb_gain(b);
    b->obj = com_new(vt_dsb, i);
    wr32(A(2), b->obj);
    return DD_OK;
}
static uint32_t ds_GetCaps(Cpu *c) { uint32_t n = rd32(A(1)); memset(gp(A(1) + 4), 0, n > 4 ? n - 4 : 0); return DD_OK; }
static uint32_t ds_DuplicateSoundBuffer(Cpu *c)
{
    DSB *s = BF(A(1)); if (!s) return DDERR_GENERIC;
    int i; for (i = 1; i < MAXB && g_b[i].used; i++);
    if (i == MAXB) return DDERR_GENERIC;
    host_audio_lock(1);
    g_b[i] = *s; g_b[i].playing = 0; g_b[i].pos_fp = 0;
    g_b[i].obj = com_new(vt_dsb, i);
    host_audio_lock(0);
    wr32(A(2), g_b[i].obj);
    return DD_OK;
}
static uint32_t dsb_Release(Cpu *c)
{
    uint32_t o = A(0); uint32_t n = rd32(o + 8) - 1; wr32(o + 8, n);
    if (!n) { DSB *b = BF(o); if (b) { host_audio_lock(1); b->used = 0; host_audio_lock(0); } }
    return n;
}
static uint32_t dsb_GetCurrentPosition(Cpu *c)
{
    DSB *b = BF(A(0)); uint32_t p = 0;
    if (b && b->size) p = (b->pos_fp >> 16) * (b->ch * b->bits / 8);
    if (A(1)) wr32(A(1), p); if (A(2)) wr32(A(2), p);
    return DD_OK;
}
static uint32_t dsb_GetStatus(Cpu *c) { DSB *b = BF(A(0)); wr32(A(1), b && b->playing ? (1 | (b->loop ? 4 : 0)) : 0); return DD_OK; }
static uint32_t dsb_Lock(Cpu *c)
{
    DSB *b = BF(A(0)); if (!b || !b->size) return DDERR_GENERIC;
    uint32_t off = A(1), n = A(2);
    if (A(7) & 2) { off = 0; n = b->size; }            /* ENTIREBUFFER */
    if (A(7) & 1) off = (b->pos_fp >> 16) * (b->ch * b->bits / 8);
    if (off >= b->size) off %= b->size;
    uint32_t n1 = n > b->size - off ? b->size - off : n;
    wr32(A(3), b->buf + off); wr32(A(4), n1);
    if (A(5)) wr32(A(5), n > n1 ? b->buf : 0);
    if (A(6)) wr32(A(6), n > n1 ? n - n1 : 0);
    return DD_OK;
}
static uint32_t dsb_Unlock(Cpu *c) { (void)c; return DD_OK; }
static uint32_t dsb_Play(Cpu *c) { DSB *b = BF(A(0)); if (b) { host_audio_lock(1); b->playing = 1; b->loop = A(3) & 1; host_audio_lock(0); } return DD_OK; }
static uint32_t dsb_Stop(Cpu *c) { DSB *b = BF(A(0)); if (b) { host_audio_lock(1); b->playing = 0; host_audio_lock(0); } return DD_OK; }
static uint32_t dsb_SetCurrentPosition(Cpu *c) { DSB *b = BF(A(0)); if (b && b->size) { host_audio_lock(1); b->pos_fp = (uint64_t)(A(1) / (b->ch * b->bits / 8)) << 16; host_audio_lock(0); } return DD_OK; }
static uint32_t dsb_SetVolume(Cpu *c) { DSB *b = BF(A(0)); if (b) { b->vol = (int)A(1); dsb_gain(b); } return DD_OK; }
static uint32_t dsb_SetPan(Cpu *c) { DSB *b = BF(A(0)); if (b) { b->pan = (int)A(1); dsb_gain(b); } return DD_OK; }
static uint32_t dsb_SetFrequency(Cpu *c) { DSB *b = BF(A(0)); if (b) b->freq = A(1); return DD_OK; }
static uint32_t dsb_GetVolume(Cpu *c) { DSB *b = BF(A(0)); wr32(A(1), b ? (uint32_t)b->vol : 0); return DD_OK; }
static uint32_t dsb_GetPan(Cpu *c) { DSB *b = BF(A(0)); wr32(A(1), b ? (uint32_t)b->pan : 0); return DD_OK; }
static uint32_t dsb_GetFrequency(Cpu *c) { DSB *b = BF(A(0)); wr32(A(1), b ? (b->freq ? b->freq : (uint32_t)b->rate) : 22050); return DD_OK; }
static uint32_t dsb_GetFormat(Cpu *c)
{
    DSB *b = BF(A(0)); uint32_t w = A(1);
    if (w && b) { wr16(w, 1); wr16(w + 2, b->ch); wr32(w + 4, b->rate); wr32(w + 8, b->rate * b->ch * b->bits / 8); wr16(w + 12, b->ch * b->bits / 8); wr16(w + 14, b->bits); }
    if (A(3)) wr32(A(3), 16);
    return DD_OK;
}
static uint32_t dsb_GetCaps(Cpu *c) { DSB *b = BF(A(0)); wr32(A(1) + 4, 0); wr32(A(1) + 8, b ? b->size : 0); return DD_OK; }

static uint32_t w_DirectSoundCreate(Cpu *c)
{
    if (!g_audio_ok) g_audio_ok = host_audio_start(44100, mix) ? 1 : -1;
    wr32(A(1), com_new(vt_ds, 0));
    lp_log("DirectSoundCreate (audio %s)\n", g_audio_ok > 0 ? "ok" : "brak");
    return DD_OK;
}

/* ================================================ DirectInput (klawiatura) */
static uint32_t vt_di, vt_did;
static const uint8_t dik2vk[256] = {
    [0x01] = 0x1b, [0x02] = '1', [0x03] = '2', [0x04] = '3', [0x05] = '4', [0x06] = '5', [0x07] = '6', [0x08] = '7', [0x09] = '8',
    [0x0a] = '9', [0x0b] = '0', [0x0e] = 0x08, [0x0f] = 0x09, [0x10] = 'Q', [0x11] = 'W', [0x12] = 'E', [0x13] = 'R', [0x14] = 'T',
    [0x15] = 'Y', [0x16] = 'U', [0x17] = 'I', [0x18] = 'O', [0x19] = 'P', [0x1c] = 0x0d, [0x1d] = 0x11, [0x1e] = 'A', [0x1f] = 'S',
    [0x20] = 'D', [0x21] = 'F', [0x22] = 'G', [0x23] = 'H', [0x24] = 'J', [0x25] = 'K', [0x26] = 'L', [0x2a] = 0x10, [0x2c] = 'Z',
    [0x2d] = 'X', [0x2e] = 'C', [0x2f] = 'V', [0x30] = 'B', [0x31] = 'N', [0x32] = 'M', [0x36] = 0x10, [0x38] = 0x12, [0x39] = ' ',
    [0x3b] = 0x70, [0x3c] = 0x71, [0x3d] = 0x72, [0x3e] = 0x73, [0x3f] = 0x74, [0x40] = 0x75, [0x41] = 0x76, [0x42] = 0x77,
    [0x43] = 0x78, [0x44] = 0x79, [0x57] = 0x7a, [0x58] = 0x7b, [0x9c] = 0x0d, [0x9d] = 0x11, [0xb8] = 0x12,
    [0xc8] = 0x26, [0xcb] = 0x25, [0xcd] = 0x27, [0xd0] = 0x28, [0xc7] = 0x24, [0xcf] = 0x23, [0xc9] = 0x21, [0xd1] = 0x22,
    [0xd2] = 0x2d, [0xd3] = 0x2e,
};
static uint32_t di_CreateDevice(Cpu *c) { wr32(A(2), com_new(vt_did, 0)); return DD_OK; }
static uint32_t di_EnumDevices(Cpu *c) { (void)c; return DD_OK; }
static uint32_t did_GetDeviceState(Cpu *c)
{
    uint32_t n = A(1), o = A(2);
    memset(gp(o), 0, n);
    if (n == 256) for (int k = 0; k < 256; k++) if (dik2vk[k] && host_key_down(dik2vk[k])) wr8(o + k, 0x80);
    return DD_OK;
}
static uint32_t did_GetDeviceData(Cpu *c) { if (A(3)) wr32(A(3), 0); return DD_OK; }
static uint32_t w_DirectInputCreateA(Cpu *c) { wr32(A(2), com_new(vt_di, 0)); lp_log("DirectInputCreateA\n"); return DD_OK; }

static const ApiDef dd_api[] = {
    STDCALL("DDRAW.dll", DirectDrawCreate, 3), STDCALL("DSOUND.dll", DirectSoundCreate, 3),
    STDCALL("DINPUT.dll", DirectInputCreateA, 4), { 0 }
};

#define M3(n) { #n, m_ok, 1 }
void ddraw_init(void)
{
    extern void d3d_init(void); d3d_init();
    api_register(dd_api);
    static const Meth dd[] = {
        { "DD::QueryInterface", dd_QueryInterface, 3 }, { "DD::AddRef", m_addref, 1 }, { "DD::Release", dd_Release, 1 },
        { "DD::Compact", m_ok, 1 }, { "DD::CreateClipper", dd_CreateClipper, 4 }, { "DD::CreatePalette", dd_CreatePalette, 5 },
        { "DD::CreateSurface", dd_CreateSurface, 4 }, { "DD::DuplicateSurface", m_ok, 3 }, { "DD::EnumDisplayModes", dd_EnumDisplayModes, 5 },
        { "DD::EnumSurfaces", m_ok, 5 }, { "DD::FlipToGDISurface", m_ok, 1 }, { "DD::GetCaps", dd_GetCaps, 3 },
        { "DD::GetDisplayMode", dd_GetDisplayMode, 2 }, { "DD::GetFourCCCodes", m_ok, 3 }, { "DD::GetGDISurface", m_ok, 2 },
        { "DD::GetMonitorFrequency", dd_GetMonitorFrequency, 2 }, { "DD::GetScanLine", m_ok, 2 },
        { "DD::GetVerticalBlankStatus", dd_GetVerticalBlankStatus, 2 }, { "DD::Initialize", m_ok, 2 },
        { "DD::RestoreDisplayMode", m_ok, 1 }, { "DD::SetCooperativeLevel", dd_SetCooperativeLevel, 3 },
        { "DD::SetDisplayMode", dd_SetDisplayMode, 4 }, { "DD::WaitForVerticalBlank", dd_WaitForVerticalBlank, 3 },
        { "DD::GetAvailableVidMem", dd_GetAvailableVidMem, 4 },
    };
    vt_dd = make_vtbl(dd, 23);
    {
        Meth d2[24]; memcpy(d2, dd, sizeof d2);
        d2[21].nargs = 6;                          /* IDirectDraw2::SetDisplayMode(w,h,bpp,rate,flags) */
        vt_dd2 = make_vtbl(d2, 24);
    }
    static const Meth d3[] = {
        { "D3D::QueryInterface", m_qi_self, 3 }, { "D3D::AddRef", m_addref, 1 }, { "D3D::Release", dd_Release, 1 },
        { "D3D::Initialize", m_ok, 2 }, { "D3D::EnumDevices", d3d_EnumDevices, 3 }, { "D3D::CreateLight", d3d_CreateLight, 3 },
        { "D3D::CreateMaterial", d3d_CreateMaterial, 3 }, { "D3D::CreateViewport", d3d_CreateViewport, 3 }, { "D3D::FindDevice", m_fail, 3 },
    };
    vt_d3d = make_vtbl(d3, 9);
    static const Meth sf[] = {
        { "DDS::QueryInterface", s_QueryInterface, 3 }, { "DDS::AddRef", m_addref, 1 }, { "DDS::Release", s_Release, 1 },
        { "DDS::AddAttachedSurface", s_AddAttachedSurface, 2 }, { "DDS::AddOverlayDirtyRect", m_ok, 2 }, { "DDS::Blt", s_Blt, 6 },
        { "DDS::BltBatch", m_ok, 4 }, { "DDS::BltFast", s_BltFast, 6 }, { "DDS::DeleteAttachedSurface", m_ok, 3 },
        { "DDS::EnumAttachedSurfaces", m_ok, 3 }, { "DDS::EnumOverlayZOrders", m_ok, 4 }, { "DDS::Flip", s_Flip, 3 },
        { "DDS::GetAttachedSurface", s_GetAttachedSurface, 3 }, { "DDS::GetBltStatus", s_GetBltStatus, 2 },
        { "DDS::GetCaps", s_GetCaps, 2 }, { "DDS::GetClipper", m_ok, 2 }, { "DDS::GetColorKey", s_GetColorKey, 3 },
        { "DDS::GetDC", s_GetDC, 2 }, { "DDS::GetFlipStatus", s_GetFlipStatus, 2 }, { "DDS::GetOverlayPosition", m_ok, 3 },
        { "DDS::GetPalette", s_GetPalette, 2 }, { "DDS::GetPixelFormat", s_GetPixelFormat, 2 },
        { "DDS::GetSurfaceDesc", s_GetSurfaceDesc, 2 }, { "DDS::Initialize", m_ok, 3 }, { "DDS::IsLost", s_IsLost, 1 },
        { "DDS::Lock", s_Lock, 5 }, { "DDS::ReleaseDC", s_ReleaseDC, 2 }, { "DDS::Restore", m_ok, 1 }, { "DDS::SetClipper", m_ok, 2 },
        { "DDS::SetColorKey", s_SetColorKey, 3 }, { "DDS::SetOverlayPosition", m_ok, 3 }, { "DDS::SetPalette", s_SetPalette, 2 },
        { "DDS::Unlock", s_Unlock, 2 }, { "DDS::UpdateOverlay", m_ok, 6 }, { "DDS::UpdateOverlayDisplay", m_ok, 2 },
        { "DDS::UpdateOverlayZOrder", m_ok, 3 },
    };
    vt_surf = make_vtbl(sf, 36);
    static const Meth pl[] = {
        { "DDP::QueryInterface", dd_QueryInterface, 3 }, { "DDP::AddRef", m_addref, 1 }, { "DDP::Release", dd_Release, 1 },
        { "DDP::GetCaps", m_ok, 2 }, { "DDP::GetEntries", p_GetEntries, 5 }, { "DDP::Initialize", m_ok, 4 },
        { "DDP::SetEntries", p_SetEntries, 5 },
    };
    vt_pal = make_vtbl(pl, 7);
    static const Meth cl[] = {
        { "DDC::QueryInterface", dd_QueryInterface, 3 }, { "DDC::AddRef", m_addref, 1 }, { "DDC::Release", dd_Release, 1 },
        { "DDC::GetClipList", m_ok, 4 }, { "DDC::GetHWnd", m_ok, 2 }, { "DDC::Initialize", m_ok, 3 },
        { "DDC::IsClipListChanged", m_ok, 2 }, { "DDC::SetClipList", m_ok, 3 }, { "DDC::SetHWnd", m_ok, 3 },
    };
    vt_clip = make_vtbl(cl, 9);
    static const Meth ds[] = {
        { "DS::QueryInterface", dd_QueryInterface, 3 }, { "DS::AddRef", m_addref, 1 }, { "DS::Release", dd_Release, 1 },
        { "DS::CreateSoundBuffer", ds_CreateSoundBuffer, 4 }, { "DS::GetCaps", ds_GetCaps, 2 },
        { "DS::DuplicateSoundBuffer", ds_DuplicateSoundBuffer, 3 }, { "DS::SetCooperativeLevel", m_ok, 3 },
        { "DS::Compact", m_ok, 1 }, { "DS::GetSpeakerConfig", m_ok, 2 }, { "DS::SetSpeakerConfig", m_ok, 2 }, { "DS::Initialize", m_ok, 2 },
    };
    vt_ds = make_vtbl(ds, 11);
    static const Meth sb[] = {
        { "DSB::QueryInterface", dd_QueryInterface, 3 }, { "DSB::AddRef", m_addref, 1 }, { "DSB::Release", dsb_Release, 1 },
        { "DSB::GetCaps", dsb_GetCaps, 2 }, { "DSB::GetCurrentPosition", dsb_GetCurrentPosition, 3 }, { "DSB::GetFormat", dsb_GetFormat, 4 },
        { "DSB::GetVolume", dsb_GetVolume, 2 }, { "DSB::GetPan", dsb_GetPan, 2 }, { "DSB::GetFrequency", dsb_GetFrequency, 2 },
        { "DSB::GetStatus", dsb_GetStatus, 2 }, { "DSB::Initialize", m_ok, 3 }, { "DSB::Lock", dsb_Lock, 8 },
        { "DSB::Play", dsb_Play, 4 }, { "DSB::SetCurrentPosition", dsb_SetCurrentPosition, 2 }, { "DSB::SetFormat", m_ok, 2 },
        { "DSB::SetVolume", dsb_SetVolume, 2 }, { "DSB::SetPan", dsb_SetPan, 2 }, { "DSB::SetFrequency", dsb_SetFrequency, 2 },
        { "DSB::Stop", dsb_Stop, 1 }, { "DSB::Unlock", dsb_Unlock, 5 }, { "DSB::Restore", m_ok, 1 },
    };
    vt_dsb = make_vtbl(sb, 21);
    static const Meth di[] = {
        { "DI::QueryInterface", dd_QueryInterface, 3 }, { "DI::AddRef", m_addref, 1 }, { "DI::Release", dd_Release, 1 },
        { "DI::CreateDevice", di_CreateDevice, 4 }, { "DI::EnumDevices", di_EnumDevices, 5 }, { "DI::GetDeviceStatus", m_ok, 2 },
        { "DI::RunControlPanel", m_ok, 3 }, { "DI::Initialize", m_ok, 3 },
    };
    vt_di = make_vtbl(di, 8);
    static const Meth dv[] = {
        { "DID::QueryInterface", dd_QueryInterface, 3 }, { "DID::AddRef", m_addref, 1 }, { "DID::Release", dd_Release, 1 },
        { "DID::GetCapabilities", m_ok, 2 }, { "DID::EnumObjects", m_ok, 4 }, { "DID::GetProperty", m_ok, 3 },
        { "DID::SetProperty", m_ok, 3 }, { "DID::Acquire", m_ok, 1 }, { "DID::Unacquire", m_ok, 1 },
        { "DID::GetDeviceState", did_GetDeviceState, 3 }, { "DID::GetDeviceData", did_GetDeviceData, 5 },
        { "DID::SetDataFormat", m_ok, 2 }, { "DID::SetEventNotification", m_ok, 2 }, { "DID::SetCooperativeLevel", m_ok, 3 },
        { "DID::GetObjectInfo", m_ok, 4 }, { "DID::GetDeviceInfo", m_ok, 2 }, { "DID::RunControlPanel", m_ok, 3 },
        { "DID::Initialize", m_ok, 4 },
    };
    vt_did = make_vtbl(dv, 18);
}
