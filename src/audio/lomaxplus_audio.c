/* Lomax Plus - odtwarzacz muzyki z plikow (LOMAXPLUS_AUDIO.DLL) - Herbaciarz
 *
 * Zastepuje muzyke z CD: FLAC, OGG (Vorbis), MP3 i WAV dekodowane programowo
 * (dr_flac, stb_vorbis, dr_mp3, dr_wav - domena publiczna / MIT-0),
 * odtwarzanie przez waveOut w osobnym watku, glosnosc 0-100.
 * Po koncu utworu wysyla MM_MCINOTIFY (MCI_NOTIFY_SUCCESSFUL) do okna gry -
 * tak jak robilo to CD-Audio, wiec gra sama zapetla muzyke.
 */
#include <windows.h>
#include <mmsystem.h>

#define DR_FLAC_IMPLEMENTATION
#define DR_FLAC_NO_STDIO_WCHAR
#include "dr_flac.h"
#define DR_MP3_IMPLEMENTATION
#include "dr_mp3.h"
#define DR_WAV_IMPLEMENTATION
#include "dr_wav.h"
#include "stb_vorbis.c"

typedef struct {
    int kind;                 /* 1 flac, 2 ogg, 3 mp3, 4 wav */
    drflac *flac; stb_vorbis *ogg; drmp3 mp3; drwav wav;
    unsigned rate, ch;
} dec_t;

static void dec_close(dec_t *d);
static int dec_open(dec_t *d, const char *path) {
    ZeroMemory(d, sizeof *d);
    const char *e = path + lstrlenA(path);
    while (e > path && e[-1] != '.') e--;
    if (!lstrcmpiA(e, "flac")) {
        d->flac = drflac_open_file(path, 0);
        if (!d->flac) return 0;
        d->kind = 1; d->rate = d->flac->sampleRate; d->ch = d->flac->channels;
    } else if (!lstrcmpiA(e, "ogg")) {
        int err = 0;
        d->ogg = stb_vorbis_open_filename(path, &err, 0);
        if (!d->ogg) return 0;
        stb_vorbis_info i = stb_vorbis_get_info(d->ogg);
        d->kind = 2; d->rate = i.sample_rate; d->ch = i.channels;
    } else if (!lstrcmpiA(e, "mp3")) {
        if (!drmp3_init_file(&d->mp3, path, 0)) return 0;
        d->kind = 3; d->rate = d->mp3.sampleRate; d->ch = d->mp3.channels;
    } else if (!lstrcmpiA(e, "wav")) {
        if (!drwav_init_file(&d->wav, path, 0)) return 0;
        d->kind = 4; d->rate = d->wav.sampleRate; d->ch = d->wav.channels;
    } else return 0;
    if (d->ch < 1 || d->ch > 2) { dec_close(d); return 0; }   /* tylko mono i stereo */
    return d->rate > 0;
}
/* czyta do n ramek stereo/mono s16; zwraca liczbe ramek */
static unsigned dec_read(dec_t *d, short *out, unsigned n) {
    switch (d->kind) {
    case 1: return (unsigned)drflac_read_pcm_frames_s16(d->flac, n, out);
    case 2: return (unsigned)stb_vorbis_get_samples_short_interleaved(d->ogg, (int)d->ch, out, (int)(n * d->ch));
    case 3: return (unsigned)drmp3_read_pcm_frames_s16(&d->mp3, n, out);
    case 4: return (unsigned)drwav_read_pcm_frames_s16(&d->wav, n, out);
    }
    return 0;
}
static void dec_close(dec_t *d) {
    if (d->kind == 1) drflac_close(d->flac);
    if (d->kind == 2) stb_vorbis_close(d->ogg);
    if (d->kind == 3) drmp3_uninit(&d->mp3);
    if (d->kind == 4) drwav_uninit(&d->wav);
    d->kind = 0;
}

#define NBUF 4
#define BUF_FRAMES 4096
static dec_t dec;
static HWAVEOUT wo;
static WAVEHDR hdr[NBUF];
static short pcm[NBUF][BUF_FRAMES * 2];
static HANDLE ev, thr, lock;
static volatile LONG playing, paused, stop_req, volume = 100;
static HWND notify_wnd;
static int at_end;

