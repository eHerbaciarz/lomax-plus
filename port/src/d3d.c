/* Lomax Plus port - Direct3D (DX3, bufory wykonawcze) z programowym rasteryzatorem */
#include "ddraw.h"
#include "host.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define A(i) arg(c, i)
#define DD_OK 0
#define DDERR_GENERIC 0x80004005u

static uint32_t vt_dev, vt_vp, vt_mat, vt_tex, vt_eb, vt_light;

/* ------------------------------------------------ obiekty */
typedef struct { int used; uint32_t buf, size, vtx_off, vtx_cnt, ins_off, ins_len; } EBuf;
typedef struct { int used; float x, y, w, h, scx, scy, minz, maxz; uint32_t bg_mat; } VPort;
typedef struct { int used; float r, g, b, a; } Mat;
static EBuf g_eb[32];
static VPort g_vp[8];
static Mat g_mat[64];
static float g_matrix[64][16];
static int g_nmatrix = 1;
static uint32_t g_dev_obj, g_target;           /* powierzchnia docelowa urzadzenia */
int g_tex_surf[256];                    /* uchwyt tekstury -> indeks powierzchni */
static uint32_t g_tex_obj[MAXS];

uint32_t d3d_surface_qi(uint32_t surf, int idx, uint32_t guid)
{
    uint32_t g = rd32(guid);
    if (g == 0xa4665c60 || g == 0xf2086b20 || g == 0x84e63de0 || g == 0x881949a1) {
        if (!g_dev_obj) g_dev_obj = com_new(vt_dev, 0);
        g_target = surf;
        lp_log("D3D: urzadzenie na powierzchni %08x\n", surf);
        return g_dev_obj;
    }
    if (g == 0x2cdcd9e0) {                     /* IID_IDirect3DTexture */
        if (!g_tex_obj[idx]) g_tex_obj[idx] = com_new(vt_tex, idx);
        return g_tex_obj[idx];
    }
    return 0;
}

static uint32_t m_release0(Cpu *c) { (void)c; return 0; }
static uint32_t m_qi(Cpu *c) { wr32(A(2), A(0)); return DD_OK; }

/* IDirect3D */
uint32_t d3d_CreateLight(Cpu *c) { wr32(A(1), com_new(vt_light, 0)); return DD_OK; }
uint32_t d3d_CreateMaterial(Cpu *c) { int i; for (i = 1; i < 64 && g_mat[i].used; i++); g_mat[i].used = 1; wr32(A(1), com_new(vt_mat, i)); return DD_OK; }
uint32_t d3d_CreateViewport(Cpu *c) { int i; for (i = 1; i < 8 && g_vp[i].used; i++); g_vp[i].used = 1; wr32(A(1), com_new(vt_vp, i)); return DD_OK; }

/* materialy */
static uint32_t mat_SetMaterial(Cpu *c) { Mat *m = &g_mat[OBJ(A(0))]; uint32_t d = A(1); float f[4]; memcpy(f, gp(d + 4), 16); m->r = f[0]; m->g = f[1]; m->b = f[2]; m->a = f[3]; return DD_OK; }
static uint32_t mat_GetHandle(Cpu *c) { wr32(A(2), (uint32_t)OBJ(A(0))); return DD_OK; }

