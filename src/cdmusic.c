/* Lomax: CD-Audio -> pliki MUSIC\TRACKnn.MP3/WAV (Herbaciarz) */
typedef unsigned long DWORD;
typedef void *HWND;
typedef DWORD (__stdcall *mci_t)(const char *, char *, unsigned, HWND);
typedef int (__cdecl *wsprintf_t)(char *, const char *, ...);

#define IAT_MCI      ((mci_t *)0x5a8aa4)
void __cdecl lw_log(const char *fmt, ...);
#define IAT_WSPRINTF ((wsprintf_t *)0x5a89b4)

static mci_t real_mci;
static int files_mode;
static int paused;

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
static int open_track(int t) {
    char cmd[128];
    real_mci("close lmxmus", 0, 0, 0);
    (*IAT_WSPRINTF)(cmd, "open \"MUSIC\\TRACK%02d.MP3\" type mpegvideo alias lmxmus", t);
    if (real_mci(cmd, 0, 0, 0) == 0) return 1;
    (*IAT_WSPRINTF)(cmd, "open \"MUSIC\\TRACK%02d.WAV\" type waveaudio alias lmxmus", t);
    if (real_mci(cmd, 0, 0, 0) == 0) return 1;
    return 0;
}

DWORD __stdcall my_mci(const char *c, char *ret, unsigned n, HWND h) {
    if (!files_mode || !has_cdaudio(c)) return real_mci(c, ret, n, h);
    if (starts(c, "close cdaudio")) { real_mci("close lmxmus", 0, 0, 0); return 0; }
    if (starts(c, "status cdaudio position")) {
        real_mci("pause lmxmus", 0, 0, 0);
        paused = 1;
        if (ret && n > 1) { ret[0] = 'P'; ret[1] = 0; }
        return 0;
    }
    if (starts(c, "stop cdaudio")) {
        if (!paused) real_mci("stop lmxmus", 0, 0, 0);
        return 0;
    }
    if (starts(c, "play cdaudio from ")) {
        const char *p = c + 18;
        if (*p == 'P') { paused = 0; return real_mci("play lmxmus notify", 0, 0, h); }
        paused = 0;
        if (!open_track(num(p))) { lw_log("Muzyka: brak pliku MUSIC\\TRACK%02d.MP3/.WAV", num(p)); return 1; }
        lw_log("Muzyka: sciezka %d", num(p));
        return real_mci("play lmxmus notify", 0, 0, h);
    }
    return 0;   /* open/set/... cdaudio: udajemy sukces */
}

void __cdecl music_init(void) {
    real_mci = *IAT_MCI;
    if (open_track(2)) {
        real_mci("close lmxmus", 0, 0, 0);
        files_mode = 1;
    }
    lw_log("Muzyka: %s", files_mode ? "pliki z folderu MUSIC" : "brak MUSIC\\TRACK02 - CD-Audio (jesli jest plyta)");
    *IAT_MCI = my_mci;
}
