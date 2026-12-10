/* Lomax Plus port - GDI32 (HLE): DC okien -> obraz hosta, reszta minimalnie */
#include "win32.h"
#include "host.h"
#include <stdlib.h>
#include <string.h>

#define A(i) arg(c, i)
int g_desk_bpp = 16;

enum { GO_FREE, GO_DC, GO_BITMAP, GO_BRUSH, GO_PEN, GO_FONT, GO_STOCK };
typedef struct { int type; uint32_t hwnd, bmp, surf; int w, h, bpp; uint32_t bits; uint32_t textcolor, bkcolor; int bkmode; } GObj;
#define MAXGO 256
static GObj g_go[MAXGO];
#define HGDI_BASE 0x00c00000u
static GObj *G(uint32_t h) { uint32_t i = (h - HGDI_BASE) / 16; if (h < HGDI_BASE || i >= MAXGO || !g_go[i].type) return NULL; return &g_go[i]; }
static uint32_t go_new(int type) { for (int i = 1; i < MAXGO; i++) if (!g_go[i].type) { memset(&g_go[i], 0, sizeof g_go[i]); g_go[i].type = type; return HGDI_BASE + i * 16; } return 0; }

static uint32_t g_wdc[16][2];
uint32_t gdi_window_dc(uint32_t hwnd)
{
    for (int i = 0; i < 16; i++) if (g_wdc[i][0] == hwnd && g_wdc[i][1]) return g_wdc[i][1];
    for (int i = 0; i < 16; i++) if (!g_wdc[i][1]) { g_wdc[i][0] = hwnd; g_wdc[i][1] = go_new(GO_DC); G(g_wdc[i][1])->hwnd = hwnd ? hwnd : 1; return g_wdc[i][1]; }
    return go_new(GO_DC);
}

/* ----- obraz */
static uint32_t *g_conv; static int g_conv_n;

static void present_dib(uint32_t bits, uint32_t bi, int sx, int sy, int sw, int shh)
{
    int w = (int32_t)rd32(bi + 4), h = (int32_t)rd32(bi + 8), bpp = rd16(bi + 14);
    int topdown = h < 0; if (topdown) h = -h;
    if (sw <= 0 || shh <= 0) return;
    if (g_conv_n < sw * shh) { free(g_conv); g_conv = malloc(sw * shh * 4); g_conv_n = sw * shh; }
    if (bpp == 32) {
        for (int y = 0; y < shh; y++) {
            int row = topdown ? sy + y : h - 1 - (sy + y);
            memcpy(g_conv + y * sw, gp(bits + (row * w + sx) * 4), sw * 4);
        }
    } else if (bpp == 8) {
        uint32_t pal = bi + rd32(bi);
        int stride = (w + 3) & ~3;
        for (int y = 0; y < shh; y++) {
            int row = topdown ? sy + y : h - 1 - (sy + y);
            uint8_t *s = gp(bits + row * stride + sx);
            for (int x = 0; x < sw; x++) { uint32_t q = rd32(pal + s[x] * 4); g_conv[y * sw + x] = q & 0xffffff; }
        }
    } else return;
    host_present(g_conv, sw, shh, sw);
}

/* DC powierzchni DirectDraw: gra laduje tak grafiki (GetDC + StretchDIBits) */
#include "ddraw.h"
uint32_t gdi_surface_dc(uint32_t surf)
{
    uint32_t h = go_new(GO_DC); G(h)->surf = surf; return h;
}
void gdi_release_dc(uint32_t h) { GObj *o = G(h); if (o && o->surf) o->type = GO_FREE; }

