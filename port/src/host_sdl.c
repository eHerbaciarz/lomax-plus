/* Lomax Plus port - platforma SDL2 (PC, Nintendo Switch, PS Vita) */
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "host.h"
#include "win32.h"

#if defined(__SWITCH__)
#include <switch.h>
#define PLATFORM "Switch"
#define DEF_DIR "sdmc:/switch/lomaxplus"
#define SCR_W 1280
#define SCR_H 720
#elif defined(__vita__)
#include <psp2/kernel/processmgr.h>
#include <psp2/power.h>
#define PLATFORM "Vita"
int _newlib_heap_size_user = 192 * 1024 * 1024;
#define DEF_DIR "ux0:data/lomaxplus"
#define SCR_W 960
#define SCR_H 544
#elif defined(__ANDROID__)
#define PLATFORM "Android"
#define DEF_DIR NULL                      /* ustalane w host_init: <pamiec aplikacji>/lomaxplus */
#define SCR_W 1280
#define SCR_H 720
#else
#define PLATFORM "PC"
#define DEF_DIR "."
#define SCR_W 1280
#define SCR_H 720
#endif

const char *g_exe_name = "LOMAX_PLUS.EXE";
static SDL_Window *g_win;
static SDL_Renderer *g_ren;
static SDL_Texture *g_tex;
static SDL_Texture *g_btex; static int g_bused;    /* test dwoch ekranow (LP_DUAL) */
static int g_tw, g_th;
static uint8_t g_keys[256];
static SDL_GameController *g_pad;
static SDL_AudioDeviceID g_adev;
static HostMixFn g_mix;
static uint32_t g_t0;
static int g_frames;
static const char *g_shot;     /* LP_SHOT=plik.bmp - zrzut klatki nr LP_SHOT_AT */
static int g_shot_at = 200;
static int g_smooth = 0;

/* skrypt wejscia do testow: LP_SCRIPT="ms:d:vk,ms:u:vk,..." (vk szesnastkowo) */
static struct { uint32_t t; int down; uint32_t vk; } g_scr[64];
static int g_nscr, g_scr_i;

int lp_mkdir(const char *p) { return mkdir(p, 0777); }

/* ------------------------------------------------ klawiatura: SDL -> VK */
int touch_event(const SDL_Event *e, SDL_Renderer *ren);
void touch_draw(SDL_Renderer *ren);
void touch_init(int force);
void touch_hide(void);
int touch_enabled(void);
uint32_t touch_bits(void);
void touch_axes(int *x, int *y);

static uint32_t sdl2vk(SDL_Keycode k)
{
    if (k == SDLK_AC_BACK) return 0x70;     /* Android "wstecz" = F1 = menu Lomax Plus */
    if (k >= 'a' && k <= 'z') return (uint32_t)(k - 32);
    if (k >= '0' && k <= '9') return (uint32_t)k;
    switch (k) {
    case SDLK_RETURN: case SDLK_KP_ENTER: return 0x0d; case SDLK_ESCAPE: return 0x1b; case SDLK_SPACE: return 0x20;
    case SDLK_BACKSPACE: return 0x08; case SDLK_TAB: return 0x09;
    case SDLK_LEFT: return 0x25; case SDLK_UP: return 0x26; case SDLK_RIGHT: return 0x27; case SDLK_DOWN: return 0x28;
    case SDLK_LSHIFT: case SDLK_RSHIFT: return 0x10; case SDLK_LCTRL: case SDLK_RCTRL: return 0x11; case SDLK_LALT: case SDLK_RALT: return 0x12;
    case SDLK_HOME: return 0x24; case SDLK_END: return 0x23; case SDLK_PAGEUP: return 0x21; case SDLK_PAGEDOWN: return 0x22;
    case SDLK_INSERT: return 0x2d; case SDLK_DELETE: return 0x2e; case SDLK_PAUSE: return 0x13;
    }
    if (k >= SDLK_F1 && k <= SDLK_F12) return 0x70 + (uint32_t)(k - SDLK_F1);
    return 0;
}

int host_key_down(int vk) { return vk >= 0 && vk < 256 && g_keys[vk]; }

static int push_key(HostEvent *e, int down, uint32_t vk)
{
    if (!vk || vk > 255) return 0;
    g_keys[vk] = (uint8_t)down;
    e->type = down ? HE_KEYDOWN : HE_KEYUP; e->vk = vk; e->scan = 0;
    return 1;
}

