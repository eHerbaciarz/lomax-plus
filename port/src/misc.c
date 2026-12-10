/* Lomax Plus port - WINMM, ADVAPI32 (rejestr -> ini), OLE32, COMCTL32, COMDLG32, WINSPOOL, dodatki KERNEL32 */
#include "win32.h"
#include "host.h"
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <sys/stat.h>

#define A(i) arg(c, i)

/* ------------------------------------------------ timery multimedialne (wolane z sched_tick) */
typedef struct { int used; uint32_t id, delay, proc, user, flags, next; } MMTimer;
static MMTimer g_mt[8];
static int g_in_tick;

void sched_tick(void)
{
    static int thr = -1; static uint32_t t0; static uint64_t i0;
    if (thr < 0) { thr = getenv("LP_THROTTLE") ? atoi(getenv("LP_THROTTLE")) : 0; t0 = host_ticks(); i0 = cpu.icount; }
    if (thr > 0) {   /* symulacja wolnego procesora: max thr MIPS */
        for (;;) { uint32_t el = host_ticks() - t0; if ((cpu.icount - i0) <= (uint64_t)el * thr * 1000) break; host_wait(1); }
    }
    if (g_in_tick) return;
    g_in_tick = 1;
    uint32_t now = host_ticks();
    for (int i = 0; i < 8; i++) {
        MMTimer *t = &g_mt[i];
        if (!t->used || (int32_t)(now - t->next) < 0) continue;
        if (t->flags & 1) { t->next += t->delay; if ((int32_t)(now - t->next) > 200) t->next = now + t->delay; }
        else t->used = 0;
        guest_call(t->proc, 5, t->id, 0, t->user, 0, 0);
    }
    extern void music_poll(void); music_poll();
    g_in_tick = 0;
}

static uint32_t w_timeGetTime(Cpu *c) { (void)c; return host_ticks(); }
static uint32_t w_timeSetEvent(Cpu *c)
{
    for (int i = 0; i < 8; i++) if (!g_mt[i].used) {
        MMTimer *t = &g_mt[i];
        t->used = 1; t->id = i + 1; t->delay = A(0) ? A(0) : 1; t->proc = A(2); t->user = A(3); t->flags = A(4);
        t->next = host_ticks() + t->delay;
        lp_log("timeSetEvent(%u ms, proc %08x, flags %x) -> %u\n", t->delay, t->proc, t->flags, t->id);
        return t->id;
    }
    return 0;
}
static uint32_t w_timeKillEvent(Cpu *c) { if (A(0) >= 1 && A(0) <= 8) g_mt[A(0) - 1].used = 0; return 0; }
static uint32_t w_timeGetDevCaps(Cpu *c) { wr32(A(0), 1); wr32(A(0) + 4, 1000000); return 0; }
static uint32_t w_timeBeginPeriod(Cpu *c) { (void)c; return 0; }
static uint32_t w_timeEndPeriod(Cpu *c) { (void)c; return 0; }
static uint32_t w_auxGetNumDevs(Cpu *c) { (void)c; return 0; }
static uint32_t w_auxGetDevCapsA(Cpu *c) { (void)c; return 2; }
static uint32_t w_auxGetVolume(Cpu *c) { wr32(A(1), 0xffffffffu); return 0; }
static uint32_t w_auxSetVolume(Cpu *c) { (void)c; return 0; }
static uint32_t w_mciSendStringA(Cpu *c)
{
    lp_log("mciSendStringA('%s')\n", gstr(A(0)));
    if (A(1) && A(2)) wr8(A(1), 0);
    return 0;
}

