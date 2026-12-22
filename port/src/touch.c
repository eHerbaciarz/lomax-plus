/* Lomax Plus port - przyciski dotykowe (Android, ekran dotykowy Switcha/Vity, test na PC: LP_TOUCH=1)
 * Uklad PSX: galka po lewej (plywajaca - srodek tam, gdzie dotkniesz), krzyzyk/kolko/kwadrat/trojkat po prawej,
 * L1/R1, Select/Start na dole. Galka daje os analogowa i kierunki (8 stron) jak krzyzak.
 * Bity jak XInput: 0 A(dol) 1 B(prawo) 2 X(lewo) 3 Y(gora) 4 LB 5 RB 6 Back 7 Start, 16-19 krzyzak. */
#include <SDL.h>
#include <math.h>
#include <string.h>
#include <stdint.h>

enum { T_DPAD, T_A, T_B, T_X, T_Y, T_L, T_R, T_SEL, T_START, T_N };
typedef struct { float cx, cy, r; } TBtn;     /* w pikselach ekranu */
static TBtn g_tb[T_N];
static int g_ow, g_oh;
static int g_enabled, g_visible;
static struct { SDL_FingerID id; int ctl; uint32_t bits; } g_f[10];
static uint32_t g_bits;
static SDL_Texture *g_disc;
static float g_sx, g_sy, g_kx, g_ky;     /* srodek galki i polozenie palca (px) */
static int g_stick_on, g_ax, g_ay;      /* osie -32767..32767 */

int touch_enabled(void) { return g_enabled; }
void touch_axes(int *x, int *y) { *x = g_ax; *y = g_ay; }
uint32_t touch_bits(void) { return g_bits; }
void touch_hide(void) { g_visible = 0; }

static void layout(int w, int h)
{
    if (w == g_ow && h == g_oh) return;
    g_ow = w; g_oh = h;
    float u = (float)(h < w ? h : w);
    float br = u * 0.075f, d = u * 0.13f;
    float rx = w - u * 0.26f, ry = h - u * 0.27f;
    g_tb[T_DPAD] = (TBtn){ u * 0.23f, h - u * 0.25f, u * 0.17f };
    g_tb[T_A] = (TBtn){ rx, ry + d, br };
    g_tb[T_B] = (TBtn){ rx + d, ry, br };
    g_tb[T_X] = (TBtn){ rx - d, ry, br };
    g_tb[T_Y] = (TBtn){ rx, ry - d, br };
    g_tb[T_L] = (TBtn){ u * 0.10f, h - u * 0.62f, br * 0.85f };
    g_tb[T_R] = (TBtn){ w - u * 0.10f, h - u * 0.62f, br * 0.85f };
    g_tb[T_SEL] = (TBtn){ w * 0.5f - u * 0.12f, h - u * 0.07f, br * 0.6f };   /* na dole: u gory jest HUD */
    g_tb[T_START] = (TBtn){ w * 0.5f + u * 0.12f, h - u * 0.07f, br * 0.6f };
}

static uint32_t dpad_bits(float dx, float dy)
{
    float len = sqrtf(dx * dx + dy * dy);
    if (len < g_tb[T_DPAD].r * 0.22f) return 0;
    uint32_t b = 0;
    if (dx > len * 0.38f) b |= 1u << 19;
    if (dx < -len * 0.38f) b |= 1u << 18;
    if (dy > len * 0.38f) b |= 1u << 17;
    if (dy < -len * 0.38f) b |= 1u << 16;
    return b;
}

static void stick_move(float x, float y)
{
    float R = g_tb[T_DPAD].r, dx = x - g_sx, dy = y - g_sy, len = sqrtf(dx * dx + dy * dy);
    if (len > R) { dx *= R / len; dy *= R / len; }
    g_kx = g_sx + dx; g_ky = g_sy + dy;
    g_ax = (int)(dx / R * 32767); g_ay = (int)(dy / R * 32767);
}

static int hit(float x, float y, uint32_t *bits)
{
    int best = -1; float bd = 1e9f;
    for (int i = T_A; i < T_N; i++) {
        float ex = x - g_tb[i].cx, ey = y - g_tb[i].cy, dd = ex * ex + ey * ey, lim = g_tb[i].r * 1.45f;
        if (dd < lim * lim && dd < bd) { bd = dd; best = i; }
    }
    static const uint32_t bit[T_N] = { 0, 1, 2, 4, 8, 16, 32, 64, 128 };
    if (best >= 0) { *bits = bit[best]; return best; }
    if (x < g_ow * 0.45f && y > g_oh * 0.25f) { *bits = 0; return T_DPAD; }    /* lewa strona: galka */
    *bits = 0;
    return -1;
}

static void recompute(void) { g_bits = 0; for (int i = 0; i < 10; i++) if (g_f[i].id) g_bits |= g_f[i].bits; }