int host_poll(HostEvent *e)
{
    if (g_scr_i < g_nscr && host_ticks() >= g_scr[g_scr_i].t && g_scr[g_scr_i].down >= 2) {
        /* test dotyku: f = palec w dol (x,y w promilach), g = palec w gore */
        SDL_Event te; memset(&te, 0, sizeof te);
        te.type = g_scr[g_scr_i].down == 2 ? SDL_FINGERDOWN : g_scr[g_scr_i].down == 4 ? SDL_FINGERMOTION : SDL_FINGERUP;
        te.tfinger.fingerId = 1;
        te.tfinger.x = (g_scr[g_scr_i].vk >> 12) / 1000.0f; te.tfinger.y = (g_scr[g_scr_i].vk & 0xfff) / 1000.0f;
        g_scr_i++;
        SDL_PushEvent(&te);
    }
    if (g_scr_i < g_nscr && host_ticks() >= g_scr[g_scr_i].t && g_scr[g_scr_i].down < 2) {
        int r = push_key(e, g_scr[g_scr_i].down, g_scr[g_scr_i].vk);
        g_scr_i++;
        if (r) return 1;
    }
    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
        if (touch_event(&ev, g_ren)) continue;
        switch (ev.type) {
        case SDL_CONTROLLERBUTTONDOWN: touch_hide(); break;
        case SDL_QUIT: if (getenv("LP_NOQUIT")) break; e->type = HE_QUIT; return 1;
        case SDL_KEYDOWN: if (ev.key.repeat) { e->type = HE_KEYDOWN; e->vk = sdl2vk(ev.key.keysym.sym); e->scan = 0; if (e->vk) return 1; break; }
            if (push_key(e, 1, sdl2vk(ev.key.keysym.sym))) return 1; break;
        case SDL_KEYUP: if (push_key(e, 0, sdl2vk(ev.key.keysym.sym))) return 1; break;
        case SDL_CONTROLLERDEVICEADDED: if (!g_pad) g_pad = SDL_GameControllerOpen(ev.cdevice.which); break;
        case SDL_CONTROLLERDEVICEREMOVED: if (g_pad && !SDL_GameControllerGetAttached(g_pad)) { SDL_GameControllerClose(g_pad); g_pad = NULL; } break;
        case SDL_WINDOWEVENT:
            if (!strcmp(SDL_GetCurrentVideoDriver(), "dummy")) break;
            if (ev.window.event == SDL_WINDOWEVENT_FOCUS_GAINED) { e->type = HE_ACTIVATE; e->vk = 1; return 1; }
            if (ev.window.event == SDL_WINDOWEVENT_FOCUS_LOST) { e->type = HE_ACTIVATE; e->vk = 0; return 1; }
            break;
        }
    }
    return 0;
}

static int g_noidle;
void host_idle(void) { if (!g_noidle) SDL_Delay(1); }
void host_wait(uint32_t ms) { SDL_Delay(ms ? (ms > 20 ? 20 : ms) : 1); }
uint32_t host_ticks(void) { return SDL_GetTicks() - g_t0 + 1000; }
int host_screen_w(void) { return SCR_W; }
int host_screen_h(void) { return SCR_H; }

/* ------------------------------------------------ obraz */
static char g_osd[256]; static uint32_t g_osd_t; static int g_fps = -1;

void host_osd(const char *s, int fps)
{
    if (fps >= 0) { g_fps = fps; return; }
    if (s && strcmp(s, g_osd)) { snprintf(g_osd, sizeof g_osd, "%s", s); lp_log("OSD: %s\n", s); }
    g_osd_t = host_ticks();
}

/* ---- filtry obrazu (ustawienia z menu Lomax Plus: Grafika) */
static int v_filter, v_smooth, v_ints;
static SDL_Texture *g_mid, *g_ovl;            /* "ostre": posredni cel; scanlines/CRT: nakladka MOD */
static int g_mid_w, g_mid_h, g_ovl_kind, g_ovl_w, g_ovl_h;
static uint32_t *g_s2x; static int g_s2xn;
static float g_stereo_env;