/* pad -> joyGetPosEx (uklad XInput: 0 A 1 B 2 X 3 Y 4 LB 5 RB 6 Back 7 Start 8 LS 9 RS, bity 16-19 krzyzak) */
static uint32_t w_joyGetPosEx(Cpu *c)
{
    uint32_t b; int ax[6];
    if (A(0) != 0 || !host_pad(&b, ax)) return 167;   /* JOYERR_UNPLUGGED */
    uint32_t j = A(1);
    wr32(j + 8, (uint32_t)(ax[0] + 32768)); wr32(j + 12, (uint32_t)(ax[1] + 32768));
    wr32(j + 16, (uint32_t)(ax[4] + 32768)); wr32(j + 20, (uint32_t)(ax[2] + 32768));
    wr32(j + 24, (uint32_t)(ax[3] + 32768)); wr32(j + 28, (uint32_t)(ax[5] + 32768));
    wr32(j + 32, b & 0xffff); wr32(j + 36, 0);
    uint32_t pov = 0xffff, up = b >> 16 & 1, dn = b >> 17 & 1, lf = b >> 18 & 1, rt = b >> 19 & 1;
    if (up) pov = rt ? 4500 : lf ? 31500 : 0;
    else if (dn) pov = rt ? 13500 : lf ? 22500 : 18000;
    else if (rt) pov = 9000;
    else if (lf) pov = 27000;
    wr32(j + 40, pov);
    return 0;
}
static uint32_t w_joyGetDevCapsA(Cpu *c)
{
    uint32_t b; int ax[6];
    if (A(0) != 0 || !host_pad(&b, ax)) return 167;
    memset(gp(A(1)), 0, A(2));
    wr16(A(1), 0x045e); wr16(A(1) + 2, 0x028e);
    strcpy(gstr(A(1) + 4), "Lomax Plus pad");
    return 0;
}
static uint32_t w_joyGetNumDevs(Cpu *c) { (void)c; return 1; }

/* ------------------------------------------------ rejestr -> ini (sekcja = sciezka klucza) */
extern const char *ini_get(const char *sec, const char *key);
extern void ini_set(const char *sec, const char *key, const char *val);
static char g_keys[32][200];
static uint32_t key_new(uint32_t parent, const char *sub)
{
    char p[200];
    int pi = (int)(parent - 0x9000) / 4;
    const char *base = (parent >= 0x9000 && pi < 32) ? g_keys[pi] : (parent == 0x80000001u ? "HKCU" : "HKLM");
    snprintf(p, sizeof p, "%s%s%s", base, sub && *sub ? "\\" : "", sub ? sub : "");
    for (int i = 0; i < 32; i++) if (!strcasecmp(g_keys[i], p)) return 0x9000 + i * 4;
    for (int i = 0; i < 32; i++) if (!g_keys[i][0]) { snprintf(g_keys[i], 200, "%s", p); return 0x9000 + i * 4; }
    return 0x9000;
}
static const char *key_path(uint32_t h) { int i = (int)(h - 0x9000) / 4; return (h >= 0x9000 && i < 32) ? g_keys[i] : "?"; }
static uint32_t w_RegOpenKeyExA(Cpu *c) { wr32(A(4), key_new(A(0), A(1) ? gstr(A(1)) : "")); return 0; }
static uint32_t w_RegCreateKeyExA(Cpu *c) { wr32(A(7), key_new(A(0), A(1) ? gstr(A(1)) : "")); if (A(8)) wr32(A(8), 2); return 0; }
static uint32_t w_RegCloseKey(Cpu *c) { (void)c; return 0; }
static uint32_t w_RegQueryValueExA(Cpu *c)
{
    const char *name = A(1) ? gstr(A(1)) : "";
    const char *v = ini_get(key_path(A(0)), name);
    if (!v) return 2;
    uint32_t type = 1, n; uint8_t buf[512];
    if (v[0] == 'd') { type = 4; uint32_t d = (uint32_t)strtoul(v + 2, 0, 10); memcpy(buf, &d, 4); n = 4; }
    else if (v[0] == 'b') { type = 3; n = 0; for (const char *p = v + 2; p[0] && p[1] && n < sizeof buf; p += 2) { unsigned x; sscanf(p, "%2x", &x); buf[n++] = (uint8_t)x; } }
    else { n = (uint32_t)strlen(v + 2) + 1; if (n > sizeof buf) n = sizeof buf; memcpy(buf, v + 2, n); }
    if (A(3)) wr32(A(3), type);
    if (A(5)) {
        uint32_t cap = rd32(A(5)); wr32(A(5), n);
        if (A(4)) { if (cap < n) return 234; memcpy(gp(A(4)), buf, n); }
    }
    return 0;
}
static uint32_t w_RegSetValueExA(Cpu *c)
{
    const char *name = A(1) ? gstr(A(1)) : "";
    uint32_t type = A(3), d = A(4), n = A(5);
    char v[300];
    if (type == 4) snprintf(v, sizeof v, "d:%u", rd32(d));
    else if (type == 1 || type == 2) snprintf(v, sizeof v, "s:%s", gstr(d));
    else { int j = snprintf(v, sizeof v, "b:"); for (uint32_t i = 0; i < n && j < 290; i++) j += snprintf(v + j, sizeof v - j, "%02x", rd8(d + i)); }
    ini_set(key_path(A(0)), name, v);
    return 0;
}