/* viewport */
static uint32_t vp_SetViewport(Cpu *c)
{
    VPort *v = &g_vp[OBJ(A(0))]; uint32_t d = A(1);
    v->x = (float)rd32(d + 4); v->y = (float)rd32(d + 8); v->w = (float)rd32(d + 12); v->h = (float)rd32(d + 16);
    memcpy(&v->scx, gp(d + 20), 4); memcpy(&v->scy, gp(d + 24), 4);
    return DD_OK;
}
static uint32_t vp_GetViewport(Cpu *c)
{
    VPort *v = &g_vp[OBJ(A(0))]; uint32_t d = A(1);
    wr32(d + 4, (uint32_t)v->x); wr32(d + 8, (uint32_t)v->y); wr32(d + 12, (uint32_t)v->w); wr32(d + 16, (uint32_t)v->h);
    return DD_OK;
}
static uint32_t vp_SetBackground(Cpu *c) { g_vp[OBJ(A(0))].bg_mat = A(1); return DD_OK; }
static void surf_fill(Surf *s, int x0, int y0, int x1, int y1, uint32_t col)
{
    if (!s) return;
    if (x0 < 0) x0 = 0; if (y0 < 0) y0 = 0; if (x1 > s->w) x1 = s->w; if (y1 > s->h) y1 = s->h;
    for (int y = y0; y < y1; y++) {
        uint8_t *p = gp(s->bits + y * s->pitch);
        for (int x = x0; x < x1; x++) {
            if (s->bpp == 8) p[x] = (uint8_t)col;
            else if (s->bpp == 16) { uint16_t v = (uint16_t)col; memcpy(p + x * 2, &v, 2); }
            else memcpy(p + x * 4, &col, 4);
        }
    }
}
static int g_stat_clear;
static uint32_t vp_Clear(Cpu *c)
{
    Surf *t = SF(g_target);
    uint32_t n = A(1), r = A(2), fl = A(3);
    for (uint32_t i = 0; i < n; i++) {
        int x0 = (int)rd32(r + i * 16), y0 = (int)rd32(r + i * 16 + 4), x1 = (int)rd32(r + i * 16 + 8), y1 = (int)rd32(r + i * 16 + 12);
        if (fl & 1) surf_fill(t, x0, y0, x1, y1, 0);
        if ((fl & 2) && t && t->zbuf) surf_fill(SF(t->zbuf), x0, y0, x1, y1, 0xffffffffu);
    }
    g_stat_clear++;
    if (getenv("LP_DBGBLT") && host_ticks() > (uint32_t)atoi(getenv("LP_DBGBLT"))) { static int n; if (n++ < 20) lp_log("VP Clear n=%u fl=%x r0=%d,%d-%d,%d\n", n, fl, (int)rd32(r), (int)rd32(r+4), (int)rd32(r+8), (int)rd32(r+12)); }
    return DD_OK;
}

/* tekstury */
static uint32_t tex_GetHandle(Cpu *c)
{
    int idx = OBJ(A(0));
    for (int h = 1; h < 256; h++) if (g_tex_surf[h] == idx) { wr32(A(2), h); return DD_OK; }
    for (int h = 1; h < 256; h++) if (!g_tex_surf[h]) { g_tex_surf[h] = idx; wr32(A(2), h); return DD_OK; }
    return DDERR_GENERIC;
}
static uint32_t tex_Load(Cpu *c)
{
    Surf *d = &g_s[OBJ(A(0))], *s = &g_s[OBJ(A(1))];
    if (d->used && s->used && d->bits && s->bits) {
        int n = (d->pitch * d->h < s->pitch * s->h) ? d->pitch * d->h : s->pitch * s->h;
        memcpy(gp(d->bits), gp(s->bits), n);
        d->pal = s->pal; d->has_ckey = s->has_ckey; d->ckey_lo = s->ckey_lo;
    }
    return DD_OK;
}

/* bufory wykonawcze */
static uint32_t dev_CreateExecuteBuffer(Cpu *c)
{
    uint32_t d = A(1);
    int i; for (i = 1; i < 32 && g_eb[i].used; i++);
    EBuf *e = &g_eb[i]; memset(e, 0, sizeof *e);
    e->used = 1; e->size = rd32(d + 12); e->buf = g_alloc(e->size + 16);
    wr32(A(2), com_new(vt_eb, i));
    lp_log("D3D: bufor wykonawczy %u B\n", e->size);
    return DD_OK;
}
static uint32_t eb_Lock(Cpu *c)
{
    EBuf *e = &g_eb[OBJ(A(0))]; uint32_t d = A(1);
    wr32(d + 4, 1); wr32(d + 8, 0); wr32(d + 12, e->size); wr32(d + 16, e->buf);
    return DD_OK;
}
static uint32_t eb_SetExecuteData(Cpu *c)
{
    EBuf *e = &g_eb[OBJ(A(0))]; uint32_t d = A(1);
    e->vtx_off = rd32(d + 4); e->vtx_cnt = rd32(d + 8); e->ins_off = rd32(d + 12); e->ins_len = rd32(d + 16);
    return DD_OK;
}
static uint32_t eb_GetExecuteData(Cpu *c)
{
    EBuf *e = &g_eb[OBJ(A(0))]; uint32_t d = A(1);
    wr32(d + 4, e->vtx_off); wr32(d + 8, e->vtx_cnt); wr32(d + 12, e->ins_off); wr32(d + 16, e->ins_len);
    return DD_OK;
}