void host_set_video(int f, int sm, int in) { v_filter = (f >= 0 && f <= 4) ? f : 0; v_smooth = sm & 1; v_ints = in & 1; }
float host_stereo(void) { return g_stereo_env; }

static void scale2x(const uint32_t *s, int w, int h, int pitch, uint32_t *d)
{
    for (int y = 0; y < h; y++) {
        const uint32_t *r = s + y * pitch, *up = y ? r - pitch : r, *dn = y < h - 1 ? r + pitch : r;
        uint32_t *o0 = d + (y * 2) * w * 2, *o1 = o0 + w * 2;
        for (int x = 0; x < w; x++) {
            uint32_t P = r[x], A = up[x], D = dn[x], B = x < w - 1 ? r[x + 1] : P, C = x ? r[x - 1] : P;
            uint32_t e0 = P, e1 = P, e2 = P, e3 = P;
            if (C == A && C != D && A != B) e0 = A;
            if (A == B && A != C && B != D) e1 = B;
            if (D == C && D != B && C != A) e2 = C;
            if (B == D && B != A && D != C) e3 = D;
            o0[x * 2] = e0; o0[x * 2 + 1] = e1; o1[x * 2] = e2; o1[x * 2 + 1] = e3;
        }
    }
}

static void make_overlay(int kind, int w, int h)
{
    if (g_ovl && g_ovl_kind == kind && g_ovl_w == w && g_ovl_h == h) return;
    if (g_ovl) SDL_DestroyTexture(g_ovl);
    int tw = kind == 2 ? w * 3 : 1, th = h * 2;
    uint32_t *p = malloc(tw * th * 4);
    for (int y = 0; y < th; y++) for (int x = 0; x < tw; x++) {
        int row = (y & 1) ? (kind == 2 ? 150 : 140) : 255;
        int r = row, g = row, b = row;
        if (kind == 2) { int k = x % 3; int lo = row * 170 / 255; r = k == 0 ? row : lo; g = k == 1 ? row : lo; b = k == 2 ? row : lo; }
        p[y * tw + x] = 0xff000000u | (r << 16) | (g << 8) | b;
    }
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "nearest");
    g_ovl = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, tw, th);
    SDL_UpdateTexture(g_ovl, NULL, p, tw * 4);
    SDL_SetTextureBlendMode(g_ovl, SDL_BLENDMODE_MOD);
    free(p);
    g_ovl_kind = kind; g_ovl_w = w; g_ovl_h = h;
}

