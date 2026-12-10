/* Lomax Plus port - KERNEL32 (HLE) */
#include "win32.h"
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <time.h>
#include <dirent.h>
#include <sys/stat.h>

#define A(i) arg(c, i)
static uint32_t g_lasterr;
static uint32_t g_cmdline, g_env, g_envw, g_modname;

/* ---------- moduly (falszywe uchwyty) */
#define HMOD_FAKE 0x7e000000u
static const char *g_mods[32] = { "KERNEL32.DLL", "USER32.DLL", "GDI32.DLL", "WINMM.DLL", "DDRAW.DLL",
    "DSOUND.DLL", "DINPUT.DLL", "ADVAPI32.DLL", "OLE32.DLL", "COMCTL32.DLL", "COMDLG32.DLL",
    "WINSPOOL.DRV", "LOMAXPLUS_AUDIO.DLL", "NTDLL.DLL", "SHELL32.DLL", 0 };
extern uint32_t g_image_base;

static int mod_index(const char *name)
{
    const char *b = strrchr(name, '\\'); b = b ? b + 1 : name;
    char nm[64]; int i;
    for (i = 0; b[i] && i < 60; i++) nm[i] = toupper((unsigned char)b[i]);
    nm[i] = 0;
    if (!strchr(nm, '.')) strcat(nm, ".DLL");
    for (i = 0; g_mods[i]; i++) if (!strcmp(g_mods[i], nm)) return i;
    return -1;
}

static uint32_t w_GetModuleHandleA(Cpu *c)
{
    if (!A(0)) return g_image_base;
    int i = mod_index(gstr(A(0)));
    if (i < 0) { lp_log("GetModuleHandleA(%s) -> 0\n", gstr(A(0))); return 0; }
    return HMOD_FAKE + i * 0x10000;
}
static uint32_t w_LoadLibraryA(Cpu *c)
{
    int i = mod_index(gstr(A(0)));
    lp_log("LoadLibraryA(%s) -> %s\n", gstr(A(0)), i < 0 ? "brak" : "ok");
    if (i < 0) { g_lasterr = 126; return 0; }
    return HMOD_FAKE + i * 0x10000;
}
static uint32_t w_FreeLibrary(Cpu *c) { (void)c; return 1; }
extern int api_exists(const char *);
static uint32_t w_GetProcAddress(Cpu *c)
{
    if (A(1) < 0x10000) { lp_log("GetProcAddress(ordinal %u) -> 0\n", A(1)); return 0; }
    const char *n = gstr(A(1));
    if (api_exists(n)) return api_thunk(NULL, n);
    lp_log("GetProcAddress(%s) -> 0\n", n);
    return 0;
}
static uint32_t w_GetModuleFileNameA(Cpu *c)
{
    const char *p = "C:\\LOMAX\\LOMAX.EXE";
    if (A(0) && A(0) != g_image_base) p = "C:\\WINDOWS\\SYSTEM\\KERNEL32.DLL";
    uint32_t n = A(2);
    strncpy(gstr(A(1)), p, n); if (n) gstr(A(1))[n - 1] = 0;
    return (uint32_t)strlen(gstr(A(1)));
}

/* ---------- proces / srodowisko */
static uint32_t w_GetCommandLineA(Cpu *c) { (void)c; return g_cmdline; }
static uint32_t w_GetStartupInfoA(Cpu *c) { memset(gp(A(0)), 0, 68); wr32(A(0), 68); return 0; }
static uint32_t w_GetVersion(Cpu *c) { (void)c; return 0x0a280105; }     /* XP */
static uint32_t w_GetProcessVersion(Cpu *c) { (void)c; return 0x00040000; }
static uint32_t w_GetEnvironmentStrings(Cpu *c) { (void)c; return g_env; }
static uint32_t w_GetEnvironmentStringsW(Cpu *c) { (void)c; return g_envw; }
static uint32_t w_FreeEnvironmentStringsA(Cpu *c) { (void)c; return 1; }
static uint32_t w_FreeEnvironmentStringsW(Cpu *c) { (void)c; return 1; }
static uint32_t w_SetEnvironmentVariableA(Cpu *c) { (void)c; return 1; }
static uint32_t w_GetStdHandle(Cpu *c) { return 0x10 + (A(0) & 3); }
static uint32_t w_SetStdHandle(Cpu *c) { (void)c; return 1; }
static uint32_t w_GetFileType(Cpu *c) { return (A(0) >= 0x10 && A(0) < 0x14) ? 2 : 1; }
static uint32_t w_SetHandleCount(Cpu *c) { return A(0); }
static uint32_t w_GetACP(Cpu *c) { (void)c; return 1252; }
static uint32_t w_GetOEMCP(Cpu *c) { (void)c; return 437; }
static uint32_t w_GetCPInfo(Cpu *c) { memset(gp(A(1)), 0, 20); wr32(A(1), 1); wr8(A(1) + 4, '?'); return 1; }
static uint32_t w_ExitProcess(Cpu *c) { lp_log("ExitProcess(%u)\n", A(0)); extern void host_shutdown(void); host_shutdown(); exit((int)A(0)); }
static uint32_t w_TerminateProcess(Cpu *c) { lp_log("TerminateProcess(%u)\n", A(1)); extern void host_shutdown(void); host_shutdown(); exit((int)A(1)); }
static uint32_t w_SetErrorMode(Cpu *c) { (void)c; return 0; }
static uint32_t w_SetUnhandledExceptionFilter(Cpu *c) { (void)c; return 0; }
static uint32_t w_UnhandledExceptionFilter(Cpu *c) { (void)c; return 0; }
static uint32_t w_IsBadReadPtr(Cpu *c) { return A(0) == 0; }
static uint32_t w_IsBadWritePtr(Cpu *c) { return A(0) == 0; }
static uint32_t w_IsBadCodePtr(Cpu *c) { return A(0) == 0; }
static uint32_t w_GetLastError(Cpu *c) { (void)c; return g_lasterr; }
static uint32_t w_SetLastError(Cpu *c) { g_lasterr = A(0); return 0; }
static uint32_t w_GetCurrentProcess(Cpu *c) { (void)c; return 0xffffffffu; }
static uint32_t w_GetCurrentThread(Cpu *c) { (void)c; return 0xfffffffeu; }
static uint32_t w_GetCurrentThreadId(Cpu *c) { (void)c; return 1; }
static uint32_t w_DuplicateHandle(Cpu *c) { if (A(3)) wr32(A(3), A(1)); return 1; }
static uint32_t w_RaiseException(Cpu *c) { cpu_fault(c, "RaiseException(%08x)", A(0)); return 0; }

