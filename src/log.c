/* Lomax Plus: log diagnostyczny LOMAX_PLUS.LOG + zapis awarii - Herbaciarz */
typedef void *HANDLE;
typedef unsigned long DWORD;
typedef HANDLE (__stdcall *CreateFileA_t)(const char *, DWORD, DWORD, void *, DWORD, DWORD, HANDLE);
typedef int (__stdcall *WriteFile_t)(HANDLE, const void *, DWORD, DWORD *, void *);
typedef DWORD (__stdcall *SetFilePointer_t)(HANDLE, long, long *, DWORD);
typedef int (__stdcall *CloseHandle_t)(HANDLE);
typedef HANDLE (__stdcall *GetModuleHandleA_t)(const char *);
typedef void *(__stdcall *GetProcAddress_t)(HANDLE, const char *);
typedef void *(__stdcall *SetUEF_t)(void *);
typedef int (__stdcall *wvsprintfA_t)(char *, const char *, void *);
typedef DWORD (__stdcall *GetTickCount_t)(void);

#define I_CreateFileA    (*(CreateFileA_t *)0x5a8844)
#define I_WriteFile      (*(WriteFile_t *)0x5a8828)
#define I_SetFilePointer (*(SetFilePointer_t *)0x5a8834)
#define I_CloseHandle    (*(CloseHandle_t *)0x5a885c)
#define I_GetModuleHandleA (*(GetModuleHandleA_t *)0x5a878c)
#define I_GetProcAddress (*(GetProcAddress_t *)0x5a8800)
#define I_SetUEF         (*(SetUEF_t *)0x5a8740)

static wvsprintfA_t p_wvsprintf;
static GetTickCount_t p_tick;
static DWORD t0;
static void *prev_filter;

static void raw_write(const char *s, int n, int truncate) {
    HANDLE h = I_CreateFileA("LOMAX_PLUS.LOG", 0x40000000 /*GENERIC_WRITE*/, 1 | 2, 0,
                             truncate ? 2 /*CREATE_ALWAYS*/ : 4 /*OPEN_ALWAYS*/, 0x80, 0);
    if (h == (HANDLE)-1) return;
    I_SetFilePointer(h, 0, 0, 2 /*FILE_END*/);
    DWORD w; I_WriteFile(h, s, (DWORD)n, &w, 0);
    I_CloseHandle(h);
}

void __cdecl lw_log(const char *fmt, ...) {
    char buf[600];
    int n = 0;
    if (!p_wvsprintf) return;
    DWORD t = p_tick ? p_tick() - t0 : 0;
    void *args = (void *)((char *)&fmt + sizeof(fmt));
    unsigned u = t / 1000, ms = t % 1000;
    n = ((int (__cdecl *)(char *, const char *, ...))*(void **)0x5a89b4)(buf, "[%5u.%03u] ", u, ms);
    n += p_wvsprintf(buf + n, fmt, args);
    buf[n++] = '\r'; buf[n++] = '\n';
    raw_write(buf, n, 0);
}

typedef struct { DWORD code, flags; void *rec; void *addr; DWORD np; DWORD info[15]; } EXREC;
typedef struct { EXREC *er; unsigned char *ctx; } EXPTR;

static long __stdcall crash_filter(EXPTR *ep) {
    unsigned char *c = ep->ctx;
    DWORD *r = (DWORD *)c;
    /* CONTEXT x86: Edi 0x9c, Esi 0xa0, Ebx 0xa4, Edx 0xa8, Ecx 0xac, Eax 0xb0, Ebp 0xb4, Eip 0xb8, Esp 0xc4 */
    lw_log("!!! AWARIA: kod %08X pod adresem %08X", ep->er->code, (DWORD)ep->er->addr);
    if (ep->er->np >= 2)
        lw_log("    (dostep %s %08X)", ep->er->info[0] ? "zapis" : "odczyt", ep->er->info[1]);
    lw_log("    EAX=%08X EBX=%08X ECX=%08X EDX=%08X", r[0xb0/4], r[0xa4/4], r[0xac/4], r[0xa8/4]);
    lw_log("    ESI=%08X EDI=%08X EBP=%08X ESP=%08X EIP=%08X",
           r[0xa0/4], r[0x9c/4], r[0xb4/4], r[0xc4/4], r[0xb8/4]);
    DWORD *sp = (DWORD *)r[0xc4/4];
    for (int i = 0; i < 24; i += 4)
        lw_log("    stos+%02X: %08X %08X %08X %08X", i * 4, sp[i], sp[i+1], sp[i+2], sp[i+3]);
    if (prev_filter) return ((long (__stdcall *)(EXPTR *))prev_filter)(ep);
    return 0; /* EXCEPTION_CONTINUE_SEARCH */
}

void __cdecl lw_log_init(void) {
    HANDLE u32 = I_GetModuleHandleA("USER32.dll");
    HANDLE k32 = I_GetModuleHandleA("KERNEL32.dll");
    p_wvsprintf = (wvsprintfA_t)I_GetProcAddress(u32, "wvsprintfA");
    p_tick = (GetTickCount_t)I_GetProcAddress(k32, "GetTickCount");
    t0 = p_tick ? p_tick() : 0;
    raw_write("Lomax Plus v0.6.1 - log diagnostyczny\r\n", 39, 1);
    prev_filter = I_SetUEF((void *)crash_filter);
}

#define G_WIDE (*(int *)0x5be800)
void __cdecl lw_startup_info(void) {
    lw_log("Start: tryb %s, okno %dx%d, jezyk %d, glebia %d bpp, %s",
           G_WIDE == 1 ? "16:9 (424x240)" : G_WIDE == 2 ? "16:10 (384x240)" : "4:3 (320x240)",
           *(int *)0x461ce0, *(int *)0x461ce4, *(int *)0x464570, *(int *)0x461ce8,
           *(int *)0x461c64 ? "okno" : "pelny ekran");
    *(int *)0x461c68 = 1;   /* wlacz tez wbudowany log gry (log.txt) */
}
void __cdecl lw_display_info(const char *why, int ok) {
    lw_log("Ekran (%s): wynik %d, tryb %s, Direct3D %s, glebia %d bpp, okno %dx%d",
           why, ok, G_WIDE == 1 ? "16:9" : G_WIDE == 2 ? "16:10" : "4:3", *(int *)0x469a00 ? "TAK" : "nie",
           *(int *)0x461ce8, *(int *)0x461ce0, *(int *)0x461ce4);
}