/* zwraca 1 gdy zdarzenie zostalo obsluzone */
int touch_event(const SDL_Event *e, SDL_Renderer *ren)
{
    if (e->type != SDL_FINGERDOWN && e->type != SDL_FINGERMOTION && e->type != SDL_FINGERUP) return 0;
    int w, h; SDL_GetRendererOutputSize(ren, &w, &h); layout(w, h);
    float x = e->tfinger.x * w, y = e->tfinger.y * h;
    SDL_FingerID id = e->tfinger.fingerId + 1;
    int slot = -1;
    for (int i = 0; i < 10; i++) if (g_f[i].id == id) slot = i;
    if (e->type == SDL_FINGERDOWN) {
        g_enabled = g_visible = 1;
        if (slot < 0) for (int i = 0; i < 10; i++) if (!g_f[i].id) { slot = i; break; }
        if (slot < 0) return 1;
        g_f[slot].id = id;
        g_f[slot].ctl = hit(x, y, &g_f[slot].bits);
        if (g_f[slot].ctl == T_DPAD) {                 /* galka: srodek w miejscu dotkniecia (nie za blisko krawedzi) */
            float R = g_tb[T_DPAD].r;
            g_sx = x < R * 1.1f ? R * 1.1f : x; g_sy = y > g_oh - R * 1.1f ? g_oh - R * 1.1f : y;
            g_stick_on = 1; stick_move(x, y);
        }
    } else if (slot >= 0) {
        if (e->type == SDL_FINGERUP) {
            if (g_f[slot].ctl == T_DPAD) { g_stick_on = 0; g_ax = g_ay = 0; }
            g_f[slot].id = 0; g_f[slot].bits = 0;
        }
        else if (g_f[slot].ctl == T_DPAD) { stick_move(x, y); g_f[slot].bits = dpad_bits(x - g_sx, y - g_sy); }
        else if (g_f[slot].ctl >= T_A && g_f[slot].ctl <= T_Y) {     /* przesuwanie miedzy przyciskami */
            uint32_t b; int c = hit(x, y, &b);
            if (c >= T_A && c <= T_Y) { g_f[slot].ctl = c; g_f[slot].bits = b; }
        }
    }
    recompute();
    return 1;
}

/* ---------- rysowanie */
static void make_disc(SDL_Renderer *ren)
{
    const int S = 128;
    uint32_t *p = SDL_malloc(S * S * 4);
    for (int y = 0; y < S; y++) for (int x = 0; x < S; x++) {
        float dx = x + 0.5f - S / 2.0f, dy = y + 0.5f - S / 2.0f, d = sqrtf(dx * dx + dy * dy) / (S / 2.0f);
        float a = d > 1 ? 0 : d > 0.92f ? (1 - d) / 0.08f : d > 0.84f ? 1.0f : 0.45f;   /* wypelnienie + obrys */
        p[y * S + x] = ((uint32_t)(a * 255) << 24) | 0xffffff;
    }
    g_disc = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, S, S);
    SDL_UpdateTexture(g_disc, NULL, p, S * 4);
    SDL_SetTextureBlendMode(g_disc, SDL_BLENDMODE_BLEND);
    SDL_free(p);
}

static void disc(SDL_Renderer *ren, TBtn *b, float scale, int on, uint8_t r, uint8_t g, uint8_t bl)
{
    SDL_Rect q = { (int)(b->cx - b->r * scale), (int)(b->cy - b->r * scale), (int)(b->r * scale * 2), (int)(b->r * scale * 2) };
    SDL_SetTextureColorMod(g_disc, r, g, bl);
    SDL_SetTextureAlphaMod(g_disc, on ? 200 : 90);
    SDL_RenderCopy(ren, g_disc, NULL, &q);
}

static void thick_lines(SDL_Renderer *ren, SDL_FPoint *pt, int n, float t)
{
    for (float o = -t / 2; o <= t / 2; o += 1.0f) {
        SDL_FPoint q[8];
        for (int i = 0; i < n; i++) { q[i].x = pt[i].x + o; q[i].y = pt[i].y; }
        SDL_RenderDrawLinesF(ren, q, n);
        for (int i = 0; i < n; i++) { q[i].x = pt[i].x; q[i].y = pt[i].y + o; }
        SDL_RenderDrawLinesF(ren, q, n);
    }
}