/* ---------- TLS / synchronizacja */
static uint32_t g_tls[64]; static int g_ntls;
static uint32_t w_TlsAlloc(Cpu *c) { (void)c; return g_ntls < 64 ? g_ntls++ : 0xffffffffu; }
static uint32_t w_TlsGetValue(Cpu *c) { g_lasterr = 0; return A(0) < 64 ? g_tls[A(0)] : 0; }
static uint32_t w_TlsSetValue(Cpu *c) { if (A(0) < 64) g_tls[A(0)] = A(1); return 1; }
static uint32_t w_InitializeCriticalSection(Cpu *c) { (void)c; return 0; }
static uint32_t w_DeleteCriticalSection(Cpu *c) { (void)c; return 0; }
static uint32_t w_EnterCriticalSection(Cpu *c) { (void)c; return 0; }
static uint32_t w_LeaveCriticalSection(Cpu *c) { (void)c; return 0; }
static uint32_t w_InterlockedIncrement(Cpu *c) { uint32_t v = rd32(A(0)) + 1; wr32(A(0), v); return v; }
static uint32_t w_InterlockedDecrement(Cpu *c) { uint32_t v = rd32(A(0)) - 1; wr32(A(0), v); return v; }

/* ---------- pamiec */
static uint32_t w_HeapCreate(Cpu *c) { (void)c; return 0x00500000; }
static uint32_t w_HeapDestroy(Cpu *c) { (void)c; return 1; }
static uint32_t w_HeapAlloc(Cpu *c) { return g_alloc(A(2)); }
static uint32_t w_HeapFree(Cpu *c) { g_free(A(2)); return 1; }
static uint32_t w_HeapReAlloc(Cpu *c) { if (A(1) & 0x10) return g_size(A(2)) >= A(3) ? A(2) : 0; return g_realloc(A(2), A(3)); }
static uint32_t w_HeapSize(Cpu *c) { return g_size(A(2)); }
static uint32_t w_VirtualAlloc(Cpu *c)
{
    uint32_t addr = A(0), size = A(1), type = A(2);
    if (addr) return addr & ~0xfffu;                       /* commit w zarezerwowanym */
    (void)type;
    uint32_t p = g_alloc(size + 0x10000);
    return (p + 0xffff) & ~0xffffu;
}
static uint32_t w_VirtualFree(Cpu *c) { (void)c; return 1; }
static uint32_t w_GlobalAlloc(Cpu *c) { return g_alloc(A(1) ? A(1) : 1); }
static uint32_t w_GlobalReAlloc(Cpu *c) { return g_realloc(A(0), A(1)); }
static uint32_t w_GlobalFree(Cpu *c) { g_free(A(0)); return 0; }
static uint32_t w_GlobalLock(Cpu *c) { return A(0); }
static uint32_t w_GlobalUnlock(Cpu *c) { (void)c; return 0; }
static uint32_t w_GlobalHandle(Cpu *c) { return A(0); }
static uint32_t w_GlobalFlags(Cpu *c) { (void)c; return 0; }
static uint32_t w_LocalAlloc(Cpu *c) { return g_alloc(A(1) ? A(1) : 1); }
static uint32_t w_LocalReAlloc(Cpu *c) { return g_realloc(A(0), A(1)); }
static uint32_t w_LocalFree(Cpu *c) { g_free(A(0)); return 0; }
static uint32_t g_atom = 0xc000;
static uint32_t w_GlobalAddAtomA(Cpu *c) { (void)c; return g_atom++; }
static uint32_t w_GlobalDeleteAtom(Cpu *c) { (void)c; return 0; }

