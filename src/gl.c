/* Lomax Plus: render OpenGL - Herbaciarz
 *
 * Obraz (po filtrze programowym) idzie jako tekstura na karte graficzna,
 * ktora go skaluje (najblizszy piksel albo wygladzanie dwuliniowe) i wyswietla
 * z synchronizacja pionowa (wglSwapIntervalEXT). Rysujemy w oknie potomnym
 * na calym obszarze okna gry, zeby nie mieszac formatu pikseli z DirectDraw.
 */
typedef unsigned long DWORD;
typedef void *HANDLE;
typedef void *HWND;
typedef void *HDC;
typedef int BOOL;
typedef struct { long left, top, right, bottom; } RECT;

void __cdecl lw_log(const char *fmt, ...);
typedef HANDLE (__stdcall *GetModuleHandleA_t)(const char *);
typedef void *(__stdcall *GetProcAddress_t)(HANDLE, const char *);
#define I_GetModuleHandleA (*(GetModuleHandleA_t *)0x5a878c)
#define I_GetProcAddress   (*(GetProcAddress_t *)0x5a8800)

#define FN(ret, name, args) static ret (__stdcall *p_##name) args
FN(HANDLE, LoadLibraryA, (const char *));
FN(unsigned short, RegisterClassA, (const void *));
FN(HWND, CreateWindowExA, (DWORD, const char *, const char *, DWORD, int, int, int, int, HWND, void *, void *, void *));
FN(long, DefWindowProcA, (HWND, unsigned, unsigned, long));
FN(BOOL, ShowWindow, (HWND, int));
FN(BOOL, MoveWindow, (HWND, int, int, int, int, BOOL));
FN(HDC, GetDC, (HWND));
FN(int, ChoosePixelFormat, (HDC, const void *));
FN(BOOL, SetPixelFormat, (HDC, int, const void *));
FN(BOOL, SwapBuffers, (HDC));
FN(void *, wglCreateContext, (HDC));
FN(BOOL, wglMakeCurrent, (HDC, void *));
FN(void *, wglGetProcAddress, (const char *));
FN(void, glViewport, (int, int, int, int));
FN(void, glClearColor, (float, float, float, float));
FN(void, glClear, (unsigned));
FN(void, glEnable, (unsigned));
FN(void, glDisable, (unsigned));
FN(void, glGenTextures, (int, unsigned *));
FN(void, glBindTexture, (unsigned, unsigned));
FN(void, glTexParameteri, (unsigned, unsigned, int));
FN(void, glTexImage2D, (unsigned, int, int, int, int, int, unsigned, unsigned, const void *));
FN(void, glTexSubImage2D, (unsigned, int, int, int, int, int, unsigned, unsigned, const void *));
FN(void, glPixelStorei, (unsigned, int));
FN(void, glBegin, (unsigned));
FN(void, glEnd, (void));
FN(void, glTexCoord2f, (float, float));
FN(void, glVertex2f, (float, float));
FN(void, glColor3f, (float, float, float));
FN(const char *, glGetString, (unsigned));
FN(void *, CreateDIBSection, (HDC, const void *, unsigned, void **, HANDLE, DWORD));
FN(HDC, CreateCompatibleDC, (HDC));
FN(void *, SelectObject, (HDC, void *));
FN(void *, CreateFontA, (int, int, int, int, int, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, const char *));
FN(BOOL, DeleteObject, (void *));
FN(int, SetBkMode, (HDC, int));
FN(DWORD, SetTextColor, (HDC, DWORD));
FN(DWORD, SetBkColor, (HDC, DWORD));
FN(BOOL, TextOutA, (HDC, int, int, const char *, int));
FN(BOOL, TextOutW, (HDC, int, int, const unsigned short *, int));
FN(BOOL, GdiFlush, (void));
static BOOL (__stdcall *p_SwapInterval)(int);
static unsigned (__stdcall *p_glCreateShader)(unsigned);
static void (__stdcall *p_glShaderSource)(unsigned, int, const char **, const int *);
static void (__stdcall *p_glCompileShader)(unsigned);
static void (__stdcall *p_glGetShaderiv)(unsigned, unsigned, int *);
static void (__stdcall *p_glGetShaderInfoLog)(unsigned, int, int *, char *);
static unsigned (__stdcall *p_glCreateProgram)(void);
static void (__stdcall *p_glAttachShader)(unsigned, unsigned);
static void (__stdcall *p_glLinkProgram)(unsigned);
static void (__stdcall *p_glGetProgramiv)(unsigned, unsigned, int *);
static void (__stdcall *p_glUseProgram)(unsigned);
static int (__stdcall *p_glGetUniformLocation)(unsigned, const char *);
static void (__stdcall *p_glUniform4f)(int, float, float, float, float);
static void (__stdcall *p_glUniform1i)(int, int);
static unsigned gl_prog; static int u_src, u_dst, u_tex;
#include "shaders.h"
static unsigned gl_compile(unsigned type, const char *src) {
    unsigned s = p_glCreateShader(type); int ok = 0;
    p_glShaderSource(s, 1, &src, 0); p_glCompileShader(s);
    p_glGetShaderiv(s, 0x8B81 /* COMPILE_STATUS */, &ok);
    if (!ok) { char log[400]; int n = 0; p_glGetShaderInfoLog(s, 399, &n, log); log[n > 0 ? n : 0] = 0; lw_log("OpenGL shader: %s", log); return 0; }
    return s;
}
static void gl_shaders(void) {
#define WG(n) p_##n = (void *)p_wglGetProcAddress(#n)
    WG(glCreateShader); WG(glShaderSource); WG(glCompileShader); WG(glGetShaderiv); WG(glGetShaderInfoLog);
    WG(glCreateProgram); WG(glAttachShader); WG(glLinkProgram); WG(glGetProgramiv); WG(glUseProgram);
    WG(glGetUniformLocation); WG(glUniform4f); WG(glUniform1i);
#undef WG
    if (!p_glCreateShader || !p_glUseProgram || !p_glUniform4f) { lw_log("OpenGL: brak shaderow (OpenGL < 2.0)"); return; }
    unsigned v = gl_compile(0x8B31, gl_vert_src), f = gl_compile(0x8B30, gl_frag_src);
    if (!v || !f) return;
    unsigned pr = p_glCreateProgram(); int ok = 0;
    p_glAttachShader(pr, v); p_glAttachShader(pr, f); p_glLinkProgram(pr);
    p_glGetProgramiv(pr, 0x8B82 /* LINK_STATUS */, &ok);
    if (!ok) { lw_log("OpenGL: blad linkowania shaderow"); return; }
    gl_prog = pr;
    u_src = p_glGetUniformLocation(pr, "SRC"); u_dst = p_glGetUniformLocation(pr, "DST"); u_tex = p_glGetUniformLocation(pr, "tex");
    lw_log("OpenGL: filtry na karcie graficznej gotowe");
}