/* ------------------------------------------------ OLE / COMCTL / COMDLG / WINSPOOL */
static uint32_t w_CoInitialize(Cpu *c) { (void)c; return 0; }
static uint32_t w_CoUninitialize(Cpu *c) { (void)c; return 0; }
static uint32_t w_CoCreateInstance(Cpu *c) { lp_log("CoCreateInstance - brak\n"); if (A(4)) wr32(A(4), 0); return 0x80040154u; }
static uint32_t w_PropertySheetA(Cpu *c) { (void)c; lp_log("PropertySheetA - pomijam\n"); return 0xffffffffu; }
static uint32_t w_CreatePropertySheetPageA(Cpu *c) { (void)c; return 0x6610; }
static uint32_t w_DestroyPropertySheetPage(Cpu *c) { (void)c; return 1; }
static uint32_t w_InitCommonControls(Cpu *c) { (void)c; return 0; }
static uint32_t w_ImageList_Destroy(Cpu *c) { (void)c; return 1; }
static uint32_t w_GetFileTitleA(Cpu *c)
{
    const char *s = gstr(A(0)), *b = strrchr(s, '\\'); b = b ? b + 1 : s;
    if (A(2) <= strlen(b)) return (uint32_t)strlen(b) + 1;
    strcpy(gstr(A(1)), b); return 0;
}
static uint32_t w_OpenPrinterA(Cpu *c) { (void)c; return 0; }
static uint32_t w_ClosePrinter(Cpu *c) { (void)c; return 1; }
static uint32_t w_DocumentPropertiesA(Cpu *c) { (void)c; return 0xffffffffu; }

/* ------------------------------------------------ KERNEL32 (dodatkowe, z GetProcAddress) */
static uint32_t w_GetTickCount(Cpu *c) { (void)c; return host_ticks(); }
static uint32_t w_Sleep(Cpu *c) { host_wait(A(0)); return 0; }
static uint32_t w_GetLocalTime(Cpu *c)
{
    time_t t = time(NULL); struct tm *tm = localtime(&t); uint32_t o = A(0);
    wr16(o, tm->tm_year + 1900); wr16(o + 2, tm->tm_mon + 1); wr16(o + 4, tm->tm_wday); wr16(o + 6, tm->tm_mday);
    wr16(o + 8, tm->tm_hour); wr16(o + 10, tm->tm_min); wr16(o + 12, tm->tm_sec); wr16(o + 14, 0);
    return 0;
}
static uint32_t w_GetSystemTime(Cpu *c) { return w_GetLocalTime(c); }
static uint32_t w_GetFileAttributesA(Cpu *c)
{
    char hp[600]; path_host(gstr(A(0)), hp, sizeof hp); struct stat st;
    if (stat(hp, &st) != 0) return 0xffffffffu;
    return S_ISDIR(st.st_mode) ? 0x10 : 0x80;
}
static uint32_t w_CreateDirectoryA(Cpu *c) { char hp[600]; path_host(gstr(A(0)), hp, sizeof hp); extern int lp_mkdir(const char *); return lp_mkdir(hp) == 0; }
static uint32_t w_QueryPerformanceCounter(Cpu *c) { uint64_t t = (uint64_t)host_ticks() * 1000; wr32(A(0), (uint32_t)t); wr32(A(0) + 4, (uint32_t)(t >> 32)); return 1; }
static uint32_t w_QueryPerformanceFrequency(Cpu *c) { wr32(A(0), 1000000); wr32(A(0) + 4, 0); return 1; }
static uint32_t w_OutputDebugStringA(Cpu *c) { lp_log("dbg: %s\n", gstr(A(0))); return 0; }