/* ---------- napisy */
static uint32_t w_lstrlenA(Cpu *c) { return A(0) ? (uint32_t)strlen(gstr(A(0))) : 0; }
static uint32_t w_lstrcpyA(Cpu *c) { strcpy(gstr(A(0)), gstr(A(1))); return A(0); }
static uint32_t w_lstrcpynA(Cpu *c) { int n = (int)A(2); if (n > 0) { strncpy(gstr(A(0)), gstr(A(1)), n - 1); gstr(A(0))[n - 1] = 0; } return A(0); }
static uint32_t w_lstrcatA(Cpu *c) { strcat(gstr(A(0)), gstr(A(1))); return A(0); }
static uint32_t w_lstrcmpA(Cpu *c) { int r = strcmp(gstr(A(0)), gstr(A(1))); return (uint32_t)(r < 0 ? -1 : r > 0); }
static uint32_t w_lstrcmpiA(Cpu *c) { int r = strcasecmp(gstr(A(0)), gstr(A(1))); return (uint32_t)(r < 0 ? -1 : r > 0); }
static uint32_t w_MulDiv(Cpu *c) { if (!A(2)) return 0xffffffffu; return (uint32_t)(int32_t)(((int64_t)(int32_t)A(0) * (int32_t)A(1)) / (int32_t)A(2)); }

static uint32_t w_MultiByteToWideChar(Cpu *c)
{
    uint32_t src = A(2), dst = A(4); int n = (int)A(3), cap = (int)A(5);
    if (n < 0) n = (int)strlen(gstr(src)) + 1;
    if (!cap) return n;
    int i; for (i = 0; i < n && i < cap; i++) wr16(dst + i * 2, rd8(src + i));
    return i;
}
static uint32_t w_WideCharToMultiByte(Cpu *c)
{
    uint32_t src = A(2), dst = A(4); int n = (int)A(3), cap = (int)A(5);
    if (n < 0) { n = 0; while (rd16(src + n * 2)) n++; n++; }
    if (!cap) return n;
    int i; for (i = 0; i < n && i < cap; i++) { uint16_t w = rd16(src + i * 2); wr8(dst + i, w < 256 ? w : '?'); }
    return i;
}
static uint32_t w_GetStringTypeA(Cpu *c)
{
    uint32_t src = A(2), out = A(4); int n = (int)A(3);
    if (n < 0) n = (int)strlen(gstr(src));
    for (int i = 0; i < n; i++) {
        int ch = rd8(src + i), t = 0;
        if (isupper(ch)) t |= 1; if (islower(ch)) t |= 2; if (isdigit(ch)) t |= 4; if (isspace(ch)) t |= 8;
        if (ispunct(ch)) t |= 0x10; if (iscntrl(ch)) t |= 0x20; if (ch == ' ') t |= 0x40; if (isxdigit(ch)) t |= 0x80;
        if (isalpha(ch) || ch >= 0xc0) t |= 0x100;
        wr16(out + i * 2, t);
    }
    return 1;
}
static uint32_t w_GetStringTypeW(Cpu *c)
{
    uint32_t src = A(1), out = A(3); int n = (int)A(2);
    if (n < 0) { n = 0; while (rd16(src + n * 2)) n++; }
    for (int i = 0; i < n; i++) {
        int ch = rd16(src + i * 2), t = 0;
        if (ch < 128) { if (isupper(ch)) t |= 1; if (islower(ch)) t |= 2; if (isdigit(ch)) t |= 4; if (isspace(ch)) t |= 8;
            if (ispunct(ch)) t |= 0x10; if (iscntrl(ch)) t |= 0x20; if (ch == ' ') t |= 0x40; if (isxdigit(ch)) t |= 0x80; if (isalpha(ch)) t |= 0x100; }
        else t = 0x100;
        wr16(out + i * 2, t);
    }
    return 1;
}
static uint32_t w_LCMapStringA(Cpu *c)
{
    uint32_t fl = A(1), src = A(2), dst = A(4); int n = (int)A(3), cap = (int)A(5);
    if (n < 0) n = (int)strlen(gstr(src)) + 1;
    if (!cap) return n;
    for (int i = 0; i < n && i < cap; i++) { int ch = rd8(src + i); if (fl & 0x100) ch = tolower(ch); if (fl & 0x200) ch = toupper(ch); wr8(dst + i, ch); }
    return n;
}
static uint32_t w_LCMapStringW(Cpu *c)
{
    uint32_t fl = A(1), src = A(2), dst = A(4); int n = (int)A(3), cap = (int)A(5);
    if (n < 0) { n = 0; while (rd16(src + n * 2)) n++; n++; }
    if (!cap) return n;
    for (int i = 0; i < n && i < cap; i++) { int ch = rd16(src + i * 2); if (ch < 128) { if (fl & 0x100) ch = tolower(ch); if (fl & 0x200) ch = toupper(ch); } wr16(dst + i * 2, ch); }
    return n;
}
static uint32_t w_CompareStringA(Cpu *c)
{
    uint32_t a = A(2), b = A(4); int na = (int)A(3), nb = (int)A(5);
    if (na < 0) na = (int)strlen(gstr(a)); if (nb < 0) nb = (int)strlen(gstr(b));
    int n = na < nb ? na : nb, r = (A(1) & 1) ? strncasecmp(gstr(a), gstr(b), n) : strncmp(gstr(a), gstr(b), n);
    if (!r) r = na - nb;
    return r < 0 ? 1 : r > 0 ? 3 : 2;
}
static uint32_t w_CompareStringW(Cpu *c)
{
    uint32_t a = A(2), b = A(4); int na = (int)A(3), nb = (int)A(5);
    if (na < 0) { na = 0; while (rd16(a + na * 2)) na++; } if (nb < 0) { nb = 0; while (rd16(b + nb * 2)) nb++; }
    for (int i = 0; i < na && i < nb; i++) { int x = rd16(a + i * 2), y = rd16(b + i * 2); if (A(1) & 1) { x = tolower(x); y = tolower(y); } if (x != y) return x < y ? 1 : 3; }
    return na < nb ? 1 : na > nb ? 3 : 2;
}
static uint32_t w_GetLocaleInfoA(Cpu *c)
{
    const char *v = "1252";
    if ((A(1) & 0xff) == 0x0e) v = "."; else if ((A(1) & 0xff) == 0x0f) v = ",";
    int n = (int)strlen(v) + 1;
    if (A(3) && (int)A(3) >= n) strcpy(gstr(A(2)), v);
    return n;
}
static uint32_t w_GetLocaleInfoW(Cpu *c)
{
    const char *v = "1252"; int n = 5;
    if (A(3) >= 5) for (int i = 0; i < n; i++) wr16(A(2) + i * 2, i < 4 ? v[i] : 0);
    return n;
}