void host_present(const uint32_t *px, int w, int h, int pitch)
{
    if (!g_ren) return;
    int sw = w, sh = h;                        /* rozmiar obrazu gry (proporcje) */
    if (v_filter == 3) {                       /* Scale2x na procesorze */
        if (g_s2xn < w * h * 4) { free(g_s2x); g_s2x = malloc(w * h * 16); g_s2xn = w * h * 4; }
        scale2x(px, w, h, pitch, g_s2x);
        px = g_s2x; w *= 2; h *= 2; pitch = w;
    }
    if (!g_tex || w != g_tw || h != g_th) {
        if (g_tex) SDL_DestroyTexture(g_tex);
        g_tex = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, w, h);
        g_tw = w; g_th = h;
        lp_log("obraz %dx%d\n", w, h);
    }
    SDL_UpdateTexture(g_tex, NULL, px, pitch * 4);
    int ow, oh; SDL_GetRendererOutputSize(g_ren, &ow, &oh);
    int dw, dh;
    if (v_ints && ow >= sw && oh >= sh) { int k = ow / sw < oh / sh ? ow / sw : oh / sh; dw = sw * k; dh = sh * k; }
    else { dw = ow; dh = ow * sh / sw; if (dh > oh) { dh = oh; dw = oh * sw / sh; } }
    SDL_Rect dst = { (ow - dw) / 2, (oh - dh) / 2, dw, dh };
    SDL_SetRenderDrawColor(g_ren, 0, 0, 0, 255);
    SDL_RenderClear(g_ren);
    int smooth = v_smooth || g_smooth || v_filter == 2;
    if (v_filter == 4) {                       /* ostre: calkowite powiekszenie najblizszym, reszta liniowo */
        int k = dw / sw < dh / sh ? dw / sw : dh / sh; if (k < 1) k = 1;
        if (!g_mid || g_mid_w != sw * k || g_mid_h != sh * k) {
            if (g_mid) SDL_DestroyTexture(g_mid);
            g_mid = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, sw * k, sh * k);
            g_mid_w = sw * k; g_mid_h = sh * k;
            if (g_mid) SDL_SetTextureScaleMode(g_mid, SDL_ScaleModeLinear);
        }
        if (g_mid && SDL_SetRenderTarget(g_ren, g_mid) == 0) {
            SDL_SetTextureScaleMode(g_tex, SDL_ScaleModeNearest);
            SDL_RenderCopy(g_ren, g_tex, NULL, NULL);
            SDL_SetRenderTarget(g_ren, NULL);
            SDL_RenderCopy(g_ren, g_mid, NULL, &dst);
        } else { SDL_SetTextureScaleMode(g_tex, SDL_ScaleModeLinear); SDL_RenderCopy(g_ren, g_tex, NULL, &dst); }
    } else {
        SDL_SetTextureScaleMode(g_tex, smooth ? SDL_ScaleModeLinear : SDL_ScaleModeNearest);
        SDL_SetTextureBlendMode(g_tex, SDL_BLENDMODE_NONE);
        SDL_RenderCopy(g_ren, g_tex, NULL, &dst);
    }
    if (v_filter == 1 || v_filter == 2) {      /* scanlines / CRT: nakladka mnozaca */
        make_overlay(v_filter, sw, sh);
        SDL_RenderCopy(g_ren, g_ovl, NULL, &dst);
        if (v_filter == 2) {                   /* poswiata: obraz dodany z niska jasnoscia */
            SDL_SetTextureBlendMode(g_tex, SDL_BLENDMODE_ADD);
            SDL_SetTextureAlphaMod(g_tex, 72);
            SDL_SetTextureScaleMode(g_tex, SDL_ScaleModeLinear);
            SDL_RenderCopy(g_ren, g_tex, NULL, &dst);
            SDL_SetTextureAlphaMod(g_tex, 255);
            SDL_SetTextureBlendMode(g_tex, SDL_BLENDMODE_NONE);
        }
    }
    if (g_btex && g_bused) { SDL_Rect r = { ow - ow / 3 - 8, oh - oh * 3 / 8 - 8, ow / 3, oh * 3 / 8 }; SDL_RenderCopy(g_ren, g_btex, NULL, &r); }
    touch_draw(g_ren);
    SDL_RenderPresent(g_ren);
    g_frames++;
    if (g_shot && g_frames % g_shot_at == 0) {
        char fn[300]; snprintf(fn, sizeof fn, "%s_%04d.bmp", g_shot, g_frames);
        SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, ow, oh, 32, SDL_PIXELFORMAT_ARGB8888);
        SDL_RenderReadPixels(g_ren, NULL, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
        SDL_SaveBMP(s, fn); SDL_FreeSurface(s);
    }
}

int host_present16(const uint16_t *px, int w, int h, int pitch) { (void)px; (void)w; (void)h; (void)pitch; return 0; }
/* dwa ekrany - na PC tylko test (LP_DUAL=1): dolny ekran jako okienko w rogu */
int host_has_dual(void) { return getenv("LP_DUAL") != NULL; }
void host_set_screen(int m) { (void)m; }
void host_bottom16(const uint16_t *px, int w, int h, int pitch, int used)
{
    g_bused = used;
    if (!used || !g_ren) return;
    if (!g_btex) g_btex = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING, w, h);
    SDL_UpdateTexture(g_btex, NULL, px, pitch * 2);
}

/* 3D na PC/Switch/Vita: tylko test (LP_STEREO=0..1) jako anaglif czerwono-niebieski */
int host_present_stereo16(const uint16_t *l, const uint16_t *r, int w, int h, int pitch)
{
    static uint32_t *buf; static int n;
    if (n < w * h) { free(buf); buf = malloc(w * h * 4); n = w * h; }
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        uint16_t a = l[y * pitch + x], b = r[y * pitch + x];
        uint32_t la = (((a >> 11) & 31) * 8 * 77 + ((a >> 5) & 63) * 4 * 150 + (a & 31) * 8 * 29) >> 8;
        buf[y * w + x] = (la << 16) | ((((b >> 5) & 63) * 4) << 8) | ((b & 31) * 8);
    }
    host_present(buf, w, h, w);
    return 1;
}

