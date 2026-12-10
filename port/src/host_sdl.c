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
static uint32_t sdl2vk(SDL_Keycode k)
{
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
    if (g_scr_i < g_nscr && host_ticks() >= g_scr[g_scr_i].t) {
        int r = push_key(e, g_scr[g_scr_i].down, g_scr[g_scr_i].vk);
        g_scr_i++;
        if (r) return 1;
    }
    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
        switch (ev.type) {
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

void host_present(const uint32_t *px, int w, int h, int pitch)
{
    if (!g_ren) return;
    if (!g_tex || w != g_tw || h != g_th) {
        if (g_tex) SDL_DestroyTexture(g_tex);
        SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, g_smooth ? "linear" : "nearest");
        g_tex = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, w, h);
        g_tw = w; g_th = h;
        lp_log("obraz %dx%d\n", w, h);
    }
    SDL_UpdateTexture(g_tex, NULL, px, pitch * 4);
    int ow, oh; SDL_GetRendererOutputSize(g_ren, &ow, &oh);
    /* proporcje: zrodlo ma piksele kwadratowe w 4:3 przy 320x240 i odpowiednio w trybach szerokich */
    int dw = ow, dh = ow * h / w;
    if (dh > oh) { dh = oh; dw = oh * w / h; }
    SDL_Rect dst = { (ow - dw) / 2, (oh - dh) / 2, dw, dh };
    SDL_SetRenderDrawColor(g_ren, 0, 0, 0, 255);
    SDL_RenderClear(g_ren);
    SDL_RenderCopy(g_ren, g_tex, NULL, &dst);
    SDL_RenderPresent(g_ren);
    g_frames++;
    if (g_shot && g_frames % g_shot_at == 0) {
        char fn[300]; snprintf(fn, sizeof fn, "%s_%04d.bmp", g_shot, g_frames);
        SDL_Surface *s = SDL_CreateRGBSurfaceWithFormatFrom((void *)px, w, h, 32, pitch * 4, SDL_PIXELFORMAT_ARGB8888);
        SDL_SaveBMP(s, fn); SDL_FreeSurface(s);
        lp_log("zrzut %s (klatka %d)\n", g_shot, g_frames);
    }
}

int host_present16(const uint16_t *px, int w, int h, int pitch) { (void)px; (void)w; (void)h; (void)pitch; return 0; }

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
    if (!g_pad) return 0;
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
    *b = r;
    return 1;
}

/* ------------------------------------------------ start */
void host_init(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : DEF_DIR;
    snprintf(g_gamedir, sizeof g_gamedir, "%s", dir);
    if (getenv("LP_VERBOSE")) g_verbose = atoi(getenv("LP_VERBOSE"));
    g_shot = getenv("LP_SHOT");
    if (getenv("LP_SHOT_AT")) g_shot_at = atoi(getenv("LP_SHOT_AT"));
    if (getenv("LP_SMOOTH")) g_smooth = 1;
    if (getenv("LP_NOIDLE")) g_noidle = 1;
    { extern uint32_t g_bp[8]; extern int g_nbp; const char *b = getenv("LP_BP");
      while (b && *b && g_nbp < 8) { g_bp[g_nbp++] = (uint32_t)strtoul(b, (char **)&b, 16); if (*b == ',') b++; } }
    const char *sc = getenv("LP_SCRIPT");
    while (sc && *sc && g_nscr < 64) {
        unsigned t, vk; char d;
        if (sscanf(sc, "%u:%c:%x", &t, &d, &vk) != 3) break;
        g_scr[g_nscr].t = t; g_scr[g_nscr].down = d == 'd'; g_scr[g_nscr].vk = vk; g_nscr++;
        sc = strchr(sc, ','); if (sc) sc++;
    }
    if (getenv("LP_EXE")) g_exe_name = getenv("LP_EXE");
    /* EXE: LOMAX_PLUS.EXE, a jesli go nie ma - LOMAX.EXE */
    char p[600]; struct stat st;
    snprintf(p, sizeof p, "%s/%s", g_gamedir, g_exe_name);
    if (stat(p, &st) != 0) g_exe_name = "LOMAX.EXE";

#if defined(__SWITCH__)
    SDL_SetHint(SDL_HINT_GAMECONTROLLER_USE_BUTTON_LABELS, "0");   /* uklad wg pozycji (jak PSX): dolny = skok */
#endif
    SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER | SDL_INIT_TIMER);
    g_t0 = SDL_GetTicks();
    Uint32 wf = SDL_WINDOW_SHOWN;
#if defined(__SWITCH__) || defined(__vita__)
    wf |= SDL_WINDOW_FULLSCREEN;
#else
    if (getenv("LP_FULLSCREEN")) wf |= SDL_WINDOW_FULLSCREEN_DESKTOP; else wf |= SDL_WINDOW_RESIZABLE;
#endif
    g_win = SDL_CreateWindow("Lomax Plus", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, SCR_W, SCR_H, wf);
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
