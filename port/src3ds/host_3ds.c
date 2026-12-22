/* Lomax Plus port - Nintendo 3DS (libctru, bez SDL)
 * Gorny ekran 400x240: obraz gry (16:10 = 384x240, czarne paski po 8 px).
 * Dolny ekran: konsola z komunikatami Lomax Plus i FPS. */
#include <3ds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "host.h"
#include "win32.h"

u32 __stacksize__ = 256 * 1024;
u32 __ctru_linear_heap_size = 6 * 1024 * 1024;     /* reszta pamieci na sterte (pamiec gry 40 MB) */

const char *g_exe_name = "LOMAX_PLUS.EXE";
static u64 g_t0;
static int g_quit_sent;
static int g_frames, g_fps_on;
static u32 g_fps_t; static int g_fps_n, g_fps_val;

int lp_mkdir(const char *p) { return mkdir(p, 0777); }
static int console_free(void);

/* ------------------------------------------------ czas */
uint32_t host_ticks(void) { return (uint32_t)(osGetTime() - g_t0) + 1000; }

/* ------------------------------------------------ dzwiek: ndsp, wypelniany z petli glownej */
#define NBUF 4
#define AFRAMES 1024
static ndspWaveBuf g_wb[NBUF];
static int16_t *g_abuf;
static HostMixFn g_mix;
static int g_audio;

static void audio_pump(void)
{
    if (!g_audio) return;
    for (int i = 0; i < NBUF; i++) {
        if (g_wb[i].status != NDSP_WBUF_DONE) continue;
        int16_t *d = g_abuf + i * AFRAMES * 2;
        g_mix(d, AFRAMES);
        DSP_FlushDataCache(d, AFRAMES * 4);
        ndspChnWaveBufAdd(0, &g_wb[i]);
    }
}

int host_audio_start(int rate, HostMixFn fn)
{
    (void)rate;
    if (ndspInit() != 0) { lp_log("ndsp: brak (potrzebny /3ds/dspfirm.cdc - zrzut DSP1)\n"); printf("Brak dzwieku: uruchom DSP1\n"); return 0; }
    g_out_rate = 22050;
    g_mix = fn;
    ndspSetOutputMode(NDSP_OUTPUT_STEREO);
    ndspChnReset(0);
    ndspChnSetInterp(0, NDSP_INTERP_LINEAR);
    ndspChnSetRate(0, (float)g_out_rate);
    ndspChnSetFormat(0, NDSP_FORMAT_STEREO_PCM16);
    float mix[12]; memset(mix, 0, sizeof mix); mix[0] = mix[1] = 1.0f;
    ndspChnSetMix(0, mix);
    g_abuf = linearAlloc(NBUF * AFRAMES * 4);
    if (!g_abuf) return 0;
    memset(g_wb, 0, sizeof g_wb);
    for (int i = 0; i < NBUF; i++) {
        g_wb[i].data_vaddr = g_abuf + i * AFRAMES * 2;
        g_wb[i].nsamples = AFRAMES;
        g_wb[i].status = NDSP_WBUF_DONE;
    }
    g_audio = 1;
    audio_pump();
    return 1;
}
void host_audio_lock(int l) { (void)l; }    /* miksowanie w watku glownym - bez blokad */

/* ------------------------------------------------ wejscie */
static u32 g_held;
static circlePosition g_cp, g_cs;

int host_poll(HostEvent *e)
{
    audio_pump();
    if (!aptMainLoop()) {
        if (!g_quit_sent) { g_quit_sent = 1; e->type = HE_QUIT; return 1; }
        extern void host_shutdown(void); host_shutdown(); exit(0);
    }
    hidScanInput();
    g_held = hidKeysHeld();
    hidCircleRead(&g_cp);
    hidCstickRead(&g_cs);
    return 0;
}
void host_idle(void) { audio_pump(); }
void host_wait(uint32_t ms) { audio_pump(); svcSleepThread((s64)(ms ? (ms > 20 ? 20 : ms) : 1) * 1000000LL); }
int host_screen_w(void) { return 384; }         /* Lomax Plus wybierze 16:10 */
int host_screen_h(void) { return 240; }
int host_key_down(int vk) { (void)vk; return 0; }