/* macierze */
static uint32_t dev_CreateMatrix(Cpu *c) { int h = g_nmatrix < 63 ? g_nmatrix++ : 63; memset(g_matrix[h], 0, 64); for (int k = 0; k < 4; k++) g_matrix[h][k * 5] = 1; wr32(A(1), h); return DD_OK; }
static uint32_t dev_SetMatrix(Cpu *c) { if (A(1) < 64) memcpy(g_matrix[A(1)], gp(A(2)), 64); return DD_OK; }
static uint32_t dev_GetMatrix(Cpu *c) { if (A(1) < 64) memcpy(gp(A(2)), g_matrix[A(1)], 64); return DD_OK; }

/* formaty tekstur: 8-bit z palata i 16-bit 565 */
static uint32_t dev_EnumTextureFormats(Cpu *c)
{
    uint32_t d = g_alloc(108);
    for (int f = 0; f < 2; f++) {
        memset(gp(d), 0, 108);
        wr32(d, 108); wr32(d + 4, 0x1000 | 1); wr32(d + 104, 0x1000);
        uint32_t pf = d + 72; wr32(pf, 32);
        if (f == 0) { wr32(pf + 4, 0x20 | 0x40); wr32(pf + 12, 8); }
        else { wr32(pf + 4, 0x40); wr32(pf + 12, 16); wr32(pf + 16, 0xf800); wr32(pf + 20, 0x07e0); wr32(pf + 24, 0x001f); }
        if (!guest_call(A(1), 2, d, A(2))) break;
    }
    g_free(d);
    return DD_OK;
}
static uint32_t dev_GetCaps(Cpu *c)
{
    for (int k = 1; k <= 2; k++) if (A(k)) { uint32_t n = rd32(A(k)); memset(gp(A(k) + 4), 0, n > 4 ? n - 4 : 0); }
    if (A(2)) { wr32(A(2) + 4, 0x7ff); wr32(A(2) + 8, 2); }
    return DD_OK;
}

/* ------------------------------------------------ wykonanie */
typedef struct { float x, y, z, rhw; uint32_t col, spec; float u, v; } TLV;
static TLV g_v[4096];
static uint32_t g_rs[64];                  /* stany renderowania */
static int g_lightstate_mat;
static unsigned g_stat_op[16], g_stat_tri, g_stat_exec;

void raster_tri(Surf *dst, const TLV *a, const TLV *b, const TLV *c3, const uint32_t *rs);

static void process_vertices(EBuf *e, uint32_t flags, int start, int dest, int count)
{
    uint32_t src = e->buf + e->vtx_off;
    int op = flags & 7;
    for (int i = 0; i < count; i++) {
        int di = dest + i; if (di < 0 || di >= 4096) continue;
        uint32_t v = src + (uint32_t)(start + i) * 32;
        if (op == 2) { memcpy(&g_v[di], gp(v), 32); continue; }
        /* TRANSFORM / TRANSFORMLIGHT: D3DVERTEX lub D3DLVERTEX -> mnozenie przez world*view*proj (uchwyty 1..3) */
        float p[4]; memcpy(p, gp(v), 12); p[3] = 1;
        float t[4] = { 0, 0, 0, 0 };
        float m[16]; memcpy(m, g_matrix[1], 64);
        float r1[16], r2[16];
        for (int rr = 0; rr < 4; rr++) for (int cc = 0; cc < 4; cc++) { r1[rr * 4 + cc] = 0; for (int k = 0; k < 4; k++) r1[rr * 4 + cc] += m[rr * 4 + k] * g_matrix[2][k * 4 + cc]; }
        for (int rr = 0; rr < 4; rr++) for (int cc = 0; cc < 4; cc++) { r2[rr * 4 + cc] = 0; for (int k = 0; k < 4; k++) r2[rr * 4 + cc] += r1[rr * 4 + k] * g_matrix[3][k * 4 + cc]; }
        for (int cc = 0; cc < 4; cc++) for (int k = 0; k < 4; k++) t[cc] += p[k] * r2[k * 4 + cc];
        float w = t[3] ? t[3] : 1;
        VPort *vp = &g_vp[1];
        g_v[di].x = vp->x + vp->w / 2 + t[0] / w * vp->scx;
        g_v[di].y = vp->y + vp->h / 2 - t[1] / w * vp->scy;
        g_v[di].z = t[2] / w; g_v[di].rhw = 1 / w;
        if (op == 1) { uint32_t q; memcpy(&q, gp(v + 16), 4); g_v[di].col = q; memcpy(&g_v[di].u, gp(v + 24), 8); }
        else { g_v[di].col = 0xffffffff; memcpy(&g_v[di].u, gp(v + 24), 8); }
        g_v[di].spec = 0;
    }
}