/* ---------- czas */
static uint32_t w_GetTimeZoneInformation(Cpu *c) { memset(gp(A(0)), 0, 172); return 0; }
static uint32_t w_FileTimeToLocalFileTime(Cpu *c) { wr32(A(1), rd32(A(0))); wr32(A(1) + 4, rd32(A(0) + 4)); return 1; }
static uint32_t w_FileTimeToSystemTime(Cpu *c)
{
    uint64_t ft = rd32(A(0)) | ((uint64_t)rd32(A(0) + 4) << 32);
    time_t t = (time_t)(ft / 10000000ull - 11644473600ull);
    struct tm *tm = gmtime(&t);
    uint32_t o = A(1);
    wr16(o, tm->tm_year + 1900); wr16(o + 2, tm->tm_mon + 1); wr16(o + 4, tm->tm_wday); wr16(o + 6, tm->tm_mday);
    wr16(o + 8, tm->tm_hour); wr16(o + 10, tm->tm_min); wr16(o + 12, tm->tm_sec); wr16(o + 14, 0);
    return 1;
}
static void unix_to_ft(time_t t, uint32_t o) { uint64_t ft = ((uint64_t)t + 11644473600ull) * 10000000ull; wr32(o, (uint32_t)ft); wr32(o + 4, (uint32_t)(ft >> 32)); }

/* ---------- pliki */
typedef struct { FILE *f; char path[512]; } HFile;

void path_fix_case(char *p, int skip)
{
    char *s = p + skip;
    for (;;) {
        char *slash = strchr(s, '/');
        if (slash) *slash = 0;
        struct stat st;
        if (stat(p, &st) != 0) {
            char dir[600]; int dl = (int)(s - p) - 1;
            if (dl <= 0) { strcpy(dir, "."); } else { memcpy(dir, p, dl); dir[dl] = 0; }
            DIR *d = opendir(dir);
            if (d) {
                struct dirent *e;
                while ((e = readdir(d))) if (!strcasecmp(e->d_name, s)) { memcpy(s, e->d_name, strlen(s)); break; }
                closedir(d);
            }
        }
        if (!slash) break;
        *slash = '/';
        s = slash + 1;
    }
}