/* pad w ukladzie XInput wg pozycji: dolny (B na 3DS) = A, prawy (A) = B, lewy (Y) = X, gorny (X) = Y */
int host_pad(uint32_t *b, int ax[6])
{
    u32 k = g_held, r = 0;
    if (k & KEY_B) r |= 1;
    if (k & KEY_A) r |= 2;
    if (k & KEY_Y) r |= 4;
    if (k & KEY_X) r |= 8;
    if (k & (KEY_L | KEY_ZL)) r |= 16;
    if (k & (KEY_R | KEY_ZR)) r |= 32;
    if (k & KEY_SELECT) r |= 64;
    if (k & KEY_START) r |= 128;
    if (k & KEY_DUP) r |= 1u << 16;
    if (k & KEY_DDOWN) r |= 1u << 17;
    if (k & KEY_DLEFT) r |= 1u << 18;
    if (k & KEY_DRIGHT) r |= 1u << 19;
    int x = g_cp.dx * 210, y = -g_cp.dy * 210;
    ax[0] = x > 32767 ? 32767 : x < -32768 ? -32768 : x;
    ax[1] = y > 32767 ? 32767 : y < -32768 ? -32768 : y;
    ax[2] = g_cs.dx * 210; ax[3] = -g_cs.dy * 210; ax[4] = ax[5] = 0;
    *b = r;
    return 1;
}

/* ------------------------------------------------ obraz: gorny ekran RGB565, bufor obrocony (240 x 400) */
static void fill_bars(u16 *fb, int sw, int x0, int w)
{
    for (int x = 0; x < sw; x++) if (x < x0 || x >= x0 + w) memset(fb + x * 240, 0, 240 * 2);
}
static void frame_done(void)
{
    gfxFlushBuffers();
    gfxSwapBuffers();
    gspWaitForVBlank();
    g_frames++;
    g_fps_n++;
    u32 t = host_ticks();
    if (t - g_fps_t >= 1000) { g_fps_val = g_fps_n; g_fps_n = 0; g_fps_t = t; if (g_fps_on && console_free()) printf("\x1b[1;1HFPS: %2d  ", g_fps_val); }
    audio_pump();
}

static int g_3d;
static int g_scr_mode, g_bot_img, g_lcd;           /* tryb ekranow (z Lomax Plus), dolny pokazuje obraz */
static char g_last_osd[64];
static void draw16(gfx3dSide_t side, const uint16_t *px, int w, int h, int pitch);
static void set3d(int on) { if (on != g_3d) { gfxSet3D(on ? true : false); g_3d = on; } }

/* ---- filtry na 3DS (obraz 1:1): ustawienia z menu Lomax Plus -> Grafika
 * Scanlines: co druga linia przyciemniona; CRT: linie + zmiekczenie w poziomie;
 * Wygladzanie: rozciagniecie na cala szerokosc 400 px z interpolacja. */
static int v_filter, v_smooth;
void host_set_video(int f, int sm, int in) { (void)in; v_filter = f; v_smooth = sm & 1; }

static inline u16 dark75(u16 c) { return c - ((c >> 2) & 0x39e7); }
static inline u16 mix565(u16 a, u16 b, int t)          /* t 0..256: udzial b */
{
    int r = (((a >> 11) & 31) * (256 - t) + ((b >> 11) & 31) * t) >> 8;
    int g = (((a >> 5) & 63) * (256 - t) + ((b >> 5) & 63) * t) >> 8;
    int bl = ((a & 31) * (256 - t) + (b & 31) * t) >> 8;
    return (u16)((r << 11) | (g << 5) | bl);
}
static inline u16 soft565(u16 l, u16 c, u16 r)        /* 1:2:1 */
{
    int R = (((l >> 11) & 31) + ((c >> 11) & 31) * 2 + ((r >> 11) & 31)) >> 2;
    int G = (((l >> 5) & 63) + ((c >> 5) & 63) * 2 + ((r >> 5) & 63)) >> 2;
    int B = ((l & 31) + (c & 31) * 2 + (r & 31)) >> 2;
    return (u16)((R << 11) | (G << 5) | B);
}