static uint32_t dev_Execute(Cpu *c)
{
    EBuf *e = &g_eb[OBJ(A(1))];
    Surf *dst = SF(g_target);
    uint32_t p = e->buf + e->ins_off, end = p + e->ins_len;
    g_stat_exec++;
    while (p < end) {
        uint8_t op = rd8(p), sz = rd8(p + 1); uint16_t cnt = rd16(p + 2);
        uint32_t d = p + 4;
        if (op < 16) g_stat_op[op]++;
        switch (op) {
        case 3:   /* TRIANGLE */
            for (int i = 0; i < cnt; i++, d += sz) {
                uint16_t a = rd16(d), b = rd16(d + 2), cc = rd16(d + 4);
                if (a < 4096 && b < 4096 && cc < 4096 && dst) raster_tri(dst, &g_v[a], &g_v[b], &g_v[cc], g_rs);
                g_stat_tri++;
            }
            break;
        case 7:   /* STATELIGHT */
            for (int i = 0; i < cnt; i++, d += sz) if (rd32(d) == 1) g_lightstate_mat = (int)rd32(d + 4);
            break;
        case 8:   /* STATERENDER */
            for (int i = 0; i < cnt; i++, d += sz) { uint32_t k = rd32(d); if (k < 64) g_rs[k] = rd32(d + 4); }
            break;
        case 9:   /* PROCESSVERTICES */
            for (int i = 0; i < cnt; i++, d += sz) process_vertices(e, rd32(d), rd16(d + 4), rd16(d + 6), (int)rd32(d + 8));
            break;
        case 10:  /* TEXTURELOAD */
            for (int i = 0; i < cnt; i++, d += sz) {
                int hd = (int)rd32(d), hs = (int)rd32(d + 4);
                if (hd > 0 && hd < 256 && hs > 0 && hs < 256) {
                    Surf *sd = &g_s[g_tex_surf[hd]], *ss = &g_s[g_tex_surf[hs]];
                    if (sd->used && ss->used) memcpy(gp(sd->bits), gp(ss->bits), sd->pitch * sd->h < ss->pitch * ss->h ? sd->pitch * sd->h : ss->pitch * ss->h);
                }
            }
            break;
        case 11: goto done;   /* EXIT */
        case 12:  /* BRANCHFORWARD: bez statusu - nigdy nie skacz gdy bNegate=0 */
            for (int i = 0; i < cnt; i++, d += sz) {
                uint8_t neg = rd8(d + 24); uint32_t off = rd32(d + 28);
                if (neg && off) { p = p + off; goto next; }
            }
            break;
        default: break;
        }
        p = d;
        if (sz * cnt + 4 != (int)(d - p + 4) && 0) {}
        p = p;    /* d juz wskazuje za danymi */
        p = d;
        continue;
    next:;
    }
done:
    if (g_verbose && (g_stat_exec % 300) == 1) {
        lp_log("D3D exec %u: tri %u, op:", g_stat_exec, g_stat_tri);
        for (int i = 0; i < 16; i++) if (g_stat_op[i]) lp_log(" %d:%u", i, g_stat_op[i]);
        lp_log(" rs tex=%u blend=%u/%u ckey=%u\n", g_rs[1], g_rs[19], g_rs[20], g_rs[41]);
    }
    return DD_OK;
}

static uint32_t dev_BeginScene(Cpu *c) { (void)c; return DD_OK; }
static uint32_t dev_EndScene(Cpu *c) { (void)c; return DD_OK; }