static uint32_t w_CreateFileA(Cpu *c)
{
    char hp[600]; path_host(gstr(A(0)), hp, sizeof hp);
    uint32_t acc = A(1), disp = A(4);
    const char *mode = "rb";
    struct stat st; int exists = stat(hp, &st) == 0;
    if (acc & 0x40000000u) {
        if (disp == 2 /*CREATE_ALWAYS*/ || disp == 1 /*CREATE_NEW*/ || disp == 5) mode = "w+b";
        else if (disp == 4 /*OPEN_ALWAYS*/) mode = exists ? "r+b" : "w+b";
        else mode = "r+b";
    }
    FILE *f = fopen(hp, mode);
    lp_log("CreateFileA(%s, %s) -> %s\n", gstr(A(0)), mode, f ? "ok" : "BRAK");
    if (!f) { g_lasterr = 2; return 0xffffffffu; }
    HFile *h = calloc(1, sizeof *h); h->f = f; strncpy(h->path, hp, sizeof h->path - 1);
    return h_new(H_FILE, h);
}
static uint32_t w_CloseHandle(Cpu *c)
{
    HFile *h = h_get(A(0), H_FILE);
    if (h) { fclose(h->f); free(h); }
    h_del(A(0));
    return 1;
}
static uint32_t w_ReadFile(Cpu *c)
{
    HFile *h = h_get(A(0), H_FILE);
    if (!h) { if (A(3)) wr32(A(3), 0); return 0; }
    size_t n = fread(gp(A(1)), 1, A(2), h->f);
    if (A(3)) wr32(A(3), (uint32_t)n);
    return 1;
}
static uint32_t w_WriteFile(Cpu *c)
{
    if (A(0) >= 0x10 && A(0) < 0x14) { fwrite(gp(A(1)), 1, A(2), stderr); if (A(3)) wr32(A(3), A(2)); return 1; }
    HFile *h = h_get(A(0), H_FILE);
    if (!h) return 0;
    size_t n = fwrite(gp(A(1)), 1, A(2), h->f);
    if (A(3)) wr32(A(3), (uint32_t)n);
    return 1;
}
static uint32_t w_SetFilePointer(Cpu *c)
{
    HFile *h = h_get(A(0), H_FILE);
    if (!h) return 0xffffffffu;
    fseek(h->f, (long)(int32_t)A(1), A(3) == 0 ? SEEK_SET : A(3) == 1 ? SEEK_CUR : SEEK_END);
    if (A(2)) wr32(A(2), 0);
    return (uint32_t)ftell(h->f);
}
static uint32_t w_GetFileSize(Cpu *c)
{
    HFile *h = h_get(A(0), H_FILE);
    if (!h) return 0xffffffffu;
    long p = ftell(h->f); fseek(h->f, 0, SEEK_END); long n = ftell(h->f); fseek(h->f, p, SEEK_SET);
    if (A(1)) wr32(A(1), 0);
    return (uint32_t)n;
}
static uint32_t w_GetFileTime(Cpu *c)
{
    HFile *h = h_get(A(0), H_FILE); struct stat st;
    time_t t = (h && stat(h->path, &st) == 0) ? st.st_mtime : time(NULL);
    for (int i = 1; i <= 3; i++) if (A(i)) unix_to_ft(t, A(i));
    return 1;
}
static uint32_t w_FlushFileBuffers(Cpu *c) { HFile *h = h_get(A(0), H_FILE); if (h) fflush(h->f); return 1; }
static uint32_t w_SetEndOfFile(Cpu *c) { (void)c; return 1; }
static uint32_t w_LockFile(Cpu *c) { (void)c; return 1; }
static uint32_t w_UnlockFile(Cpu *c) { (void)c; return 1; }
static uint32_t w_DeleteFileA(Cpu *c) { char hp[600]; path_host(gstr(A(0)), hp, sizeof hp); return remove(hp) == 0; }
static uint32_t w_GetFullPathNameA(Cpu *c)
{
    const char *s = gstr(A(0)); char buf[300];
    if (s[0] && s[1] == ':') snprintf(buf, sizeof buf, "%s", s); else snprintf(buf, sizeof buf, "C:\\LOMAX\\%s", s);
    uint32_t n = (uint32_t)strlen(buf);
    if (A(1) > n) { strcpy(gstr(A(2)), buf); if (A(3)) { char *b = strrchr(gstr(A(2)), '\\'); wr32(A(3), b ? A(2) + (uint32_t)(b - gstr(A(2))) + 1 : A(2)); } return n; }
    return n + 1;
}
static uint32_t w_GetVolumeInformationA(Cpu *c)
{
    if (A(1) && A(2)) { strncpy(gstr(A(1)), "LOMAX", A(2)); }
    if (A(3)) wr32(A(3), 0x12345678);
    if (A(4)) wr32(A(4), 255);
    if (A(5)) wr32(A(5), 0);
    if (A(6) && A(7)) strncpy(gstr(A(6)), "CDFS", A(7));
    return 1;
}

