/* Lomax Plus port - muzyka z plikow MUSIC\TRACKnn (FLAC/OGG/MP3/WAV), zamiast LOMAXPLUS_AUDIO.DLL */
#include "win32.h"
#include "host.h"
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define DR_FLAC_IMPLEMENTATION
#define DR_FLAC_NO_WCHAR
#include "../../third_party/dr_flac.h"
#define DR_MP3_IMPLEMENTATION
#include "../../third_party/dr_mp3.h"
#define DR_WAV_IMPLEMENTATION
#include "../../third_party/dr_wav.h"
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wall"
#pragma GCC diagnostic ignored "-Wextra"
#include "../../third_party/stb_vorbis.c"
#pragma GCC diagnostic pop

#define A(i) arg(c, i)

typedef struct {
    int kind; drflac *flac; stb_vorbis *ogg; drmp3 mp3; drwav wav;
    unsigned rate, ch;
} Dec;

static Dec g_dec;
static volatile int g_playing, g_paused, g_ended;
static int g_vol = 100;
static uint32_t g_notify;
static int16_t g_buf[8192 * 2];
static int g_buf_n, g_buf_pos;
static uint32_t g_frac;           /* pozycja ulamkowa przy resamplingu 16.16 */

static void dec_close(Dec *d)
{
    if (d->kind == 1) drflac_close(d->flac);
    if (d->kind == 2) stb_vorbis_close(d->ogg);
    if (d->kind == 3) drmp3_uninit(&d->mp3);
    if (d->kind == 4) drwav_uninit(&d->wav);
    d->kind = 0;
}
static int dec_open(Dec *d, const char *path)
{
    memset(d, 0, sizeof *d);
    const char *e = strrchr(path, '.'); if (!e) return 0; e++;
    if (!strcasecmp(e, "flac")) { d->flac = drflac_open_file(path, 0); if (!d->flac) return 0; d->kind = 1; d->rate = d->flac->sampleRate; d->ch = d->flac->channels; }
    else if (!strcasecmp(e, "ogg")) { int err; d->ogg = stb_vorbis_open_filename(path, &err, 0); if (!d->ogg) return 0; stb_vorbis_info i = stb_vorbis_get_info(d->ogg); d->kind = 2; d->rate = i.sample_rate; d->ch = i.channels; }
    else if (!strcasecmp(e, "mp3")) { if (!drmp3_init_file(&d->mp3, path, 0)) return 0; d->kind = 3; d->rate = d->mp3.sampleRate; d->ch = d->mp3.channels; }
    else if (!strcasecmp(e, "wav")) { if (!drwav_init_file(&d->wav, path, 0)) return 0; d->kind = 4; d->rate = d->wav.sampleRate; d->ch = d->wav.channels; }
    else return 0;
    if (d->ch < 1 || d->ch > 2 || !d->rate) { dec_close(d); return 0; }
    return 1;
}
static unsigned dec_read(Dec *d, int16_t *out, unsigned n)
{
    switch (d->kind) {
    case 1: return (unsigned)drflac_read_pcm_frames_s16(d->flac, n, out);
    case 2: return (unsigned)stb_vorbis_get_samples_short_interleaved(d->ogg, (int)d->ch, out, (int)(n * d->ch));
    case 3: return (unsigned)drmp3_read_pcm_frames_s16(&d->mp3, n, out);
    case 4: return (unsigned)drwav_read_pcm_frames_s16(&d->wav, n, out);
    }
    return 0;
}

/* wolane z watku dzwieku (pod blokada hosta) */
void music_mix(int32_t *acc, int frames)
{
    if (!g_playing || g_paused || !g_dec.kind) return;
    uint32_t step = (uint32_t)(((uint64_t)g_dec.rate << 16) / g_out_rate);
    for (int f = 0; f < frames; f++) {
        while (g_buf_pos >= g_buf_n) {
            g_buf_n = (int)dec_read(&g_dec, g_buf, 4096);
            g_buf_pos = 0;
            if (!g_buf_n) { g_playing = 0; g_ended = 1; return; }
        }
        int l, r;
        if (g_dec.ch == 2) { l = g_buf[g_buf_pos * 2]; r = g_buf[g_buf_pos * 2 + 1]; } else l = r = g_buf[g_buf_pos];
        acc[f * 2] += l * g_vol / 100; acc[f * 2 + 1] += r * g_vol / 100;
        g_frac += step;
        g_buf_pos += g_frac >> 16; g_frac &= 0xffff;
    }
}

/* wolane z petli glownej: koniec utworu -> MM_MCINOTIFY jak CD-Audio */
void music_poll(void)
{
    if (g_ended) {
        g_ended = 0;
        extern void msg_post(uint32_t, uint32_t, uint32_t, uint32_t);
        if (g_notify) msg_post(g_notify, 0x3b9, 1, 0);
    }
}

static uint32_t w_lpa_stop(Cpu *c) { (void)c; host_audio_lock(1); g_playing = 0; dec_close(&g_dec); host_audio_lock(0); return 0; }
static uint32_t w_lpa_play(Cpu *c)
{
    char hp[600]; path_host(gstr(A(0)), hp, sizeof hp);
    host_audio_lock(1);
    g_playing = 0; dec_close(&g_dec);
    int ok = dec_open(&g_dec, hp);
    g_buf_n = g_buf_pos = 0; g_frac = 0; g_paused = 0; g_ended = 0;
    g_notify = A(1);
    g_playing = ok;
    host_audio_lock(0);
    lp_log("muzyka: %s -> %s\n", hp, ok ? "gra" : "blad");
    return ok;
}
static uint32_t w_lpa_pause(Cpu *c) { (void)c; g_paused = 1; return 0; }
static uint32_t w_lpa_resume(Cpu *c) { (void)c; g_paused = 0; return 0; }
static uint32_t w_lpa_volume(Cpu *c) { int v = (int)A(0); g_vol = v < 0 ? 0 : v > 100 ? 100 : v; return 0; }
static uint32_t w_lpa_version(Cpu *c) { (void)c; return 1; }

static const ApiDef lpa[] = {
    CDECL("LOMAXPLUS_AUDIO.DLL", lpa_stop), CDECL("LOMAXPLUS_AUDIO.DLL", lpa_play), CDECL("LOMAXPLUS_AUDIO.DLL", lpa_pause),
    CDECL("LOMAXPLUS_AUDIO.DLL", lpa_resume), CDECL("LOMAXPLUS_AUDIO.DLL", lpa_volume), CDECL("LOMAXPLUS_AUDIO.DLL", lpa_version),
    { 0 }
};
void music_init(void) { api_register(lpa); }