static void dib_to_surface(Surf *d, int dx, int dy, int dw, int dh, uint32_t bits, uint32_t bi, int sx, int sy, int sw, int shh)
{
    int w = (int32_t)rd32(bi + 4), h = (int32_t)rd32(bi + 8), bpp = rd16(bi + 14);
    int topdown = h < 0; if (topdown) h = -h;
    int stride = ((w * bpp / 8) + 3) & ~3;
    uint32_t pal = bi + rd32(bi);
    int ncol = (int)rd32(bi + 32); if (!ncol && bpp <= 8) ncol = 1 << bpp;
    uint32_t lut[256];
    if (bpp <= 8) for (int i = 0; i < 256; i++) lut[i] = i < ncol ? (rd32(pal + i * 4) & 0xffffff) : 0;
    if (dw <= 0 || dh <= 0 || sw <= 0 || shh <= 0) return;
    for (int y = 0; y < dh; y++) {
        int ty = dy + y; if (ty < 0 || ty >= d->h) continue;
        int fy = sy + y * shh / dh; if (fy < 0 || fy >= h) continue;
        int row = topdown ? fy : h - 1 - fy;
        uint8_t *src = gp(bits + row * stride);
        uint8_t *dst = gp(d->bits + ty * d->pitch);
        for (int x = 0; x < dw; x++) {
            int tx = dx + x; if (tx < 0 || tx >= d->w) continue;
            int fx = sx + x * sw / dw; if (fx < 0 || fx >= w) continue;
            uint32_t rgb; int idx = -1;
            if (bpp == 8) { idx = src[fx]; rgb = lut[idx]; }
            else if (bpp == 4) { idx = (src[fx >> 1] >> ((fx & 1) ? 0 : 4)) & 15; rgb = lut[idx]; }
            else if (bpp == 24) rgb = src[fx * 3] | (src[fx * 3 + 1] << 8) | (src[fx * 3 + 2] << 16);
            else if (bpp == 32) memcpy(&rgb, src + fx * 4, 4);
            else continue;
            if (d->bpp == 32) { rgb &= 0xffffff; memcpy(dst + tx * 4, &rgb, 4); }
            else if (d->bpp == 16) { uint16_t p = (uint16_t)(((rgb >> 8) & 0xf800) | ((rgb >> 5) & 0x7e0) | ((rgb >> 3) & 0x1f)); memcpy(dst + tx * 2, &p, 2); }
            else dst[tx] = (uint8_t)(idx >= 0 ? idx : 0);
        }
    }
}

static uint32_t w_StretchDIBits(Cpu *c)
{
    GObj *dc = G(A(0));
    int sw = (int)A(7), sh = (int)A(8);
    if (dc && dc->surf) { Surf *s = SF(dc->surf); if (s) dib_to_surface(s, (int)A(1), (int)A(2), (int)A(3), (int)A(4), A(9), A(10), (int)A(5), (int)A(6), sw, sh); }
    else if (dc && dc->hwnd && sw >= 160) present_dib(A(9), A(10), (int)A(5), (int)A(6), sw, sh);
    return sh;
}

/* ----- tekst (OSD Lomax Plus): przekaz do hosta */
static uint32_t w_TextOutA(Cpu *c)
{
    char s[256]; int n = (int)A(4); if (n > 255) n = 255; memcpy(s, gstr(A(3)), n); s[n] = 0;
    if (!strncmp(s, "FPS:", 4)) host_osd(NULL, atoi(s + 5)); else host_osd(s, -1);
    return 1;
}
static uint32_t w_TextOutW(Cpu *c)
{
    /* UTF-16 -> UTF-8 */
    char s[512]; int j = 0, n = (int)A(4);
    for (int i = 0; i < n && j < 500; i++) {
        uint16_t ch = rd16(A(3) + i * 2);
        if (ch < 0x80) s[j++] = (char)ch;
        else if (ch < 0x800) { s[j++] = (char)(0xc0 | (ch >> 6)); s[j++] = (char)(0x80 | (ch & 63)); }
        else { s[j++] = (char)(0xe0 | (ch >> 12)); s[j++] = (char)(0x80 | ((ch >> 6) & 63)); s[j++] = (char)(0x80 | (ch & 63)); }
    }
    s[j] = 0;
    host_osd(s, -1);
    return 1;
}