/* FindFirstFile: jeden wynik (gra uzywa do sprawdzania istnienia) */
static uint32_t w_FindFirstFileA(Cpu *c)
{
    char hp[600]; path_host(gstr(A(0)), hp, sizeof hp);
    struct stat st;
    if (strchr(hp, '*') || stat(hp, &st) != 0) { lp_log("FindFirstFileA(%s) -> brak\n", gstr(A(0))); g_lasterr = 2; return 0xffffffffu; }
    uint32_t o = A(1);
    memset(gp(o), 0, 320);
    wr32(o, S_ISDIR(st.st_mode) ? 0x10 : 0x80);
    unix_to_ft(st.st_mtime, o + 4); unix_to_ft(st.st_mtime, o + 12); unix_to_ft(st.st_mtime, o + 20);
    wr32(o + 32, (uint32_t)st.st_size);
    const char *b = strrchr(hp, '/'); b = b ? b + 1 : hp;
    strncpy(gstr(o + 44), b, 259);
    return h_new(H_FIND, NULL);
}
static uint32_t w_FindClose(Cpu *c) { h_del(A(0)); return 1; }

/* ---------- ini / profile -> plik lomaxplus_port.ini */
#define MAXINI 256
static struct { char sec[64], key[64], val[256]; } g_ini[MAXINI];
static int g_nini;
static char g_inipath[600];

static void ini_save(void)
{
    FILE *f = fopen(g_inipath, "w"); if (!f) return;
    for (int i = 0; i < g_nini; i++) fprintf(f, "%s\t%s\t%s\n", g_ini[i].sec, g_ini[i].key, g_ini[i].val);
    fclose(f);
}
static void ini_load(void)
{
    snprintf(g_inipath, sizeof g_inipath, "%s/lomaxplus_port.ini", g_gamedir);
    FILE *f = fopen(g_inipath, "r"); if (!f) return;
    char line[512];
    while (g_nini < MAXINI && fgets(line, sizeof line, f)) {
        char *a = strtok(line, "\t\r\n"), *b = strtok(NULL, "\t\r\n"), *v = strtok(NULL, "\r\n");
        if (!a || !b) continue;
        snprintf(g_ini[g_nini].sec, 64, "%s", a); snprintf(g_ini[g_nini].key, 64, "%s", b); snprintf(g_ini[g_nini].val, 256, "%s", v ? v : "");
        g_nini++;
    }
    fclose(f);
}
const char *ini_get(const char *sec, const char *key)
{
    for (int i = 0; i < g_nini; i++) if (!strcasecmp(g_ini[i].sec, sec) && !strcasecmp(g_ini[i].key, key)) return g_ini[i].val;
    return NULL;
}
void ini_set(const char *sec, const char *key, const char *val)
{
    int i;
    for (i = 0; i < g_nini; i++) if (!strcasecmp(g_ini[i].sec, sec) && !strcasecmp(g_ini[i].key, key)) break;
    if (i == g_nini) { if (g_nini >= MAXINI) return; g_nini++; snprintf(g_ini[i].sec, 64, "%s", sec); snprintf(g_ini[i].key, 64, "%s", key); }
    snprintf(g_ini[i].val, 256, "%s", val);
    ini_save();
}
static uint32_t w_GetProfileStringA(Cpu *c)
{
    const char *def = A(2) ? gstr(A(2)) : "";
    if (A(4)) { strncpy(gstr(A(3)), def, A(4)); gstr(A(3))[A(4) - 1] = 0; }
    return (uint32_t)strlen(gstr(A(3)));
}
static uint32_t w_GetPrivateProfileIntA(Cpu *c)
{
    const char *v = ini_get(gstr(A(0)), gstr(A(1)));
    return v ? (uint32_t)atoi(v) : A(2);
}
static uint32_t w_WritePrivateProfileStringA(Cpu *c)
{
    if (A(0) && A(1)) ini_set(gstr(A(0)), gstr(A(1)), A(2) ? gstr(A(2)) : "");
    return 1;
}