/* ------------------------------------------------ dzwiek */
static void SDLCALL audio_cb(void *u, Uint8 *stream, int len) { (void)u; g_mix((int16_t *)stream, len / 4); }
int host_audio_start(int rate, HostMixFn fn)
{
    SDL_AudioSpec want = { 0 }, have;
    want.freq = rate; want.format = AUDIO_S16SYS; want.channels = 2; want.samples = 1024; want.callback = audio_cb;
    g_mix = fn;
    g_out_rate = rate;
    g_adev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (!g_adev) { lp_log("audio: %s\n", SDL_GetError()); return 0; }
    SDL_PauseAudioDevice(g_adev, 0);
    return 1;
}
void host_audio_lock(int l) { if (g_adev) { if (l) SDL_LockAudioDevice(g_adev); else SDL_UnlockAudioDevice(g_adev); } }

/* ------------------------------------------------ pad */
int host_pad(uint32_t *b, int ax[6])
{
    if (!g_pad) {
        if (!touch_enabled()) return 0;
        for (int i = 0; i < 6; i++) ax[i] = 0;
        touch_axes(&ax[0], &ax[1]);
        *b = touch_bits();
        return 1;
    }
    static const SDL_GameControllerButton map[] = {
        SDL_CONTROLLER_BUTTON_A, SDL_CONTROLLER_BUTTON_B, SDL_CONTROLLER_BUTTON_X, SDL_CONTROLLER_BUTTON_Y,
        SDL_CONTROLLER_BUTTON_LEFTSHOULDER, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, SDL_CONTROLLER_BUTTON_BACK,
        SDL_CONTROLLER_BUTTON_START, SDL_CONTROLLER_BUTTON_LEFTSTICK, SDL_CONTROLLER_BUTTON_RIGHTSTICK };
    uint32_t r = 0;
    for (int i = 0; i < 10; i++) if (SDL_GameControllerGetButton(g_pad, map[i])) r |= 1u << i;
    if (SDL_GameControllerGetButton(g_pad, SDL_CONTROLLER_BUTTON_DPAD_UP)) r |= 1u << 16;
    if (SDL_GameControllerGetButton(g_pad, SDL_CONTROLLER_BUTTON_DPAD_DOWN)) r |= 1u << 17;
    if (SDL_GameControllerGetButton(g_pad, SDL_CONTROLLER_BUTTON_DPAD_LEFT)) r |= 1u << 18;
    if (SDL_GameControllerGetButton(g_pad, SDL_CONTROLLER_BUTTON_DPAD_RIGHT)) r |= 1u << 19;
    for (int i = 0; i < 6; i++) ax[i] = SDL_GameControllerGetAxis(g_pad, (SDL_GameControllerAxis)i);
    *b = r | touch_bits();
    return 1;
}