static const ApiDef misc[] = {
    STDCALL("WINMM.dll", timeGetTime, 0), STDCALL("WINMM.dll", timeSetEvent, 5), STDCALL("WINMM.dll", timeKillEvent, 1),
    STDCALL("WINMM.dll", timeGetDevCaps, 2), STDCALL("WINMM.dll", timeBeginPeriod, 1), STDCALL("WINMM.dll", timeEndPeriod, 1),
    STDCALL("WINMM.dll", auxGetNumDevs, 0), STDCALL("WINMM.dll", auxGetDevCapsA, 3), STDCALL("WINMM.dll", auxGetVolume, 2),
    STDCALL("WINMM.dll", auxSetVolume, 2), STDCALL("WINMM.dll", mciSendStringA, 4), STDCALL("WINMM.dll", joyGetPosEx, 2),
    STDCALL("WINMM.dll", joyGetDevCapsA, 3), STDCALL("WINMM.dll", joyGetNumDevs, 0),
    STDCALL("ADVAPI32.dll", RegOpenKeyExA, 5), STDCALL("ADVAPI32.dll", RegCreateKeyExA, 9), STDCALL("ADVAPI32.dll", RegCloseKey, 1),
    STDCALL("ADVAPI32.dll", RegQueryValueExA, 6), STDCALL("ADVAPI32.dll", RegSetValueExA, 6),
    STDCALL("ole32.dll", CoInitialize, 1), STDCALL("ole32.dll", CoUninitialize, 0), STDCALL("ole32.dll", CoCreateInstance, 5),
    STDCALL("COMCTL32.dll", PropertySheetA, 1), STDCALL("COMCTL32.dll", CreatePropertySheetPageA, 1),
    STDCALL("COMCTL32.dll", DestroyPropertySheetPage, 1), STDCALL("COMCTL32.dll", ImageList_Destroy, 1),
    { "COMCTL32.dll", "COMCTL32.dll#17", w_InitCommonControls, 0 },
    STDCALL("comdlg32.dll", GetFileTitleA, 3),
    STDCALL("WINSPOOL.DRV", OpenPrinterA, 3), STDCALL("WINSPOOL.DRV", ClosePrinter, 1), STDCALL("WINSPOOL.DRV", DocumentPropertiesA, 6),
    STDCALL("KERNEL32.dll", GetTickCount, 0), STDCALL("KERNEL32.dll", Sleep, 1), STDCALL("KERNEL32.dll", GetLocalTime, 1),
    STDCALL("KERNEL32.dll", GetSystemTime, 1), STDCALL("KERNEL32.dll", GetFileAttributesA, 1),
    STDCALL("KERNEL32.dll", CreateDirectoryA, 2), STDCALL("KERNEL32.dll", QueryPerformanceCounter, 1),
    STDCALL("KERNEL32.dll", QueryPerformanceFrequency, 1), STDCALL("KERNEL32.dll", OutputDebugStringA, 1),
    { 0 }
};

void misc_init(void) { api_register(misc); extern void music_init(void); music_init(); }