void d3d_init(void)
{
    static const Meth dv[] = {
        { "D3DDev::QueryInterface", m_qi, 3 }, { "D3DDev::AddRef", m_addref, 1 }, { "D3DDev::Release", m_release0, 1 },
        { "D3DDev::Initialize", m_ok, 4 }, { "D3DDev::GetCaps", dev_GetCaps, 3 }, { "D3DDev::SwapTextureHandles", m_ok, 3 },
        { "D3DDev::CreateExecuteBuffer", dev_CreateExecuteBuffer, 4 }, { "D3DDev::GetStats", m_ok, 2 },
        { "D3DDev::Execute", dev_Execute, 4 }, { "D3DDev::AddViewport", m_ok, 2 }, { "D3DDev::DeleteViewport", m_ok, 2 },
        { "D3DDev::NextViewport", m_ok, 4 }, { "D3DDev::Pick", m_ok, 5 }, { "D3DDev::GetPickRecords", m_ok, 3 },
        { "D3DDev::EnumTextureFormats", dev_EnumTextureFormats, 3 }, { "D3DDev::CreateMatrix", dev_CreateMatrix, 2 },
        { "D3DDev::SetMatrix", dev_SetMatrix, 3 }, { "D3DDev::GetMatrix", dev_GetMatrix, 3 }, { "D3DDev::DeleteMatrix", m_ok, 2 },
        { "D3DDev::BeginScene", dev_BeginScene, 1 }, { "D3DDev::EndScene", dev_EndScene, 1 }, { "D3DDev::GetDirect3D", m_ok, 2 },
    };
    vt_dev = make_vtbl(dv, 22);
    static const Meth vp[] = {
        { "D3DVP::QueryInterface", m_qi, 3 }, { "D3DVP::AddRef", m_addref, 1 }, { "D3DVP::Release", m_release0, 1 },
        { "D3DVP::Initialize", m_ok, 2 }, { "D3DVP::GetViewport", vp_GetViewport, 2 }, { "D3DVP::SetViewport", vp_SetViewport, 2 },
        { "D3DVP::TransformVertices", m_ok, 5 }, { "D3DVP::LightElements", m_ok, 3 }, { "D3DVP::SetBackground", vp_SetBackground, 2 },
        { "D3DVP::GetBackground", m_ok, 3 }, { "D3DVP::SetBackgroundDepth", m_ok, 2 }, { "D3DVP::GetBackgroundDepth", m_ok, 3 },
        { "D3DVP::Clear", vp_Clear, 4 }, { "D3DVP::AddLight", m_ok, 2 }, { "D3DVP::DeleteLight", m_ok, 2 }, { "D3DVP::NextLight", m_ok, 4 },
    };
    vt_vp = make_vtbl(vp, 16);
    static const Meth mt[] = {
        { "D3DMat::QueryInterface", m_qi, 3 }, { "D3DMat::AddRef", m_addref, 1 }, { "D3DMat::Release", m_release0, 1 },
        { "D3DMat::Initialize", m_ok, 2 }, { "D3DMat::SetMaterial", mat_SetMaterial, 2 }, { "D3DMat::GetMaterial", m_ok, 2 },
        { "D3DMat::GetHandle", mat_GetHandle, 3 }, { "D3DMat::Reserve", m_ok, 1 }, { "D3DMat::Unreserve", m_ok, 1 },
    };
    vt_mat = make_vtbl(mt, 9);
    static const Meth tx[] = {
        { "D3DTex::QueryInterface", m_qi, 3 }, { "D3DTex::AddRef", m_addref, 1 }, { "D3DTex::Release", m_release0, 1 },
        { "D3DTex::Initialize", m_ok, 3 }, { "D3DTex::GetHandle", tex_GetHandle, 3 }, { "D3DTex::PaletteChanged", m_ok, 3 },
        { "D3DTex::Load", tex_Load, 2 }, { "D3DTex::Unload", m_ok, 1 },
    };
    vt_tex = make_vtbl(tx, 8);
    static const Meth eb[] = {
        { "D3DEB::QueryInterface", m_qi, 3 }, { "D3DEB::AddRef", m_addref, 1 }, { "D3DEB::Release", m_release0, 1 },
        { "D3DEB::Initialize", m_ok, 3 }, { "D3DEB::Lock", eb_Lock, 2 }, { "D3DEB::Unlock", m_ok, 1 },
        { "D3DEB::SetExecuteData", eb_SetExecuteData, 2 }, { "D3DEB::GetExecuteData", eb_GetExecuteData, 2 },
        { "D3DEB::Validate", m_ok, 5 }, { "D3DEB::Optimize", m_ok, 2 },
    };
    vt_eb = make_vtbl(eb, 10);
    static const Meth lt[] = {
        { "D3DLight::QueryInterface", m_qi, 3 }, { "D3DLight::AddRef", m_addref, 1 }, { "D3DLight::Release", m_release0, 1 },
        { "D3DLight::Initialize", m_ok, 2 }, { "D3DLight::SetLight", m_ok, 2 }, { "D3DLight::GetLight", m_ok, 2 },
    };
    vt_light = make_vtbl(lt, 6);
}
