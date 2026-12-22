/* Lomax Plus port - interfejs platformy (SDL2 na PC/Switch/Vita, null do testow) */
#ifndef LP_HOST_H
#define LP_HOST_H
#include <stdint.h>

enum { HE_NONE, HE_KEYDOWN, HE_KEYUP, HE_QUIT, HE_ACTIVATE };
typedef struct { int type; uint32_t vk, scan; } HostEvent;

int      host_poll(HostEvent *e);
void     host_idle(void);              /* brak komunikatow w PeekMessage */
void     host_wait(uint32_t ms);
uint32_t host_ticks(void);             /* ms */
int      host_screen_w(void);
int      host_screen_h(void);
int      host_key_down(int vk);

/* obraz: XRGB8888, wiersze od gory */
void     host_present(const uint32_t *px, int w, int h, int pitch_px);
int      host_present16(const uint16_t *px, int w, int h, int pitch_px);   /* RGB565; 0 = nieobslugiwane */
void     host_osd(const char *utf8, int fps);
/* 3D: sila 0..1 (suwak 3DS; 0 = brak), obraz dla dwoch oczu RGB565 */
float    host_stereo(void);
int      host_present_stereo16(const uint16_t *l, const uint16_t *r, int w, int h, int pitch_px);
/* ustawienia obrazu z Lomax Plus: filtr 0 brak 1 scanlines 2 CRT 3 Scale2x 4 ostre; wygladzanie; skala calkowita */
void     host_set_video(int filter, int smooth, int ints);
/* dwa ekrany (3DS): tryb 0 oba (dolny: menu/okienka gdy uzyte), 1 tylko gorny, 2 tylko dolny */
int      host_has_dual(void);
void     host_set_screen(int mode);
void     host_bottom16(const uint16_t *px, int w, int h, int pitch_px, int used);   /* tekst na ekranie (NULL = brak) */

/* dzwiek: callback mieszajacy, stereo s16 */
typedef void (*HostMixFn)(int16_t *out, int frames);
int      host_audio_start(int rate, HostMixFn fn);   /* ustawia g_out_rate */
extern int g_out_rate;
void     host_audio_lock(int lock);

/* pad: przyciski w ukladzie XInput (bity), osie -32768..32767 */
int      host_pad(uint32_t *buttons, int axes[6]);

#endif