/* ---------- zasoby PE */
extern uint32_t pe_resource_dir(void);
static uint32_t res_find_entry(uint32_t dir, uint32_t id)
{
    uint32_t root = pe_resource_dir();
    uint16_t nnamed = rd16(dir + 12), nid = rd16(dir + 14);
    uint32_t e = dir + 16;
    for (int i = 0; i < nnamed + nid; i++, e += 8) {
        uint32_t name = rd32(e), off = rd32(e + 4);
        int match;
        if (id < 0x10000) match = !(name & 0x80000000u) && name == id;
        else {
            if (!(name & 0x80000000u)) continue;
            uint32_t s = root + (name & 0x7fffffff); uint16_t len = rd16(s);
            const char *q = gstr(id); match = (int)strlen(q) == len;
            for (int k = 0; match && k < len; k++) if (toupper(rd16(s + 2 + k * 2)) != toupper((unsigned char)q[k])) match = 0;
        }
        if (match) return off;
    }
    return 0xffffffffu;
}
uint32_t res_find(uint32_t name, uint32_t type)
{
    uint32_t root = pe_resource_dir();
    if (!root) return 0;
    if (name >= 0x10000 && gstr(name)[0] == '#') name = (uint32_t)atoi(gstr(name) + 1);
    if (type >= 0x10000 && gstr(type)[0] == '#') type = (uint32_t)atoi(gstr(type) + 1);
    uint32_t o = res_find_entry(root, type);
    if (o == 0xffffffffu || !(o & 0x80000000u)) return 0;
    uint32_t d2 = root + (o & 0x7fffffff);
    o = res_find_entry(d2, name);
    if (o == 0xffffffffu || !(o & 0x80000000u)) return 0;
    uint32_t d3 = root + (o & 0x7fffffff);
    if (rd16(d3 + 12) + rd16(d3 + 14) == 0) return 0;
    o = rd32(d3 + 16 + 4);                 /* pierwszy jezyk */
    return root + (o & 0x7fffffff);        /* IMAGE_RESOURCE_DATA_ENTRY */
}
uint32_t res_data(uint32_t hrsrc) { return hrsrc ? g_image_base + rd32(hrsrc) : 0; }
uint32_t res_size(uint32_t hrsrc) { return hrsrc ? rd32(hrsrc + 4) : 0; }
static uint32_t w_FindResourceA(Cpu *c) { uint32_t r = res_find(A(1), A(2)); if (!r) lp_log("FindResourceA(%x,%x) brak\n", A(1), A(2)); return r; }
static uint32_t w_LoadResource(Cpu *c) { return res_data(A(1)); }
static uint32_t w_LockResource(Cpu *c) { return A(0); }
static uint32_t w_SizeofResource(Cpu *c) { return res_size(A(1)); }

static uint32_t w_RtlUnwind(Cpu *c) { cpu_fault(c, "RtlUnwind (wyjatek SEH)"); return 0; }