static void draw_scr(gfxScreen_t scr, gfx3dSide_t side, const uint16_t *px, int w, int h, int pitch)
{
    u16 fw, fh;
    u16 *fb = (u16 *)gfxGetFramebuffer(scr, side, &fw, &fh);
    int SW = scr == GFX_TOP ? 400 : 320;
    if (h > 240) h = 240;
    int y0 = (240 - h) / 2;
    int stretch = v_smooth || w > SW;                /* za szeroki obraz zawsze zwezamy do ekranu */
    int ow = stretch ? SW : w, x0 = (SW - ow) / 2;
    fill_bars(fb, SW, x0, ow);
    int scan = v_filter == 1 || v_filter == 2, crt = v_filter == 2;
    uint32_t step = stretch ? (uint32_t)(((uint64_t)(w - 1) << 16) / (ow - 1)) : 0x10000;
    for (int x = 0; x < ow; x++) {
        uint32_t fx = (uint32_t)x * step;
        int sx = (int)(fx >> 16), t = (int)((fx >> 8) & 0xff);
        if (sx >= w - 1) { sx = w - 1; t = 0; }
        u16 *col = fb + (x0 + x) * 240 + (239 - y0);
        const u16 *sp = px + sx;
        for (int y = 0; y < h; y++, sp += pitch) {
            u16 c = *sp;
            if (t) c = mix565(c, sp[1], t);
            if (crt) c = soft565(sx ? sp[-1] : c, c, sx < w - 1 ? sp[1] : c);
            if (scan && (y & 1)) c = dark75(c);
            *col-- = c;
        }
    }
}

static void draw16(gfx3dSide_t side, const uint16_t *px, int w, int h, int pitch)
{
    if (g_scr_mode == 2) { if (side == GFX_LEFT) draw_scr(GFX_BOTTOM, GFX_LEFT, px, w, h, pitch); }
    else draw_scr(GFX_TOP, side, px, w, h, pitch);
}

/* ---- dwa ekrany: tryb z menu Lomax Plus (Grafika -> Ekran) */
static void print_header(void)
{
    bool n3ds = false; APT_CheckNew3DS(&n3ds);
    printf("\x1b[2;1HLomax Plus - %s\n", n3ds ? "New 3DS" : "3DS");
    printf("Gra: sdmc:/3ds/lomaxplus/\n");
    printf("Start: menu Lomax Plus\n");
}
static void console_redraw(void)
{
    consoleClear();
    print_header();
    if (g_last_osd[0]) printf("\x1b[28;1H%-39s", g_last_osd);
}
static int console_free(void) { return g_scr_mode != 2 && !g_bot_img; }

int host_has_dual(void) { return 1; }
void host_set_screen(int m)
{
    if (m < 0 || m > 2 || m == g_scr_mode) return;
    int was = g_scr_mode;
    g_scr_mode = m;
    if (!g_lcd && gspLcdInit() == 0) g_lcd = 1;
    if (g_lcd) {
        GSPLCD_PowerOnBacklight(GSPLCD_SCREEN_BOTH);
        if (m == 1) GSPLCD_PowerOffBacklight(GSPLCD_SCREEN_BOTTOM);
        if (m == 2) GSPLCD_PowerOffBacklight(GSPLCD_SCREEN_TOP);
    }
    if (m == 2) { set3d(0); g_bot_img = 0; }
    else if (was == 2 || g_bot_img) { g_bot_img = 0; console_redraw(); }
}
/* tryb podwojny: menu i okienka gry na dolnym ekranie; gdy ich nie ma - komunikaty i FPS */
void host_bottom16(const uint16_t *px, int w, int h, int pitch, int used)
{
    if (g_scr_mode != 0) return;
    if (used) { draw_scr(GFX_BOTTOM, GFX_LEFT, px, w, h, pitch); g_bot_img = 1; }
    else if (g_bot_img) { g_bot_img = 0; console_redraw(); }
}

int host_present16(const uint16_t *px, int w, int h, int pitch)
{
    set3d(0);
    draw16(GFX_LEFT, px, w, h, pitch);
    frame_done();
    return 1;
}

/* 3D: suwak 3DS; obraz dla obu oczu */
float host_stereo(void) { float s = osGet3DSliderState(); return s > 0.02f ? s : 0.0f; }
int host_present_stereo16(const uint16_t *l, const uint16_t *r, int w, int h, int pitch)
{
    set3d(1);
    draw16(GFX_LEFT, l, w, h, pitch);
    draw16(GFX_RIGHT, r, w, h, pitch);
    frame_done();
    return 1;
}

void host_present(const uint32_t *px, int w, int h, int pitch)
{
    static u16 *buf; static int n;
    if (n < w * h) { free(buf); buf = malloc(w * h * 2); n = w * h; }
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        uint32_t c = px[y * pitch + x];
        buf[y * w + x] = (u16)(((c >> 8) & 0xf800) | ((c >> 5) & 0x07e0) | ((c >> 3) & 0x1f));
    }
    set3d(0);
    draw16(GFX_LEFT, buf, w, h, w);
    frame_done();
}