static void fill(int i) {
    unsigned n = at_end ? 0 : dec_read(&dec, pcm[i], BUF_FRAMES);
    if (n < BUF_FRAMES) at_end = 1;
    if (n == 0) { hdr[i].dwBufferLength = 0; return; }
    int v = volume, s = (int)(n * dec.ch);
    if (v < 100) for (int k = 0; k < s; k++) pcm[i][k] = (short)(pcm[i][k] * v / 100);
    hdr[i].dwBufferLength = n * dec.ch * 2;
    waveOutWrite(wo, &hdr[i], sizeof hdr[i]);
}

static DWORD WINAPI worker(LPVOID p) {
    (void)p;
    for (;;) {
        WaitForSingleObject(ev, INFINITE);
        WaitForSingleObject(lock, INFINITE);
        if (stop_req) { ReleaseMutex(lock); break; }
        int busy = 0;
        for (int i = 0; i < NBUF; i++) {
            if (hdr[i].dwFlags & WHDR_DONE) { hdr[i].dwFlags &= ~WHDR_DONE; hdr[i].dwBufferLength = 0; fill(i); }
            if (hdr[i].dwBufferLength && !(hdr[i].dwFlags & WHDR_DONE)) busy = 1;
        }
        if (!busy && at_end && playing) {
            playing = 0;
            if (notify_wnd) PostMessageA(notify_wnd, MM_MCINOTIFY, MCI_NOTIFY_SUCCESSFUL, 0);
        }
        ReleaseMutex(lock);
    }
    return 0;
}

static void shutdown_out(void) {
    if (thr) {
        stop_req = 1; SetEvent(ev);
        WaitForSingleObject(thr, 2000); CloseHandle(thr); thr = 0;
    }
    if (wo) {
        waveOutReset(wo);
        for (int i = 0; i < NBUF; i++) if (hdr[i].dwFlags & WHDR_PREPARED) waveOutUnprepareHeader(wo, &hdr[i], sizeof hdr[i]);
        waveOutClose(wo); wo = 0;
    }
    dec_close(&dec);
    playing = paused = 0;
}

/* ---- API dla moda ---- */
__declspec(dllexport) void __cdecl lpa_stop(void) {
    if (!lock) lock = CreateMutexA(0, FALSE, 0);
    shutdown_out();
}

__declspec(dllexport) int __cdecl lpa_play(const char *path, HWND notify) {
    lpa_stop();
    if (!dec_open(&dec, path)) return 0;
    WAVEFORMATEX f; ZeroMemory(&f, sizeof f);
    f.wFormatTag = WAVE_FORMAT_PCM; f.nChannels = (WORD)dec.ch; f.nSamplesPerSec = dec.rate;
    f.wBitsPerSample = 16; f.nBlockAlign = (WORD)(dec.ch * 2); f.nAvgBytesPerSec = dec.rate * f.nBlockAlign;
    if (!ev) ev = CreateEventA(0, FALSE, FALSE, 0);
    if (waveOutOpen(&wo, WAVE_MAPPER, &f, (DWORD_PTR)ev, 0, CALLBACK_EVENT) != MMSYSERR_NOERROR) { wo = 0; dec_close(&dec); return 0; }
    notify_wnd = notify; at_end = 0; stop_req = 0; playing = 1; paused = 0;
    WaitForSingleObject(lock, INFINITE);
    for (int i = 0; i < NBUF; i++) {
        ZeroMemory(&hdr[i], sizeof hdr[i]);
        hdr[i].lpData = (LPSTR)pcm[i]; hdr[i].dwBufferLength = sizeof pcm[i];
        waveOutPrepareHeader(wo, &hdr[i], sizeof hdr[i]);
        hdr[i].dwBufferLength = 0;
        fill(i);
    }
    ReleaseMutex(lock);
    thr = CreateThread(0, 0, worker, 0, 0, 0);
    return 1;
}

__declspec(dllexport) void __cdecl lpa_pause(void) { if (wo && !paused) { waveOutPause(wo); paused = 1; } }
__declspec(dllexport) void __cdecl lpa_resume(void) { if (wo && paused) { waveOutRestart(wo); paused = 0; } }
__declspec(dllexport) void __cdecl lpa_volume(int v) { volume = v < 0 ? 0 : v > 100 ? 100 : v; }
__declspec(dllexport) int __cdecl lpa_version(void) { return 1; }