static int gl_state;        /* 0 nie probowano, 1 dziala, -1 blad */
static HWND gl_wnd, gl_parent;
static HDC gl_dc_;
static void *gl_rc;
static unsigned gl_tex;
static int gl_cw, gl_ch;
#define TEX_W 2048
#define TEX_H 1024

static long __stdcall gl_wndproc(HWND h, unsigned m, unsigned w, long l) {
    if (m == 0x14) return 1;            /* WM_ERASEBKGND: nic */
    if (m == 0x0084) return -1;         /* WM_NCHITTEST: HTTRANSPARENT - mysz idzie do okna gry */
    return p_DefWindowProcA(h, m, w, l);
}

#define GP(dll, name) p_##name = (void *)I_GetProcAddress(dll, #name)
static int child_reg;
/* okno potomne na calym obszarze okna gry (dla OpenGL/Vulkan); mysz i klawiatura ida do okna gry */
HWND lw_child(HWND parent) {
    HANDLE u = I_GetModuleHandleA("USER32.dll");
    GP(u, RegisterClassA); GP(u, CreateWindowExA); GP(u, DefWindowProcA); GP(u, ShowWindow); GP(u, MoveWindow); GP(u, GetDC);
    struct { unsigned style; void *proc; int ce, we; void *inst, *icon, *cur, *bg; const char *menu, *cls; } wc =
        {0x20 /* CS_OWNDC */, (void *)gl_wndproc, 0, 0, 0, 0, 0, 0, 0, "LomaxGPU"};
    wc.inst = I_GetModuleHandleA(0);
    if (!child_reg) { p_RegisterClassA(&wc); child_reg = 1; }
    return p_CreateWindowExA(0x20 /* WS_EX_TRANSPARENT */, "LomaxGPU", "", 0x40000000 | 0x08000000 /* CHILD | DISABLED */,
                             0, 0, 16, 16, parent, 0, wc.inst, 0);
}
static int gl_init(HWND parent) {
    HANDLE k = I_GetModuleHandleA("KERNEL32.dll");
    GP(k, LoadLibraryA);
    HANDLE u = I_GetModuleHandleA("USER32.dll"), g = I_GetModuleHandleA("GDI32.dll");
    HANDLE o = p_LoadLibraryA ? p_LoadLibraryA("OPENGL32.dll") : 0;
    if (!u || !g || !o) { lw_log("OpenGL: brak opengl32.dll"); return 0; }
    GP(u, RegisterClassA); GP(u, CreateWindowExA); GP(u, DefWindowProcA); GP(u, ShowWindow); GP(u, MoveWindow); GP(u, GetDC);
    GP(g, ChoosePixelFormat); GP(g, SetPixelFormat); GP(g, SwapBuffers);
    GP(g, CreateDIBSection); GP(g, CreateCompatibleDC); GP(g, SelectObject); GP(g, CreateFontA); GP(g, DeleteObject);
    GP(g, SetBkMode); GP(g, SetTextColor); GP(g, SetBkColor); GP(g, TextOutA); GP(g, TextOutW); GP(g, GdiFlush);
    GP(o, wglCreateContext); GP(o, wglMakeCurrent); GP(o, wglGetProcAddress);
    GP(o, glViewport); GP(o, glClearColor); GP(o, glClear); GP(o, glEnable); GP(o, glDisable);
    GP(o, glGenTextures); GP(o, glBindTexture); GP(o, glTexParameteri); GP(o, glTexImage2D); GP(o, glTexSubImage2D);
    GP(o, glPixelStorei); GP(o, glBegin); GP(o, glEnd); GP(o, glTexCoord2f); GP(o, glVertex2f); GP(o, glColor3f); GP(o, glGetString);
    if (!p_CreateWindowExA || !p_wglCreateContext || !p_glTexSubImage2D || !p_SwapBuffers) { lw_log("OpenGL: brak funkcji"); return 0; }

    gl_wnd = lw_child(parent);
    if (!gl_wnd) { lw_log("OpenGL: nie udalo sie utworzyc okna"); return 0; }
    gl_parent = parent;
    gl_dc_ = p_GetDC(gl_wnd);
    unsigned char pfd[40];
    for (int i = 0; i < 40; i++) pfd[i] = 0;
    *(unsigned short *)pfd = 40; *(unsigned short *)(pfd + 2) = 1;
    *(DWORD *)(pfd + 4) = 4 | 0x20 | 1;          /* DRAW_TO_WINDOW | SUPPORT_OPENGL | DOUBLEBUFFER */
    pfd[8] = 0; pfd[9] = 32;                     /* RGBA, 32 bit */
    int pf = p_ChoosePixelFormat(gl_dc_, pfd);
    if (!pf || !p_SetPixelFormat(gl_dc_, pf, pfd)) { lw_log("OpenGL: format pikseli nieobslugiwany"); return 0; }
    gl_rc = p_wglCreateContext(gl_dc_);
    if (!gl_rc || !p_wglMakeCurrent(gl_dc_, gl_rc)) { lw_log("OpenGL: brak kontekstu"); return 0; }
    p_SwapInterval = (void *)p_wglGetProcAddress("wglSwapIntervalEXT");
    if (p_SwapInterval) p_SwapInterval(1);
    p_glGenTextures(1, &gl_tex);
    p_glBindTexture(0x0DE1, gl_tex);
    p_glTexImage2D(0x0DE1, 0, 0x8058 /* RGBA8 */, TEX_W, TEX_H, 0, 0x80E1 /* BGRA */, 0x1401, 0);
    p_glTexParameteri(0x0DE1, 0x2802, 0x812F);   /* CLAMP_TO_EDGE */
    p_glTexParameteri(0x0DE1, 0x2803, 0x812F);
    lw_log("OpenGL: %s / %s, VSync %s", p_glGetString(0x1F01), p_glGetString(0x1F02), p_SwapInterval ? "tak" : "brak");
    gl_shaders();
    return 1;
}