static void symbol(SDL_Renderer *ren, int k, TBtn *b, int on)
{
    float s = b->r * 0.45f, x = b->cx, y = b->cy, t = b->r * 0.09f + 1;
    uint8_t a = on ? 255 : 150;
    SDL_FPoint p[8];
    switch (k) {
    case T_A: SDL_SetRenderDrawColor(ren, 120, 170, 255, a);        /* krzyzyk */
        p[0] = (SDL_FPoint){ x - s, y - s }; p[1] = (SDL_FPoint){ x + s, y + s }; thick_lines(ren, p, 2, t);
        p[0] = (SDL_FPoint){ x + s, y - s }; p[1] = (SDL_FPoint){ x - s, y + s }; thick_lines(ren, p, 2, t); break;
    case T_B: SDL_SetRenderDrawColor(ren, 255, 110, 110, a);        /* kolko (osmiokat) */
        for (int i = 0; i < 8; i++) { float an = i * 0.785398f; p[i] = (SDL_FPoint){ x + cosf(an) * s, y + sinf(an) * s }; }
        { SDL_FPoint q[9]; memcpy(q, p, sizeof p); q[8] = p[0]; for (float o = -t / 2; o <= t / 2; o += 1) {
            SDL_FPoint z[9]; for (int i = 0; i < 9; i++) { z[i].x = x + (q[i].x - x) * (1 + o / s); z[i].y = y + (q[i].y - y) * (1 + o / s); }
            SDL_RenderDrawLinesF(ren, z, 9); } }
        break;
    case T_X: SDL_SetRenderDrawColor(ren, 255, 140, 220, a);        /* kwadrat */
        p[0] = (SDL_FPoint){ x - s, y - s }; p[1] = (SDL_FPoint){ x + s, y - s }; p[2] = (SDL_FPoint){ x + s, y + s };
        p[3] = (SDL_FPoint){ x - s, y + s }; p[4] = p[0]; thick_lines(ren, p, 5, t); break;
    case T_Y: SDL_SetRenderDrawColor(ren, 110, 230, 170, a);        /* trojkat */
        p[0] = (SDL_FPoint){ x, y - s }; p[1] = (SDL_FPoint){ x + s, y + s * 0.75f }; p[2] = (SDL_FPoint){ x - s, y + s * 0.75f };
        p[3] = p[0]; thick_lines(ren, p, 4, t); break;
    case T_L: case T_R: SDL_SetRenderDrawColor(ren, 255, 255, 255, a);   /* L / R */
        if (k == T_L) { p[0] = (SDL_FPoint){ x - s * 0.5f, y - s }; p[1] = (SDL_FPoint){ x - s * 0.5f, y + s }; p[2] = (SDL_FPoint){ x + s * 0.6f, y + s }; thick_lines(ren, p, 3, t); }
        else { p[0] = (SDL_FPoint){ x - s * 0.5f, y + s }; p[1] = (SDL_FPoint){ x - s * 0.5f, y - s }; p[2] = (SDL_FPoint){ x + s * 0.5f, y - s };
               p[3] = (SDL_FPoint){ x + s * 0.5f, y }; p[4] = (SDL_FPoint){ x - s * 0.5f, y }; p[5] = (SDL_FPoint){ x + s * 0.6f, y + s }; thick_lines(ren, p, 6, t); }
        break;
    case T_START: SDL_SetRenderDrawColor(ren, 255, 255, 255, a);    /* trojkat "play" */
        p[0] = (SDL_FPoint){ x - s * 0.5f, y - s * 0.7f }; p[1] = (SDL_FPoint){ x + s * 0.7f, y }; p[2] = (SDL_FPoint){ x - s * 0.5f, y + s * 0.7f };
        p[3] = p[0]; thick_lines(ren, p, 4, t); break;
    case T_SEL: SDL_SetRenderDrawColor(ren, 255, 255, 255, a);      /* trzy kreski */
        for (int i = -1; i <= 1; i++) { p[0] = (SDL_FPoint){ x - s * 0.7f, y + i * s * 0.55f }; p[1] = (SDL_FPoint){ x + s * 0.7f, y + i * s * 0.55f }; thick_lines(ren, p, 2, t * 0.7f); }
        break;
    }
}

void touch_draw(SDL_Renderer *ren)
{
    if (!g_enabled || !g_visible) return;
    int w, h; SDL_GetRendererOutputSize(ren, &w, &h); layout(w, h);
    if (!g_disc) make_disc(ren);
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
    /* galka: podstawa + drazek (w spoczynku w domyslnym miejscu) */
    TBtn base = g_tb[T_DPAD];
    if (g_stick_on) { base.cx = g_sx; base.cy = g_sy; }
    disc(ren, &base, 1.0f, 0, 200, 200, 200);
    TBtn knob = { g_stick_on ? g_kx : base.cx, g_stick_on ? g_ky : base.cy, base.r * 0.48f };
    SDL_SetTextureColorMod(g_disc, 235, 235, 245);
    SDL_SetTextureAlphaMod(g_disc, g_stick_on ? 220 : 120);
    { SDL_Rect q = { (int)(knob.cx - knob.r), (int)(knob.cy - knob.r), (int)(knob.r * 2), (int)(knob.r * 2) }; SDL_RenderCopy(ren, g_disc, NULL, &q); }
    static const uint32_t bit[T_N] = { 0, 1, 2, 4, 8, 16, 32, 64, 128 };
    for (int i = T_A; i < T_N; i++) {
        int on = (g_bits & bit[i]) != 0;
        disc(ren, &g_tb[i], 1.0f, on, 40, 40, 50);
        symbol(ren, i, &g_tb[i], on);
    }
}

void touch_init(int force)
{
    SDL_SetHint(SDL_HINT_MOUSE_TOUCH_EVENTS, force ? "1" : "0");   /* test na PC: mysz udaje dotyk */
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
    if (force) g_enabled = g_visible = 1;
}