/* ------------------------------------------------ start */
void host_init(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : DEF_DIR;
#if defined(__ANDROID__)
    char adir[400];
    if (!dir) { const char *ext = SDL_AndroidGetExternalStoragePath(); snprintf(adir, sizeof adir, "%s/lomaxplus", ext ? ext : "/sdcard/lomaxplus"); mkdir(adir, 0777); dir = adir; }
#endif
    snprintf(g_gamedir, sizeof g_gamedir, "%s", dir);
    if (getenv("LP_VERBOSE")) g_verbose = atoi(getenv("LP_VERBOSE"));
    g_shot = getenv("LP_SHOT");
    if (getenv("LP_SHOT_AT")) g_shot_at = atoi(getenv("LP_SHOT_AT"));
    if (getenv("LP_SMOOTH")) g_smooth = 1;
    if (getenv("LP_STEREO")) g_stereo_env = (float)atof(getenv("LP_STEREO"));
    if (getenv("LP_NOIDLE")) g_noidle = 1;
    { extern uint32_t g_bp[8]; extern int g_nbp; const char *b = getenv("LP_BP");
      while (b && *b && g_nbp < 8) { g_bp[g_nbp++] = (uint32_t)strtoul(b, (char **)&b, 16); if (*b == ',') b++; } }
    const char *sc = getenv("LP_SCRIPT");
    while (sc && *sc && g_nscr < 64) {
        unsigned t, vk; char d;
        if (sscanf(sc, "%u:%c:%x", &t, &d, &vk) != 3) break;
        g_scr[g_nscr].t = t; g_scr[g_nscr].down = d == 'd' ? 1 : d == 'f' ? 2 : d == 'g' ? 3 : d == 'm' ? 4 : 0; g_scr[g_nscr].vk = vk; g_nscr++;
        sc = strchr(sc, ','); if (sc) sc++;
    }
    if (getenv("LP_EXE")) g_exe_name = getenv("LP_EXE");
    /* EXE: LOMAX_PLUS.EXE, a jesli go nie ma - LOMAX.EXE */
    char p[600]; struct stat st;
    snprintf(p, sizeof p, "%s/%s", g_gamedir, g_exe_name);
    if (stat(p, &st) != 0) g_exe_name = "LOMAX.EXE";
    snprintf(p, sizeof p, "%s/%s", g_gamedir, g_exe_name);
    { extern void path_fix_case(char *p, int skip); path_fix_case(p, (int)strlen(g_gamedir) + 1); }
    if (stat(p, &st) != 0) {
        char msg[900];
        snprintf(msg, sizeof msg, "Nie znaleziono gry.\n\nSkopiuj pliki The Adventures of Lomax (LOMAX.EXE, GAME.TXT, WORLDS, SFX, AMBIENT, JINGLES, opcjonalnie MUSIC) do folderu:\n\n%s", g_gamedir);
        SDL_Init(SDL_INIT_VIDEO);
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Lomax Plus", msg, NULL);
        SDL_Quit();
        exit(1);
    }

#if defined(__SWITCH__)
    SDL_SetHint(SDL_HINT_GAMECONTROLLER_USE_BUTTON_LABELS, "0");   /* uklad wg pozycji (jak PSX): dolny = skok */
#endif
#if defined(__ANDROID__)
    touch_init(1);
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
#else
    touch_init(getenv("LP_TOUCH") != NULL);
#endif
    SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER | SDL_INIT_TIMER);
    g_t0 = SDL_GetTicks();
    Uint32 wf = SDL_WINDOW_SHOWN;
#if defined(__SWITCH__) || defined(__vita__) || defined(__ANDROID__)
    wf |= SDL_WINDOW_FULLSCREEN;
#else
    if (getenv("LP_FULLSCREEN")) wf |= SDL_WINDOW_FULLSCREEN_DESKTOP; else wf |= SDL_WINDOW_RESIZABLE;
#endif
    int ww = SCR_W, wh = SCR_H;
    if (getenv("LP_WIN")) sscanf(getenv("LP_WIN"), "%dx%d", &ww, &wh);   /* test: np. ekran telefonu 2400x1080 */
    g_win = SDL_CreateWindow("Lomax Plus", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, ww, wh, wf);
    g_ren = SDL_CreateRenderer(g_win, -1, SDL_RENDERER_ACCELERATED | (getenv("LP_NOVSYNC") ? 0 : SDL_RENDERER_PRESENTVSYNC));
    if (!g_ren) g_ren = SDL_CreateRenderer(g_win, -1, 0);
    for (int i = 0; i < SDL_NumJoysticks(); i++) if (SDL_IsGameController(i)) { g_pad = SDL_GameControllerOpen(i); break; }
    lp_log("Lomax Plus port (%s), gra: %s/%s, pad: %s\n", PLATFORM, g_gamedir, g_exe_name, g_pad ? SDL_GameControllerName(g_pad) : "brak");
}

void host_shutdown(void)
{
    lp_log("koniec: %llu instrukcji w %u ms (%.1f MIPS), klatek %d\n", (unsigned long long)cpu.icount, host_ticks() - 1000,
           cpu.icount / 1000.0 / (host_ticks() - 999), g_frames);
    { extern uint32_t heap_used(void); lp_log("sterta goscia: %u KB\n", heap_used() / 1024); }
    if (g_adev) SDL_CloseAudioDevice(g_adev);
    SDL_Quit();
}

extern int lp_main(int argc, char **argv);
int main(int argc, char **argv)
{
#if defined(__vita__)
    scePowerSetArmClockFrequency(444);
    scePowerSetBusClockFrequency(222);
    scePowerSetGpuClockFrequency(222);
#endif
    return lp_main(argc, argv);
}