static uint32_t w_GetDeviceCaps(Cpu *c)
{
    switch (A(1)) {
    case 8: return host_screen_w(); case 10: return host_screen_h();
    case 12: return g_desk_bpp; case 14: return 1; case 24: return 0x100; case 38: return 0x7e99;
    case 88: case 90: return 96; case 104: return 0; case 108: return 0;
    }
    return 0;
}
static uint32_t w_CreateCompatibleDC(Cpu *c) { (void)c; return go_new(GO_DC); }
static uint32_t w_DeleteDC(Cpu *c) { GObj *o = G(A(0)); if (o) o->type = GO_FREE; return 1; }
static uint32_t w_DeleteObject(Cpu *c) { GObj *o = G(A(0)); if (o && o->type != GO_STOCK) { if (o->bits) g_free(o->bits); o->type = GO_FREE; } return 1; }
static uint32_t w_GetStockObject(Cpu *c) { uint32_t h = go_new(GO_STOCK); (void)c; return h; }
static uint32_t w_SelectObject(Cpu *c) { GObj *d = G(A(0)), *o = G(A(1)); uint32_t old = 0; if (d && o && o->type == GO_BITMAP) { old = d->bmp; d->bmp = A(1); } return old ? old : go_new(GO_STOCK); }
static uint32_t w_CreateSolidBrush(Cpu *c) { (void)c; return go_new(GO_BRUSH); }
static uint32_t w_CreatePen(Cpu *c) { (void)c; return go_new(GO_PEN); }
static uint32_t w_CreateBitmap(Cpu *c)
{
    uint32_t h = go_new(GO_BITMAP); GObj *o = G(h);
    o->w = (int)A(0); o->h = (int)A(1); o->bpp = (int)(A(2) * A(3));
    o->bits = g_alloc((o->w * o->bpp / 8 + 4) * o->h + 16);
    if (A(4)) memcpy(gp(o->bits), gp(A(4)), o->w * o->bpp / 8 * o->h);
    return h;
}
static uint32_t w_CreateDIBitmap(Cpu *c)
{
    uint32_t bih = A(1);
    uint32_t h = go_new(GO_BITMAP); GObj *o = G(h);
    o->w = (int)rd32(bih + 4); o->h = (int)rd32(bih + 8); if (o->h < 0) o->h = -o->h; o->bpp = rd16(bih + 14);
    return h;
}
static uint32_t w_GetObjectA(Cpu *c)
{
    GObj *o = G(A(0)); uint32_t out = A(2);
    if (!o || !out) return 0;
    if (o->type == GO_BITMAP && A(1) >= 24) {
        memset(gp(out), 0, 24);
        wr32(out + 4, o->w); wr32(out + 8, o->h); wr32(out + 12, o->w * o->bpp / 8); wr16(out + 16, 1); wr16(out + 18, o->bpp);
        wr32(out + 20, o->bits);
        return 24;
    }
    memset(gp(out), 0, A(1));
    return A(1);
}
static uint32_t w_GetSystemPaletteEntries(Cpu *c) { memset(gp(A(3)), 0, A(2) * 4); return A(2); }
#define RET1(n) static uint32_t w_##n(Cpu *c) { (void)c; return 1; }
RET1(BitBlt) RET1(PatBlt) RET1(SetPixel) RET1(Rectangle) RET1(SaveDC) RET1(RestoreDC) RET1(SetMapMode)
RET1(SetViewportExtEx) RET1(ScaleViewportExtEx) RET1(OffsetViewportOrgEx) RET1(SetWindowExtEx) RET1(ScaleWindowExtEx)
RET1(SetViewportOrgEx) RET1(IntersectClipRect) RET1(PtVisible) RET1(RectVisible) RET1(ExtTextOutA) RET1(Escape)
RET1(SetBrushOrgEx)
static uint32_t w_SetBkMode(Cpu *c) { (void)c; return 1; }
static uint32_t w_SetTextColor(Cpu *c) { (void)c; return 0; }
static uint32_t w_SetBkColor(Cpu *c) { (void)c; return 0; }
static uint32_t w_SetStretchBltMode(Cpu *c) { (void)c; return 3; }
static uint32_t w_GetPixel(Cpu *c) { (void)c; return 0; }
static uint32_t w_GetClipBox(Cpu *c) { uint32_t r = A(1); wr32(r, 0); wr32(r + 4, 0); wr32(r + 8, 640); wr32(r + 12, 480); return 2; }
static uint32_t w_GetTextExtentPointA(Cpu *c) { wr32(A(3), A(2) * 8); wr32(A(3) + 4, 16); return 1; }

#define Gd(n, k) STDCALL("GDI32.dll", n, k)
static const ApiDef g32[] = {
    Gd(StretchDIBits, 13), Gd(TextOutA, 5), Gd(TextOutW, 5), Gd(GetDeviceCaps, 2), Gd(CreateCompatibleDC, 1),
    Gd(DeleteDC, 1), Gd(DeleteObject, 1), Gd(GetStockObject, 1), Gd(SelectObject, 2), Gd(CreateSolidBrush, 1),
    Gd(CreatePen, 3), Gd(CreateBitmap, 5), Gd(CreateDIBitmap, 6), Gd(GetObjectA, 3), Gd(GetSystemPaletteEntries, 4),
    Gd(BitBlt, 9), Gd(PatBlt, 6), Gd(SetPixel, 4), Gd(Rectangle, 5), Gd(SaveDC, 1), Gd(RestoreDC, 2), Gd(SetMapMode, 2),
    Gd(SetViewportExtEx, 4), Gd(ScaleViewportExtEx, 6), Gd(OffsetViewportOrgEx, 4), Gd(SetWindowExtEx, 4),
    Gd(ScaleWindowExtEx, 6), Gd(SetViewportOrgEx, 4), Gd(IntersectClipRect, 5), Gd(PtVisible, 3), Gd(RectVisible, 2),
    Gd(ExtTextOutA, 8), Gd(Escape, 5), Gd(SetBrushOrgEx, 4), Gd(SetBkMode, 2), Gd(SetTextColor, 2), Gd(SetBkColor, 2),
    Gd(SetStretchBltMode, 2), Gd(GetPixel, 3), Gd(GetClipBox, 2), Gd(GetTextExtentPointA, 4),
    { 0 }
};
void gdi32_init(void) { api_register(g32); }
