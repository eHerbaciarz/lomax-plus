/* Lomax Plus: CD-Audio -> pliki MUSIC\TRACKnn.FLAC/OGG/MP3/WAV (Herbaciarz)
 * Z LOMAXPLUS_AUDIO.DLL: wszystkie formaty + glosnosc. Bez niej: MP3/WAV przez MCI. */
typedef unsigned long DWORD;
typedef void *HWND;
typedef void *HANDLE;
typedef DWORD (__stdcall *mci_t)(const char *, char *, unsigned, HWND);
typedef int (__cdecl *wsprintf_t)(char *, const char *, ...);
typedef HANDLE (__stdcall *GetModuleHandleA_t)(const char *);
typedef void *(__stdcall *GetProcAddress_t)(HANDLE, const char *);

#define IAT_MCI      ((mci_t *)0x5a8aa4)
#define IAT_WSPRINTF ((wsprintf_t *)0x5a89b4)
#define I_GetModuleHandleA (*(GetModuleHandleA_t *)0x5a878c)
#define I_GetProcAddress   (*(GetProcAddress_t *)0x5a8800)
void __cdecl lw_log(const char *fmt, ...);

static mci_t real_mci;
static int files_mode, paused, use_dll, vol = 100;
static DWORD (__stdcall *p_GetFileAttributesA)(const char *);
static int (__cdecl *a_play)(const char *, HWND);
static void (__cdecl *a_stop)(void), (__cdecl *a_pause)(void), (__cdecl *a_resume)(void), (__cdecl *a_volume)(int);
static const char *const ext[4] = {"FLAC", "OGG", "MP3", "WAV"};

static int starts(const char *s, const char *p) {
    while (*p) if (*s++ != *p++) return 0;
    return 1;
}
static int has_cdaudio(const char *s) {
    for (; *s; s++) if (starts(s, "cdaudio")) return 1;
    return 0;
}
static int num(const char *s) {
    int n = 0;
    while (*s >= '0' && *s <= '9') n = n * 10 + (*s++ - '0');
    return n;
}
/* pierwszy istniejacy plik utworu; zwraca indeks formatu albo -1 */
static int find_track(int t, char *path) {
    for (int i = 0; i < 4; i++) {
        if (!use_dll && i < 2) continue;              /* FLAC/OGG tylko z biblioteka */
        (*IAT_WSPRINTF)(path, "MUSIC\\TRACK%02d.%s", t, ext[i]);
        if (p_GetFileAttributesA(path) != 0xffffffff) return i;
    }
    return -1;
}
static void mci_volume(void) {
    char cmd[64];
    (*IAT_WSPRINTF)(cmd, "setaudio lmxmus volume to %d", vol * 10);
    real_mci(cmd, 0, 0, 0);
}
static int start_track(int t, HWND h) {
    char path[64], cmd[128];
    int f = find_track(t, path);
    if (f < 0) { lw_log("Muzyka: brak pliku MUSIC\\TRACK%02d (.FLAC/.OGG/.MP3/.WAV)", t); return 0; }
    lw_log("Muzyka: sciezka %d (%s)", t, path);
    if (use_dll) { a_volume(vol); int ok = a_play(path, h); if (!ok) lw_log("Muzyka: nie udalo sie odtworzyc %s", path); return ok; }
    real_mci("close lmxmus", 0, 0, 0);
    (*IAT_WSPRINTF)(cmd, "open \"%s\" type %s alias lmxmus", path, f == 2 ? "mpegvideo" : "waveaudio");
    if (real_mci(cmd, 0, 0, 0)) return 0;
    mci_volume();
    return real_mci("play lmxmus notify", 0, 0, h) == 0;
}

DWORD __stdcall my_mci(const char *c, char *ret, unsigned n, HWND h) {
    if (!files_mode || !has_cdaudio(c)) return real_mci(c, ret, n, h);
    if (starts(c, "close cdaudio")) { if (use_dll) a_stop(); else real_mci("close lmxmus", 0, 0, 0); return 0; }
    if (starts(c, "status cdaudio position")) {
        if (use_dll) a_pause(); else real_mci("pause lmxmus", 0, 0, 0);
        paused = 1;
        if (ret && n > 1) { ret[0] = 'P'; ret[1] = 0; }
        return 0;
    }
    if (starts(c, "stop cdaudio")) {
        if (!paused) { if (use_dll) a_stop(); else real_mci("stop lmxmus", 0, 0, 0); }
        return 0;
    }
    if (starts(c, "play cdaudio from ")) {
        const char *p = c + 18;
        if (*p == 'P') {
            paused = 0;
            if (use_dll) { a_resume(); return 0; }
            return real_mci("play lmxmus notify", 0, 0, h);
        }
        paused = 0;
        return start_track(num(p), h) ? 0 : 1;
    }
    return 0;   /* open/set/... cdaudio: udajemy sukces */
}

/* glosnosc muzyki 0-100 (menu gry) */
void __cdecl music_set_volume(int v) {
    vol = v < 0 ? 0 : v > 100 ? 100 : v;
    if (!files_mode) return;
    if (use_dll) a_volume(vol); else mci_volume();
}

extern int g_musvol;
void __cdecl music_init(void) {
    char path[64];
    real_mci = *IAT_MCI;
    vol = g_musvol * 10;
    HANDLE k = I_GetModuleHandleA("KERNEL32.dll");
    p_GetFileAttributesA = I_GetProcAddress(k, "GetFileAttributesA");
    HANDLE (__stdcall *LL)(const char *) = I_GetProcAddress(k, "LoadLibraryA");
    HANDLE dll = LL ? LL("LOMAXPLUS_AUDIO.DLL") : 0;
    if (dll) {
        a_play = I_GetProcAddress(dll, "lpa_play"); a_stop = I_GetProcAddress(dll, "lpa_stop");
        a_pause = I_GetProcAddress(dll, "lpa_pause"); a_resume = I_GetProcAddress(dll, "lpa_resume");
        a_volume = I_GetProcAddress(dll, "lpa_volume");
        use_dll = a_play && a_stop && a_pause && a_resume && a_volume;
    }
    files_mode = find_track(2, path) >= 0;
    lw_log("Muzyka: %s; odtwarzacz %s", files_mode ? path : "brak MUSIC\\TRACK02 - CD-Audio (jesli jest plyta)",
           use_dll ? "LOMAXPLUS_AUDIO.DLL (FLAC/OGG/MP3/WAV)" : "MCI (MP3/WAV)");
    *IAT_MCI = my_mci;
}