/* napisy (FPS, komunikaty) wpisywane w obraz przed wyslaniem na karte */
static HDC ov_dc; static unsigned *ov_bits; static void *ov_font; static int ov_fh;
const unsigned *lw_overlay(const unsigned *img, int iw, int ih, int dh, const char *t1, const unsigned short *t2, int *stride) {
    *stride = iw;
    if (!p_CreateDIBSection) { HANDLE g = I_GetModuleHandleA("GDI32.dll"); GP(g, CreateDIBSection); GP(g, CreateCompatibleDC); GP(g, SelectObject); GP(g, CreateFontA); GP(g, DeleteObject); GP(g, SetBkMode); GP(g, SetTextColor); GP(g, SetBkColor); GP(g, TextOutA); GP(g, TextOutW); GP(g, GdiFlush); }
    if ((!t1 && !t2) || !p_CreateDIBSection) return img;
    if (!ov_dc) {
        struct { DWORD size; long w, h; unsigned short planes, bits; DWORD comp, isz; long xp, yp; DWORD cu, ci; } bi =
            {40, TEX_W, -TEX_H, 1, 32, 0, 0, 0, 0, 0, 0};
        ov_dc = p_CreateCompatibleDC(0);
        void *bm = p_CreateDIBSection(ov_dc, &bi, 0, (void **)&ov_bits, 0, 0);
        if (!bm || !ov_bits) { ov_dc = 0; return img; }
        p_SelectObject(ov_dc, bm);
    }
    int fh = 15 * ih / (dh > 0 ? dh : 1); if (fh < 8) fh = 8;
    if (fh != ov_fh) {
        if (ov_font) p_DeleteObject(ov_font);
        ov_font = p_CreateFontA(-fh, 0, 0, 0, 700, 0, 0, 0, 0, 0, 0, 0, 0, "Arial");
        ov_fh = fh; p_SelectObject(ov_dc, ov_font);
    }
    for (int y = 0; y < ih; y++) { const unsigned *s = img + y * iw; unsigned *d = ov_bits + y * TEX_W; for (int x = 0; x < iw; x++) d[x] = s[x]; }
    p_SetBkMode(ov_dc, 2); p_SetBkColor(ov_dc, 0); p_SetTextColor(ov_dc, 0x0040ffff);
    int m = fh / 4 + 1;
    if (t1) { int n = 0; while (t1[n]) n++; p_TextOutA(ov_dc, m, m, t1, n); }
    if (t2) { int n = 0; while (t2[n]) n++; p_TextOutW(ov_dc, m, ih - fh - m - 2, t2, n); }
    p_GdiFlush();
    *stride = TEX_W;
    return ov_bits;
}