/* komunikaty Lomax Plus na dolnym ekranie (bez polskich znakow - konsola ma tylko ASCII) */
void host_osd(const char *s, int fps)
{
    static char last[128];
    if (fps >= 0) { if (fps != g_fps_on) { g_fps_on = fps; if (!fps && console_free()) printf("\x1b[1;1H          "); } return; }
    if (!s || !strcmp(s, last)) return;
    snprintf(last, sizeof last, "%s", s);
    char a[64]; int j = 0;
    for (const unsigned char *p = (const unsigned char *)s; *p && j < 39; p++) {
        if (*p < 0x80) a[j++] = (char)*p;
        else if ((*p & 0xe0) == 0xc0 && p[1]) {
            unsigned u = ((*p & 0x1f) << 6) | (p[1] & 0x3f); p++;
            switch (u) { case 0x105: a[j++] = 'a'; break; case 0x107: a[j++] = 'c'; break; case 0x119: a[j++] = 'e'; break;
                case 0x142: a[j++] = 'l'; break; case 0x144: a[j++] = 'n'; break; case 0xf3: a[j++] = 'o'; break;
                case 0x15b: a[j++] = 's'; break; case 0x17a: case 0x17c: a[j++] = 'z'; break;
                case 0x104: a[j++] = 'A'; break; case 0x106: a[j++] = 'C'; break; case 0x118: a[j++] = 'E'; break;
                case 0x141: a[j++] = 'L'; break; case 0x143: a[j++] = 'N'; break; case 0xd3: a[j++] = 'O'; break;
                case 0x15a: a[j++] = 'S'; break; case 0x179: case 0x17b: a[j++] = 'Z'; break;
                default: a[j++] = '?'; }
        } else if ((*p & 0xf0) == 0xe0 && p[1] && p[2]) { p += 2; a[j++] = '?'; }
    }
    a[j] = 0;
    snprintf(g_last_osd, sizeof g_last_osd, "%s", a);
    if (console_free()) printf("\x1b[28;1H%-39s", a);
}

/* ------------------------------------------------ start */
void host_init(int argc, char **argv)
{
    (void)argc; (void)argv;
    snprintf(g_gamedir, sizeof g_gamedir, "%s", "sdmc:/3ds/lomaxplus");
    char p[600]; struct stat st;
    snprintf(p, sizeof p, "%s/%s", g_gamedir, g_exe_name);
    if (stat(p, &st) != 0) g_exe_name = "LOMAX.EXE";
    g_t0 = osGetTime();
    hidInit();
    bool n3ds = false; APT_CheckNew3DS(&n3ds);
    lp_log("Lomax Plus port (%s), gra: %s/%s\n", n3ds ? "New 3DS" : "3DS", g_gamedir, g_exe_name);
}

void host_shutdown(void)
{
    extern uint32_t heap_used(void);
    lp_log("koniec: %llu instrukcji w %u ms, klatek %d, sterta goscia %u KB\n",
           (unsigned long long)cpu.icount, host_ticks() - 1000, g_frames, heap_used() / 1024);
    if (g_audio) { ndspExit(); g_audio = 0; }
    if (g_lcd) { GSPLCD_PowerOnBacklight(GSPLCD_SCREEN_BOTH); gspLcdExit(); g_lcd = 0; }
    gfxExit();
}

extern int lp_main(int argc, char **argv);
int main(int argc, char **argv)
{
    osSetSpeedupEnable(true);                  /* New 3DS: 804 MHz + L2 */
    gfxInit(GSP_RGB565_OES, GSP_RGB565_OES, false);
    consoleInit(GFX_BOTTOM, NULL);
    print_header();
    struct stat st;
    if (stat("sdmc:/3ds/lomaxplus/LOMAX.EXE", &st) != 0 && stat("sdmc:/3ds/lomaxplus/LOMAX_PLUS.EXE", &st) != 0) {
        printf("BRAK LOMAX.EXE w sdmc:/3ds/lomaxplus/\n\nSTART - wyjscie\n");
        while (aptMainLoop()) { hidScanInput(); if (hidKeysDown() & KEY_START) break; gspWaitForVBlank(); }
        gfxExit();
        return 0;
    }
    int r = lp_main(argc, argv);
    return r;
}
