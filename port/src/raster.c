/* Lomax Plus port - programowy rasteryzator trojkatow (zamiast sterownika Direct3D) */
#include "ddraw.h"
#include <math.h>
#include <string.h>

typedef struct { float x, y, z, rhw; uint32_t col, spec; float u, v; } TLV;
extern int g_tex_surf[256];

static inline uint16_t to565(uint32_t c) { return (uint16_t)(((c >> 8) & 0xf800) | ((c >> 5) & 0x07e0) | ((c >> 3) & 0x1f)); }

void raster_tri(Surf *dst, const TLV *a, const TLV *b, const TLV *c, const uint32_t *rs)
{
    float area = (b->x - a->x) * (c->y - a->y) - (b->y - a->y) * (c->x - a->x);
    if (fabsf(area) < 1e-6f) return;
    int minx = (int)floorf(fminf(a->x, fminf(b->x, c->x)));
    int maxx = (int)ceilf(fmaxf(a->x, fmaxf(b->x, c->x)));
    int miny = (int)floorf(fminf(a->y, fminf(b->y, c->y)));
    int maxy = (int)ceilf(fmaxf(a->y, fmaxf(b->y, c->y)));
    if (minx < 0) minx = 0; if (miny < 0) miny = 0;
    if (maxx > dst->w) maxx = dst->w; if (maxy > dst->h) maxy = dst->h;
    if (minx >= maxx || miny >= maxy) return;

    /* tekstura */
    Surf *tx = NULL;
    uint32_t th = rs[1];
    if (th > 0 && th < 256 && g_tex_surf[th]) { tx = &g_s[g_tex_surf[th]]; if (!tx->used || !tx->bits) tx = NULL; }
    uint32_t *pal = (tx && tx->pal) ? pal_rgb[OBJ(tx->pal)] : NULL;
    int ckey = tx && (tx->has_ckey || rs[41]);
    uint32_t key = tx ? tx->ckey_lo : 0;
    uint8_t *tbits = tx ? gp(tx->bits) : NULL;
    int tw = tx ? tx->w : 1, tht = tx ? tx->h : 1;

    float inv = 1.0f / area;
    uint8_t *dbits = gp(dst->bits);
    for (int y = miny; y < maxy; y++) {
        float py = y + 0.5f;
        for (int x = minx; x < maxx; x++) {
            float px = x + 0.5f;
            float w0 = ((b->x - px) * (c->y - py) - (b->y - py) * (c->x - px)) * inv;
            float w1 = ((c->x - px) * (a->y - py) - (c->y - py) * (a->x - px)) * inv;
            float w2 = 1.0f - w0 - w1;
            if (w0 < 0 || w1 < 0 || w2 < 0) continue;
            uint32_t out;
            if (tx) {
                float u = w0 * a->u + w1 * b->u + w2 * c->u, v = w0 * a->v + w1 * b->v + w2 * c->v;
                int tu = (int)(u * tw), tv = (int)(v * tht);
                if (tu < 0) tu = 0; else if (tu >= tw) tu = tw - 1;
                if (tv < 0) tv = 0; else if (tv >= tht) tv = tht - 1;
                if (tx->bpp == 8) {
                    uint8_t idx = tbits[tv * tx->pitch + tu];
                    if (ckey && idx == (uint8_t)key) continue;
                    if (dst->bpp == 8) { dbits[y * dst->pitch + x] = idx; continue; }
                    out = pal ? pal[idx] : idx * 0x010101u;
                } else if (tx->bpp == 16) {
                    uint16_t p; memcpy(&p, tbits + tv * tx->pitch + tu * 2, 2);
                    if (ckey && p == (uint16_t)key) continue;
                    if (dst->bpp == 16) { memcpy(dbits + y * dst->pitch + x * 2, &p, 2); continue; }
                    out = ((p & 0xf800) << 8) | ((p & 0x7e0) << 5) | ((p & 0x1f) << 3);
                } else {
                    memcpy(&out, tbits + tv * tx->pitch + tu * 4, 4);
                    if (ckey && (out & 0xffffff) == (key & 0xffffff)) continue;
                }
            } else out = a->col & 0xffffff;
            if (dst->bpp == 32) memcpy(dbits + y * dst->pitch + x * 4, &out, 4);
            else if (dst->bpp == 16) { uint16_t p = to565(out); memcpy(dbits + y * dst->pitch + x * 2, &p, 2); }
            else dbits[y * dst->pitch + x] = (uint8_t)out;
        }
    }
}