void gl_hide(void) {
    if (gl_state == 1 && gl_wnd) p_ShowWindow(gl_wnd, 0);
}
HDC gl_dc(void) { return gl_dc_; }

int gl_present(HWND parent, const unsigned *img, int iw, int ih, int dx, int dy, int dw, int dh, int cw, int ch, int smooth,
               const char *t1, const unsigned short *t2, int mode) {
    if (gl_state == 0) gl_state = gl_init(parent) ? 1 : -1;
    if (gl_state != 1 || parent != gl_parent || iw > TEX_W || ih > TEX_H) return 0;
    if (mode && !gl_prog) return -1;            /* brak shaderow - filtr na procesorze */
    if (cw != gl_cw || ch != gl_ch) { p_MoveWindow(gl_wnd, 0, 0, cw, ch, 0); gl_cw = cw; gl_ch = ch; }
    p_ShowWindow(gl_wnd, 8 /* SW_SHOWNA */);
    p_wglMakeCurrent(gl_dc_, gl_rc);
    p_glViewport(0, 0, cw, ch);
    p_glClearColor(0, 0, 0, 1);
    p_glClear(0x4000);
    p_glEnable(0x0DE1);
    p_glBindTexture(0x0DE1, gl_tex);
    int f = (smooth || gl_prog) ? 0x2601 /* LINEAR */ : 0x2600 /* NEAREST */;
    p_glTexParameteri(0x0DE1, 0x2801, f);
    p_glTexParameteri(0x0DE1, 0x2800, f);
    p_glPixelStorei(0x0CF5, 4);                  /* UNPACK_ALIGNMENT */
    int stride;
    const unsigned *src = lw_overlay(img, iw, ih, dh, t1, t2, &stride);
    p_glPixelStorei(0x0CF2, stride);             /* UNPACK_ROW_LENGTH */
    p_glTexSubImage2D(0x0DE1, 0, 0, 0, iw, ih, 0x80E1, 0x1401, src);
    p_glPixelStorei(0x0CF2, 0);
    if (gl_prog) {
        p_glUseProgram(gl_prog);
        p_glUniform4f(u_src, (float)iw, (float)ih, (float)TEX_W, (float)TEX_H);
        p_glUniform4f(u_dst, (float)dw, (float)dh, (float)mode, smooth ? 1.0f : 0.0f);
        p_glUniform1i(u_tex, 0);
    }
    float u = (float)iw / TEX_W, v = (float)ih / TEX_H;
    float x0 = 2.0f * dx / cw - 1, x1 = 2.0f * (dx + dw) / cw - 1;
    float y0 = 1 - 2.0f * dy / ch, y1 = 1 - 2.0f * (dy + dh) / ch;
    p_glColor3f(1, 1, 1);
    p_glBegin(7 /* QUADS */);
    p_glTexCoord2f(0, 0); p_glVertex2f(x0, y0);
    p_glTexCoord2f(u, 0); p_glVertex2f(x1, y0);
    p_glTexCoord2f(u, v); p_glVertex2f(x1, y1);
    p_glTexCoord2f(0, v); p_glVertex2f(x0, y1);
    p_glEnd();
    if (gl_prog) p_glUseProgram(0);
    p_SwapBuffers(gl_dc_);
    return 1;
}