static const ApiDef k32[] = {
    STDCALL("KERNEL32.dll", GetModuleHandleA, 1), STDCALL("KERNEL32.dll", LoadLibraryA, 1),
    STDCALL("KERNEL32.dll", FreeLibrary, 1), STDCALL("KERNEL32.dll", GetProcAddress, 2),
    STDCALL("KERNEL32.dll", GetModuleFileNameA, 3), STDCALL("KERNEL32.dll", GetCommandLineA, 0),
    STDCALL("KERNEL32.dll", GetStartupInfoA, 1), STDCALL("KERNEL32.dll", GetVersion, 0),
    STDCALL("KERNEL32.dll", GetProcessVersion, 1), STDCALL("KERNEL32.dll", GetEnvironmentStrings, 0),
    STDCALL("KERNEL32.dll", GetEnvironmentStringsW, 0), STDCALL("KERNEL32.dll", FreeEnvironmentStringsA, 1),
    STDCALL("KERNEL32.dll", FreeEnvironmentStringsW, 1), STDCALL("KERNEL32.dll", SetEnvironmentVariableA, 2),
    STDCALL("KERNEL32.dll", GetStdHandle, 1), STDCALL("KERNEL32.dll", SetStdHandle, 2),
    STDCALL("KERNEL32.dll", GetFileType, 1), STDCALL("KERNEL32.dll", SetHandleCount, 1),
    STDCALL("KERNEL32.dll", GetACP, 0), STDCALL("KERNEL32.dll", GetOEMCP, 0), STDCALL("KERNEL32.dll", GetCPInfo, 2),
    STDCALL("KERNEL32.dll", ExitProcess, 1), STDCALL("KERNEL32.dll", TerminateProcess, 2),
    STDCALL("KERNEL32.dll", SetErrorMode, 1), STDCALL("KERNEL32.dll", SetUnhandledExceptionFilter, 1),
    STDCALL("KERNEL32.dll", UnhandledExceptionFilter, 1), STDCALL("KERNEL32.dll", IsBadReadPtr, 2),
    STDCALL("KERNEL32.dll", IsBadWritePtr, 2), STDCALL("KERNEL32.dll", IsBadCodePtr, 1),
    STDCALL("KERNEL32.dll", GetLastError, 0), STDCALL("KERNEL32.dll", SetLastError, 1),
    STDCALL("KERNEL32.dll", GetCurrentProcess, 0), STDCALL("KERNEL32.dll", GetCurrentThread, 0),
    STDCALL("KERNEL32.dll", GetCurrentThreadId, 0), STDCALL("KERNEL32.dll", DuplicateHandle, 7),
    STDCALL("KERNEL32.dll", RaiseException, 4), STDCALL("KERNEL32.dll", RtlUnwind, 4),
    STDCALL("KERNEL32.dll", TlsAlloc, 0), STDCALL("KERNEL32.dll", TlsGetValue, 1), STDCALL("KERNEL32.dll", TlsSetValue, 2),
    STDCALL("KERNEL32.dll", InitializeCriticalSection, 1), STDCALL("KERNEL32.dll", DeleteCriticalSection, 1),
    STDCALL("KERNEL32.dll", EnterCriticalSection, 1), STDCALL("KERNEL32.dll", LeaveCriticalSection, 1),
    STDCALL("KERNEL32.dll", InterlockedIncrement, 1), STDCALL("KERNEL32.dll", InterlockedDecrement, 1),
    STDCALL("KERNEL32.dll", HeapCreate, 3), STDCALL("KERNEL32.dll", HeapDestroy, 1), STDCALL("KERNEL32.dll", HeapAlloc, 3),
    STDCALL("KERNEL32.dll", HeapFree, 3), STDCALL("KERNEL32.dll", HeapReAlloc, 4), STDCALL("KERNEL32.dll", HeapSize, 3),
    STDCALL("KERNEL32.dll", VirtualAlloc, 4), STDCALL("KERNEL32.dll", VirtualFree, 3),
    STDCALL("KERNEL32.dll", GlobalAlloc, 2), STDCALL("KERNEL32.dll", GlobalReAlloc, 3), STDCALL("KERNEL32.dll", GlobalFree, 1),
    STDCALL("KERNEL32.dll", GlobalLock, 1), STDCALL("KERNEL32.dll", GlobalUnlock, 1), STDCALL("KERNEL32.dll", GlobalHandle, 1),
    STDCALL("KERNEL32.dll", GlobalFlags, 1), STDCALL("KERNEL32.dll", LocalAlloc, 2), STDCALL("KERNEL32.dll", LocalReAlloc, 3),
    STDCALL("KERNEL32.dll", LocalFree, 1), STDCALL("KERNEL32.dll", GlobalAddAtomA, 1), STDCALL("KERNEL32.dll", GlobalDeleteAtom, 1),
    STDCALL("KERNEL32.dll", lstrlenA, 1), STDCALL("KERNEL32.dll", lstrcpyA, 2), STDCALL("KERNEL32.dll", lstrcpynA, 3),
    STDCALL("KERNEL32.dll", lstrcatA, 2), STDCALL("KERNEL32.dll", lstrcmpA, 2), STDCALL("KERNEL32.dll", lstrcmpiA, 2),
    STDCALL("KERNEL32.dll", MulDiv, 3), STDCALL("KERNEL32.dll", MultiByteToWideChar, 6),
    STDCALL("KERNEL32.dll", WideCharToMultiByte, 8), STDCALL("KERNEL32.dll", GetStringTypeA, 5),
    STDCALL("KERNEL32.dll", GetStringTypeW, 4), STDCALL("KERNEL32.dll", LCMapStringA, 6), STDCALL("KERNEL32.dll", LCMapStringW, 6),
    STDCALL("KERNEL32.dll", CompareStringA, 6), STDCALL("KERNEL32.dll", CompareStringW, 6),
    STDCALL("KERNEL32.dll", GetLocaleInfoA, 4), STDCALL("KERNEL32.dll", GetLocaleInfoW, 4),
    STDCALL("KERNEL32.dll", GetTimeZoneInformation, 1), STDCALL("KERNEL32.dll", FileTimeToLocalFileTime, 2),
    STDCALL("KERNEL32.dll", FileTimeToSystemTime, 2),
    STDCALL("KERNEL32.dll", CreateFileA, 7), STDCALL("KERNEL32.dll", CloseHandle, 1), STDCALL("KERNEL32.dll", ReadFile, 5),
    STDCALL("KERNEL32.dll", WriteFile, 5), STDCALL("KERNEL32.dll", SetFilePointer, 4), STDCALL("KERNEL32.dll", GetFileSize, 2),
    STDCALL("KERNEL32.dll", GetFileTime, 4), STDCALL("KERNEL32.dll", FlushFileBuffers, 1), STDCALL("KERNEL32.dll", SetEndOfFile, 1),
    STDCALL("KERNEL32.dll", LockFile, 5), STDCALL("KERNEL32.dll", UnlockFile, 5), STDCALL("KERNEL32.dll", DeleteFileA, 1),
    STDCALL("KERNEL32.dll", GetFullPathNameA, 4), STDCALL("KERNEL32.dll", GetVolumeInformationA, 8),
    STDCALL("KERNEL32.dll", FindFirstFileA, 2), STDCALL("KERNEL32.dll", FindClose, 1),
    STDCALL("KERNEL32.dll", GetProfileStringA, 5), STDCALL("KERNEL32.dll", GetPrivateProfileIntA, 4),
    STDCALL("KERNEL32.dll", WritePrivateProfileStringA, 4),
    STDCALL("KERNEL32.dll", FindResourceA, 3), STDCALL("KERNEL32.dll", LoadResource, 2),
    STDCALL("KERNEL32.dll", LockResource, 1), STDCALL("KERNEL32.dll", SizeofResource, 2),
    { 0 }
};

void kernel32_init(void)
{
    api_register(k32);
    g_cmdline = s_str("C:\\LOMAX\\LOMAX.EXE");
    g_env = s_alloc(4);
    g_envw = s_alloc(4);
    g_modname = s_str("C:\\LOMAX\\LOMAX.EXE");
    ini_load();
}
