/* Lomax Plus port - USER32 (HLE): okna, komunikaty, haki MFC, menu, klawiatura */
#include "win32.h"
#include "host.h"
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <stdarg.h>

#define A(i) arg(c, i)

/* ---------------------------------------------------------------- klasy */
typedef struct { char name[64]; uint32_t proc, style, icon, cursor, brush, menu, inst, extra; } WClass;
static WClass g_cls[32]; static int g_ncls;

static WClass *cls_find(uint32_t name)
{
    char buf[64];
    if (name < 0x10000) snprintf(buf, sizeof buf, "#%u", name); else snprintf(buf, sizeof buf, "%s", gstr(name));
    for (int i = 0; i < g_ncls; i++) if (!strcasecmp(g_cls[i].name, buf)) return &g_cls[i];
    return NULL;
}

/* ---------------------------------------------------------------- okna */
#define MAXWND 64
typedef struct {
    int used;
    uint32_t proc, style, exstyle, parent, id, inst, menu, userdata, dlgdata[3];
    int x, y, w, h;
    int visible, enabled;
    char text[128];
    char cls[64];
    struct { char name[32]; uint32_t val; } props[8];
} Wnd;
static Wnd g_wnd[MAXWND];
#define HWND_BASE 0x00a00000u
static uint32_t g_focus, g_active, g_capture;
uint32_t g_main_hwnd;

static Wnd *W(uint32_t h) { uint32_t i = (h - HWND_BASE) / 16; if (h < HWND_BASE || i >= MAXWND || !g_wnd[i].used) return NULL; return &g_wnd[i]; }
static uint32_t W_h(Wnd *w) { return HWND_BASE + (uint32_t)(w - g_wnd) * 16; }

/* haki */
static uint32_t g_hook_cbt, g_hook_msgf;

uint32_t wnd_send(uint32_t h, uint32_t msg, uint32_t wp, uint32_t lp)
{
    Wnd *w = W(h);
    if (!w || !w->proc) return 0;
    if (g_verbose > 1) lp_log("  msg %04x -> %08x (wp=%x lp=%x)\n", msg, h, wp, lp);
    return guest_call(w->proc, 4, h, msg, wp, lp);
}

/* ---------------------------------------------------------------- kolejka komunikatow */
typedef struct { uint32_t hwnd, msg, wp, lp; } QMsg;
#define QN 256
static QMsg g_q[QN]; static int g_qh, g_qt;
static int g_quit = 0, g_quit_code;

void msg_post(uint32_t h, uint32_t msg, uint32_t wp, uint32_t lp)
{
    int n = (g_qt + 1) % QN;
    if (n == g_qh) return;                 /* pelna */
    g_q[g_qt].hwnd = h; g_q[g_qt].msg = msg; g_q[g_qt].wp = wp; g_q[g_qt].lp = lp; g_qt = n;
}

/* timery okienne */
typedef struct { uint32_t hwnd, id, ms, proc, next; int used; } WTimer;
static WTimer g_wt[16];

static void timers_check(void)
{
    uint32_t now = host_ticks();
    for (int i = 0; i < 16; i++) if (g_wt[i].used && (int32_t)(now - g_wt[i].next) >= 0) {
        g_wt[i].next = now + g_wt[i].ms;
        /* nie dubluj WM_TIMER w kolejce */
        int dup = 0;
        for (int k = g_qh; k != g_qt; k = (k + 1) % QN) if (g_q[k].msg == 0x113 && g_q[k].wp == g_wt[i].id && g_q[k].hwnd == g_wt[i].hwnd) dup = 1;
        if (!dup) msg_post(g_wt[i].hwnd, 0x113, g_wt[i].id, g_wt[i].proc);
    }
}

static uint32_t next_timer_delay(void)
{
    uint32_t now = host_ticks(), best = 50;
    for (int i = 0; i < 16; i++) if (g_wt[i].used) { int32_t d = (int32_t)(g_wt[i].next - now); if (d < 0) d = 0; if ((uint32_t)d < best) best = d; }
    return best;
}

/* zdarzenia hosta -> komunikaty */
static void pump_host(void)
{
    HostEvent e;
    static int activated;
    if (!activated && g_main_hwnd) {
        activated = 1; g_active = g_focus = g_main_hwnd;
        msg_post(g_main_hwnd, 0x1c, 1, 0); msg_post(g_main_hwnd, 0x06, 1, 0); msg_post(g_main_hwnd, 0x07, 0, 0);
    }
    while (host_poll(&e)) {
        uint32_t h = g_focus ? g_focus : g_main_hwnd;
        switch (e.type) {
        case HE_KEYDOWN: msg_post(h, 0x100, e.vk, 1 | (e.scan << 16)); break;
        case HE_KEYUP: msg_post(h, 0x101, e.vk, 1 | (e.scan << 16) | 0xc0000000u); break;
        case HE_QUIT: msg_post(g_main_hwnd, 0x10, 0, 0); break;     /* WM_CLOSE */
        case HE_ACTIVATE: msg_post(g_main_hwnd, 0x1c, e.vk, 0); break; /* WM_ACTIVATEAPP */
        }
    }
    timers_check();
    sched_tick();
}

static int q_take(uint32_t out, uint32_t hfilter, uint32_t mn, uint32_t mx, int remove)
{
    for (int k = g_qh; k != g_qt; k = (k + 1) % QN) {
        QMsg *m = &g_q[k];
        if (hfilter && m->hwnd != hfilter) continue;
        if ((mn || mx) && (m->msg < mn || m->msg > mx)) continue;
        if (out) {
            wr32(out, m->hwnd); wr32(out + 4, m->msg); wr32(out + 8, m->wp); wr32(out + 12, m->lp);
            wr32(out + 16, host_ticks()); wr32(out + 20, 0); wr32(out + 24, 0);
        }
        if (remove) {
            /* usun element k, przesun reszte */
            int i = k;
            while ((i + 1) % QN != g_qt) { g_q[i] = g_q[(i + 1) % QN]; i = (i + 1) % QN; }
            g_qt = i;
        }
        return 1;
    }
    return 0;
}

static uint32_t w_PeekMessageA(Cpu *c)
{
    pump_host();
    if (g_quit) { if (A(0)) { wr32(A(0), 0); wr32(A(0) + 4, 0x12); wr32(A(0) + 8, g_quit_code); } if (A(4) & 1) g_quit = 2; return 1; }
    int r = q_take(A(0), A(1), A(2), A(3), A(4) & 1);
    if (!r) host_idle();
    return r;
}
static uint32_t w_GetMessageA(Cpu *c)
{
    for (;;) {
        pump_host();
        if (g_quit) { wr32(A(0), 0); wr32(A(0) + 4, 0x12); wr32(A(0) + 8, g_quit_code); return 0; }
        if (q_take(A(0), A(1), A(2), A(3), 1)) return 1;
        host_wait(next_timer_delay());
    }
}
static uint32_t w_WaitMessage(Cpu *c)
{
    (void)c;
    for (;;) { pump_host(); if (g_qh != g_qt || g_quit) return 1; host_wait(next_timer_delay()); }
}
static uint32_t w_TranslateMessage(Cpu *c)
{
    uint32_t m = A(0);
    if (rd32(m + 4) == 0x100) {
        uint32_t vk = rd32(m + 8), ch = 0;
        if (vk >= 'A' && vk <= 'Z') ch = vk + 32;
        else if ((vk >= '0' && vk <= '9') || vk == ' ' || vk == 13 || vk == 27 || vk == 8) ch = vk;
        if (ch) msg_post(rd32(m), 0x102, ch, rd32(m + 12));
    }
    return 0;
}
static uint32_t w_DispatchMessageA(Cpu *c)
{
    uint32_t m = A(0), h = rd32(m), msg = rd32(m + 4), wp = rd32(m + 8), lp = rd32(m + 12);
    if (msg == 0x113 && lp) return guest_call(lp, 4, h, msg, wp, host_ticks());
    return wnd_send(h, msg, wp, lp);
}
static uint32_t w_PostMessageA(Cpu *c) { msg_post(A(0), A(1), A(2), A(3)); return 1; }
static uint32_t w_SendMessageA(Cpu *c) { return wnd_send(A(0), A(1), A(2), A(3)); }
static uint32_t w_PostQuitMessage(Cpu *c) { g_quit = 1; g_quit_code = A(0); return 0; }
static uint32_t w_GetMessageTime(Cpu *c) { (void)c; return host_ticks(); }
static uint32_t w_GetMessagePos(Cpu *c) { (void)c; return 0; }
static uint32_t w_IsDialogMessageA(Cpu *c) { (void)c; return 0; }
static uint32_t w_RegisterWindowMessageA(Cpu *c) { (void)c; static uint32_t n = 0xc100; return n++; }
static uint32_t w_SetTimer(Cpu *c)
{
    for (int i = 0; i < 16; i++) if (g_wt[i].used && g_wt[i].hwnd == A(0) && g_wt[i].id == A(1)) g_wt[i].used = 0;
    for (int i = 0; i < 16; i++) if (!g_wt[i].used) {
        g_wt[i].used = 1; g_wt[i].hwnd = A(0); g_wt[i].id = A(1) ? A(1) : 100 + i; g_wt[i].ms = A(2) ? A(2) : 1; g_wt[i].proc = A(3);
        g_wt[i].next = host_ticks() + g_wt[i].ms;
        return g_wt[i].id;
    }
    return 0;
}
static uint32_t w_KillTimer(Cpu *c)
{
    for (int i = 0; i < 16; i++) if (g_wt[i].used && g_wt[i].hwnd == A(0) && g_wt[i].id == A(1)) g_wt[i].used = 0;
    return 1;
}

/* ---------------------------------------------------------------- klasy / tworzenie */
static uint32_t w_RegisterClassA(Cpu *c)
{
    uint32_t wc = A(0);
    if (g_ncls >= 32) return 0;
    WClass *k = &g_cls[g_ncls++];
    k->style = rd32(wc); k->proc = rd32(wc + 4); k->inst = rd32(wc + 16); k->icon = rd32(wc + 20);
    k->cursor = rd32(wc + 24); k->brush = rd32(wc + 28); k->menu = rd32(wc + 32);
    uint32_t nm = rd32(wc + 36);
    if (nm < 0x10000) snprintf(k->name, 64, "#%u", nm); else snprintf(k->name, 64, "%s", gstr(nm));
    lp_log("RegisterClassA(%s) proc=%08x\n", k->name, k->proc);
    return 0xc000 + g_ncls;
}
static uint32_t w_UnregisterClassA(Cpu *c) { (void)c; return 1; }
static uint32_t w_GetClassInfoA(Cpu *c)
{
    WClass *k = cls_find(A(1));
    if (!k) return 0;
    uint32_t o = A(2);
    memset(gp(o), 0, 40);
    wr32(o, k->style); wr32(o + 4, k->proc); wr32(o + 16, k->inst); wr32(o + 20, k->icon); wr32(o + 24, k->cursor);
    wr32(o + 28, k->brush); wr32(o + 32, k->menu); wr32(o + 36, A(1));
    return 1;
}
static uint32_t w_GetClassNameA(Cpu *c)
{
    Wnd *w = W(A(0)); if (!w || !A(2)) return 0;
    snprintf(gstr(A(1)), A(2), "%s", w->cls);
    return (uint32_t)strlen(gstr(A(1)));
}

static uint32_t create_window(uint32_t exstyle, uint32_t clsname, uint32_t title, uint32_t style,
                              int x, int y, int cw, int ch, uint32_t parent, uint32_t menu, uint32_t inst, uint32_t param)
{
    WClass *k = cls_find(clsname);
    char cn[64];
    if (clsname < 0x10000) snprintf(cn, sizeof cn, "#%u", clsname); else snprintf(cn, sizeof cn, "%s", gstr(clsname));
    if (!k) { lp_log("CreateWindowExA: brak klasy %s\n", cn); }
    int i; for (i = 0; i < MAXWND && g_wnd[i].used; i++);
    if (i == MAXWND) return 0;
    Wnd *w = &g_wnd[i];
    memset(w, 0, sizeof *w);
    w->used = 1; w->proc = k ? k->proc : 0; w->style = style; w->exstyle = exstyle; w->parent = parent;
    w->inst = inst; w->enabled = 1;
    if (style & 0x40000000u) w->id = menu; else w->menu = menu;
    if ((int)x == (int)0x80000000) x = 0;
    if ((int)y == (int)0x80000000) y = 0;
    if ((int)cw == (int)0x80000000) cw = 640;
    if ((int)ch == (int)0x80000000) ch = 480;
    w->x = x; w->y = y; w->w = cw; w->h = ch;
    snprintf(w->cls, sizeof w->cls, "%s", cn);
    if (title) snprintf(w->text, sizeof w->text, "%s", gstr(title));
    uint32_t h = W_h(w);
    if (!parent && !g_main_hwnd) g_main_hwnd = h;
    lp_log("CreateWindowExA(%s,'%s') -> %08x %dx%d style=%08x\n", cn, w->text, h, cw, ch, style);

    /* CREATESTRUCT */
    uint32_t cs = g_alloc(48);
    wr32(cs, param); wr32(cs + 4, inst); wr32(cs + 8, menu); wr32(cs + 12, parent);
    wr32(cs + 16, ch); wr32(cs + 20, cw); wr32(cs + 24, y); wr32(cs + 28, x);
    wr32(cs + 32, style); wr32(cs + 36, title); wr32(cs + 40, clsname); wr32(cs + 44, exstyle);
    if (g_hook_cbt) {
        uint32_t cbt = g_alloc(8); wr32(cbt, cs); wr32(cbt + 4, 0);
        guest_call(g_hook_cbt, 3, 3 /*HCBT_CREATEWND*/, h, cbt);
        g_free(cbt);
    }
    if (!wnd_send(h, 0x81 /*NCCREATE*/, 0, cs)) { lp_log(" NCCREATE odrzucone\n"); }
    if ((int32_t)wnd_send(h, 0x01 /*CREATE*/, 0, cs) == -1) { lp_log(" CREATE = -1\n"); g_free(cs); w->used = 0; return 0; }
    g_free(cs);
    wnd_send(h, 0x05 /*SIZE*/, 0, (w->h << 16) | (w->w & 0xffff));
    wnd_send(h, 0x03 /*MOVE*/, 0, (w->y << 16) | (w->x & 0xffff));
    if (style & 0x10000000u) { w->visible = 1; wnd_send(h, 0x18, 1, 0); }
    return h;
}
static uint32_t w_CreateWindowExA(Cpu *c)
{
    return create_window(A(0), A(1), A(2), A(3), (int)A(4), (int)A(5), (int)A(6), (int)A(7), A(8), A(9), A(10), A(11));
}
static uint32_t w_DestroyWindow(Cpu *c)
{
    Wnd *w = W(A(0)); if (!w) return 0;
    uint32_t h = A(0);
    wnd_send(h, 0x02 /*DESTROY*/, 0, 0);
    wnd_send(h, 0x82 /*NCDESTROY*/, 0, 0);
    w->used = 0;
    if (h == g_main_hwnd) g_main_hwnd = 0;
    return 1;
}
static uint32_t w_DefWindowProcA(Cpu *c)
{
    uint32_t msg = A(1);
    switch (msg) {
    case 0x81: return 1;        /* NCCREATE */
    case 0x10: return w_DestroyWindow(c) * 0;  /* CLOSE -> DestroyWindow; args: A(0)=hwnd */
    case 0x0f: return 0;        /* PAINT */
    case 0x14: return 1;        /* ERASEBKGND */
    case 0x84: return 1;        /* NCHITTEST -> client */
    case 0x20: return 0;        /* SETCURSOR */
    case 0x0c: { Wnd *w = W(A(0)); if (w && A(3)) snprintf(w->text, sizeof w->text, "%s", gstr(A(3))); return 1; }
    }
    return 0;
}
static uint32_t w_DefDlgProcA(Cpu *c) { return w_DefWindowProcA(c); }
static uint32_t w_CallWindowProcA(Cpu *c)
{
    if (!A(0)) return 0;
    if (A(0) == api_thunk("USER32.dll", "DefWindowProcA")) {}
    return guest_call(A(0), 4, A(1), A(2), A(3), A(4));
}
static uint32_t w_IsWindowUnicode(Cpu *c) { (void)c; return 0; }

static uint32_t w_SetWindowsHookExA(Cpu *c)
{
    int id = (int)A(0);
    if (id == 5) g_hook_cbt = A(1); else if (id == -1) g_hook_msgf = A(1);
    return 0x7700 + (id & 0xff);
}
static uint32_t w_UnhookWindowsHookEx(Cpu *c)
{
    if (A(0) == 0x7705) g_hook_cbt = 0; else if (A(0) == 0x77ff) g_hook_msgf = 0;
    return 1;
}
static uint32_t w_CallNextHookEx(Cpu *c) { (void)c; return 0; }

/* ---------------------------------------------------------------- wlasciwosci okien */
static uint32_t w_GetWindowLongA(Cpu *c)
{
    Wnd *w = W(A(0)); if (!w) return 0;
    switch ((int)A(1)) {
    case -4: return w->proc; case -6: return w->inst; case -8: return w->parent; case -12: return w->id;
    case -16: return w->style | (w->visible ? 0x10000000u : 0); case -20: return w->exstyle; case -21: return w->userdata;
    case 0: case 4: case 8: return w->dlgdata[A(1) / 4];
    }
    return 0;
}
static uint32_t w_SetWindowLongA(Cpu *c)
{
    Wnd *w = W(A(0)); if (!w) return 0;
    uint32_t old = 0, v = A(2);
    switch ((int)A(1)) {
    case -4: old = w->proc; w->proc = v; break;
    case -6: old = w->inst; w->inst = v; break;
    case -8: old = w->parent; w->parent = v; break;
    case -12: old = w->id; w->id = v; break;
    case -16: old = w->style; w->style = v; break;
    case -20: old = w->exstyle; w->exstyle = v; break;
    case -21: old = w->userdata; w->userdata = v; break;
    case 0: case 4: case 8: old = w->dlgdata[A(1) / 4]; w->dlgdata[A(1) / 4] = v; break;
    }
    return old;
}
static uint32_t w_SetPropA(Cpu *c)
{
    Wnd *w = W(A(0)); if (!w) return 0;
    char nm[32]; if (A(1) < 0x10000) snprintf(nm, 32, "#%u", A(1)); else snprintf(nm, 32, "%s", gstr(A(1)));
    for (int i = 0; i < 8; i++) if (!strcmp(w->props[i].name, nm)) { w->props[i].val = A(2); return 1; }
    for (int i = 0; i < 8; i++) if (!w->props[i].name[0]) { strcpy(w->props[i].name, nm); w->props[i].val = A(2); return 1; }
    return 0;
}
static uint32_t prop_get(uint32_t h, uint32_t name, int del)
{
    Wnd *w = W(h); if (!w) return 0;
    char nm[32]; if (name < 0x10000) snprintf(nm, 32, "#%u", name); else snprintf(nm, 32, "%s", gstr(name));
    for (int i = 0; i < 8; i++) if (!strcmp(w->props[i].name, nm)) { uint32_t v = w->props[i].val; if (del) w->props[i].name[0] = 0; return v; }
    return 0;
}
static uint32_t w_GetPropA(Cpu *c) { return prop_get(A(0), A(1), 0); }
static uint32_t w_RemovePropA(Cpu *c) { return prop_get(A(0), A(1), 1); }
static uint32_t w_IsWindow(Cpu *c) { return W(A(0)) != NULL; }
static uint32_t w_IsWindowVisible(Cpu *c) { Wnd *w = W(A(0)); return w && w->visible; }
static uint32_t w_IsWindowEnabled(Cpu *c) { Wnd *w = W(A(0)); return w && w->enabled; }
static uint32_t w_EnableWindow(Cpu *c) { Wnd *w = W(A(0)); if (w) { int o = !w->enabled; w->enabled = A(1) != 0; return o; } return 0; }
static uint32_t w_IsZoomed(Cpu *c) { (void)c; return 0; }
static uint32_t w_IsIconic(Cpu *c) { (void)c; return 0; }
static uint32_t w_GetParent(Cpu *c) { Wnd *w = W(A(0)); return w ? w->parent : 0; }
static uint32_t w_GetWindow(Cpu *c) { (void)c; return 0; }
static uint32_t w_GetTopWindow(Cpu *c) { (void)c; return 0; }
static uint32_t w_GetLastActivePopup(Cpu *c) { return A(0); }
static uint32_t w_GetDlgItem(Cpu *c)
{
    for (int i = 0; i < MAXWND; i++) if (g_wnd[i].used && g_wnd[i].parent == A(0) && g_wnd[i].id == A(1)) return W_h(&g_wnd[i]);
    return 0;
}
static uint32_t w_GetDlgCtrlID(Cpu *c) { Wnd *w = W(A(0)); return w ? w->id : 0; }
static uint32_t w_GetNextDlgTabItem(Cpu *c) { (void)c; return 0; }
static uint32_t w_SetWindowTextA(Cpu *c) { Wnd *w = W(A(0)); if (w) snprintf(w->text, sizeof w->text, "%s", A(1) ? gstr(A(1)) : ""); return 1; }
static uint32_t w_GetWindowTextA(Cpu *c) { Wnd *w = W(A(0)); if (!w || !A(2)) return 0; snprintf(gstr(A(1)), A(2), "%s", w->text); return (uint32_t)strlen(gstr(A(1))); }
static uint32_t w_GetWindowTextLengthA(Cpu *c) { Wnd *w = W(A(0)); return w ? (uint32_t)strlen(w->text) : 0; }

static uint32_t w_ShowWindow(Cpu *c)
{
    Wnd *w = W(A(0)); if (!w) return 0;
    int was = w->visible;
    w->visible = A(1) != 0;
    if (w->visible != was) wnd_send(A(0), 0x18, w->visible, 0);
    if (w->visible && !w->parent && g_active != A(0)) {
        g_active = A(0); if (!g_focus) g_focus = A(0);
        msg_post(A(0), 0x1c, 1, 0);          /* WM_ACTIVATEAPP */
        msg_post(A(0), 0x06, 1, 0);          /* WM_ACTIVATE */
        msg_post(A(0), 0x07, 0, 0);          /* WM_SETFOCUS */
    }
    return was;
}
static uint32_t w_UpdateWindow(Cpu *c) { wnd_send(A(0), 0x0f, 0, 0); return 1; }
static uint32_t w_SetWindowPos(Cpu *c)
{
    Wnd *w = W(A(0)); if (!w) return 0;
    uint32_t fl = A(6);
    int moved = 0, sized = 0;
    if (!(fl & 2)) { w->x = (int)A(2); w->y = (int)A(3); moved = 1; }
    if (!(fl & 1)) { w->w = (int)A(4); w->h = (int)A(5); sized = 1; }
    if (fl & 0x40) w->visible = 1;
    if (fl & 0x80) w->visible = 0;
    if (sized) wnd_send(A(0), 0x05, 0, (w->h << 16) | (w->w & 0xffff));
    if (moved) wnd_send(A(0), 0x03, 0, (w->y << 16) | (w->x & 0xffff));
    return 1;
}
static uint32_t w_GetWindowRect(Cpu *c)
{
    Wnd *w = W(A(0)); uint32_t r = A(1);
    if (!w) { wr32(r, 0); wr32(r + 4, 0); wr32(r + 8, 640); wr32(r + 12, 480); return 1; }
    wr32(r, w->x); wr32(r + 4, w->y); wr32(r + 8, w->x + w->w); wr32(r + 12, w->y + w->h);
    return 1;
}
static uint32_t w_GetClientRect(Cpu *c)
{
    Wnd *w = W(A(0)); uint32_t r = A(1);
    wr32(r, 0); wr32(r + 4, 0);
    wr32(r + 8, w ? w->w : 640); wr32(r + 12, w ? w->h : 480);
    return 1;
}
static uint32_t w_AdjustWindowRect(Cpu *c) { (void)c; return 1; }     /* bez ramek */
static uint32_t w_AdjustWindowRectEx(Cpu *c) { (void)c; return 1; }
static uint32_t w_ClientToScreen(Cpu *c) { Wnd *w = W(A(0)); if (w) { wr32(A(1), rd32(A(1)) + w->x); wr32(A(1) + 4, rd32(A(1) + 4) + w->y); } return 1; }
static uint32_t w_ScreenToClient(Cpu *c) { Wnd *w = W(A(0)); if (w) { wr32(A(1), rd32(A(1)) - w->x); wr32(A(1) + 4, rd32(A(1) + 4) - w->y); } return 1; }
static uint32_t w_MapWindowPoints(Cpu *c) { (void)c; return 0; }
static uint32_t w_WindowFromPoint(Cpu *c) { (void)c; return g_main_hwnd; }
static uint32_t w_SetFocus(Cpu *c) { uint32_t o = g_focus; g_focus = A(0); return o; }
static uint32_t w_GetFocus(Cpu *c) { (void)c; return g_focus; }
static uint32_t w_GetActiveWindow(Cpu *c) { (void)c; return g_active ? g_active : g_main_hwnd; }
static uint32_t w_SetActiveWindow(Cpu *c) { uint32_t o = g_active; g_active = A(0); return o; }
static uint32_t w_GetForegroundWindow(Cpu *c) { (void)c; return g_active ? g_active : g_main_hwnd; }
static uint32_t w_SetForegroundWindow(Cpu *c) { g_active = A(0); return 1; }
static uint32_t w_GetCapture(Cpu *c) { (void)c; return g_capture; }
static uint32_t w_InvalidateRect(Cpu *c) { (void)c; return 1; }
static uint32_t w_ValidateRect(Cpu *c) { (void)c; return 1; }
static uint32_t w_ExcludeUpdateRgn(Cpu *c) { (void)c; return 1; }
static uint32_t w_HideCaret(Cpu *c) { (void)c; return 1; }
static uint32_t w_ShowCaret(Cpu *c) { (void)c; return 1; }

/* ---------------------------------------------------------------- metryki, kursor, klawiatura */
static uint32_t w_GetSystemMetrics(Cpu *c)
{
    switch (A(0)) {
    case 0: return host_screen_w(); case 1: return host_screen_h();
    case 4: return 0; case 5: case 6: return 1; case 7: case 8: return 0; case 15: return 0;
    case 32: case 33: return 0; case 11: case 12: return 32; case 13: case 14: return 32;
    case 49: case 50: return 16;
    }
    return 0;
}
static uint32_t w_SystemParametersInfoA(Cpu *c)
{
    if (A(0) == 0x30 && A(2)) { wr32(A(2), 0); wr32(A(2) + 4, 0); wr32(A(2) + 8, host_screen_w()); wr32(A(2) + 12, host_screen_h()); }
    return 1;
}
static uint32_t w_GetCursorPos(Cpu *c) { wr32(A(0), 0); wr32(A(0) + 4, 0); return 1; }
static uint32_t w_SetCursor(Cpu *c) { (void)c; return 0; }
static uint32_t w_ShowCursor(Cpu *c) { static int n = 0; n += A(0) ? 1 : -1; return n; }
static uint32_t w_LoadCursorA(Cpu *c) { (void)c; return 0x6601; }
static uint32_t w_LoadIconA(Cpu *c) { (void)c; return 0x6602; }
static uint32_t w_DrawIcon(Cpu *c) { (void)c; return 1; }
static uint32_t w_GetKeyState(Cpu *c) { return host_key_down(A(0) & 0xff) ? 0xff80 : 0; }
static uint32_t w_GetAsyncKeyState(Cpu *c) { return host_key_down(A(0) & 0xff) ? 0x8000 : 0; }
static uint32_t w_GetSysColor(Cpu *c) { (void)c; return 0xc0c0c0; }
static uint32_t w_GetSysColorBrush(Cpu *c) { (void)c; return 0x6603; }
static uint32_t w_MessageBoxA(Cpu *c)
{
    lp_log("MessageBoxA('%s','%s', %x)\n", A(1) ? gstr(A(1)) : "", A(2) ? gstr(A(2)) : "", A(3));
    switch (A(3) & 0xf) { case 4: case 3: return 6; case 2: return 5; default: return 1; }
}
static uint32_t w_WinHelpA(Cpu *c) { (void)c; return 1; }
static uint32_t w_CharUpperA(Cpu *c)
{
    if (A(0) < 0x10000) return (uint32_t)toupper((int)A(0));
    for (char *s = gstr(A(0)); *s; s++) *s = (char)toupper((unsigned char)*s);
    return A(0);
}
static uint32_t w_CharNextA(Cpu *c) { return rd8(A(0)) ? A(0) + 1 : A(0); }
static uint32_t w_PtInRect(Cpu *c)
{
    int x = (int)A(1), y = (int)A(2); uint32_t r = A(0);
    return x >= (int)rd32(r) && x < (int)rd32(r + 8) && y >= (int)rd32(r + 4) && y < (int)rd32(r + 12);
}
static uint32_t w_IntersectRect(Cpu *c)
{
    uint32_t d = A(0), a = A(1), b = A(2);
    int l = (int)rd32(a) > (int)rd32(b) ? (int)rd32(a) : (int)rd32(b);
    int t = (int)rd32(a + 4) > (int)rd32(b + 4) ? (int)rd32(a + 4) : (int)rd32(b + 4);
    int r = (int)rd32(a + 8) < (int)rd32(b + 8) ? (int)rd32(a + 8) : (int)rd32(b + 8);
    int bo = (int)rd32(a + 12) < (int)rd32(b + 12) ? (int)rd32(a + 12) : (int)rd32(b + 12);
    if (l >= r || t >= bo) { wr32(d, 0); wr32(d + 4, 0); wr32(d + 8, 0); wr32(d + 12, 0); return 0; }
    wr32(d, l); wr32(d + 4, t); wr32(d + 8, r); wr32(d + 12, bo); return 1;
}
static uint32_t w_InflateRect(Cpu *c) { uint32_t r = A(0); wr32(r, rd32(r) - A(1)); wr32(r + 4, rd32(r + 4) - A(2)); wr32(r + 8, rd32(r + 8) + A(1)); wr32(r + 12, rd32(r + 12) + A(2)); return 1; }
static uint32_t w_OffsetRect(Cpu *c) { uint32_t r = A(0); wr32(r, rd32(r) + A(1)); wr32(r + 4, rd32(r + 4) + A(2)); wr32(r + 8, rd32(r + 8) + A(1)); wr32(r + 12, rd32(r + 12) + A(2)); return 1; }

/* wsprintfA: cdecl, format w stylu printf (podzbior) */
int g_fmt(char *out, int cap, const char *f, uint32_t ap, int wide);
static uint32_t w_wsprintfA(Cpu *c) { char buf[1100]; int n = g_fmt(buf, 1024, gstr(A(1)), c->r[ESP] + 12, 0); memcpy(gstr(A(0)), buf, n + 1); return n; }
static uint32_t w_wvsprintfA(Cpu *c) { char buf[1100]; int n = g_fmt(buf, 1024, gstr(A(1)), A(2), 0); memcpy(gstr(A(0)), buf, n + 1); return n; }
static uint32_t w_wvsprintfW(Cpu *c)
{
    char f[512]; int i; for (i = 0; i < 511 && rd16(A(1) + i * 2); i++) f[i] = (char)rd16(A(1) + i * 2); f[i] = 0;
    char buf[1100]; int n = g_fmt(buf, 1024, f, A(2), 1);
    for (i = 0; i <= n; i++) wr16(A(0) + i * 2, (uint8_t)buf[i]);
    /* znaki szerokie przekazane przez %s w trybie W zapisujemy w buforze jako 0x01 + indeks - uproszczenie: tylko ASCII/Latin1 */
    return n;
}

int g_fmt(char *out, int cap, const char *f, uint32_t ap, int wide)
{
    int n = 0;
    for (; *f && n < cap - 1; f++) {
        if (*f != '%') { out[n++] = *f; continue; }
        f++;
        char spec[16]; int sl = 0; spec[sl++] = '%';
        while (*f && strchr("-+ #0123456789.", *f) && sl < 12) spec[sl++] = *f++;
        int lng = 0;
        while (*f == 'l' || *f == 'h') { if (*f == 'l') lng = 1; f++; }
        char t = *f;
        if (!t) break;
        char tmp[300];
        if (t == 's' || t == 'S') {
            uint32_t p = rd32(ap); ap += 4;
            int w_ = (t == 'S') ^ (wide && !lng) ? 1 : (lng && wide);
            if (wide && t == 's') w_ = 1;
            char s[260]; int i = 0;
            if (!p) strcpy(s, "(null)");
            else if (w_) { for (; i < 259 && rd16(p + i * 2); i++) { uint16_t ch = rd16(p + i * 2); s[i] = ch < 256 ? (char)ch : '?'; } s[i] = 0; }
            else snprintf(s, sizeof s, "%s", gstr(p));
            spec[sl++] = 's'; spec[sl] = 0;
            snprintf(tmp, sizeof tmp, spec, s);
        } else if (t == 'c') {
            spec[sl++] = 'c'; spec[sl] = 0; snprintf(tmp, sizeof tmp, spec, (int)rd32(ap)); ap += 4;
        } else if (strchr("diuxXo", t)) {
            spec[sl++] = t; spec[sl] = 0;
            snprintf(tmp, sizeof tmp, spec, (t == 'd' || t == 'i') ? (int)rd32(ap) : (unsigned)rd32(ap)); ap += 4;
        } else if (t == '%') strcpy(tmp, "%");
        else { tmp[0] = t; tmp[1] = 0; }
        for (char *q = tmp; *q && n < cap - 1; q++) out[n++] = *q;
    }
    out[n] = 0;
    return n;
}

/* ---------------------------------------------------------------- menu (tylko dane) */
typedef struct MenuItem { uint32_t id, flags, sub; char text[64]; } MenuItem;
typedef struct { int used, n; MenuItem it[40]; } Menu;
#define MAXMENU 64
static Menu g_menu[MAXMENU];
#define HMENU_BASE 0x00b00000u
static Menu *M(uint32_t h) { uint32_t i = (h - HMENU_BASE) / 16; if (h < HMENU_BASE || i >= MAXMENU || !g_menu[i].used) return NULL; return &g_menu[i]; }
static uint32_t menu_new(void) { for (int i = 0; i < MAXMENU; i++) if (!g_menu[i].used) { memset(&g_menu[i], 0, sizeof g_menu[i]); g_menu[i].used = 1; return HMENU_BASE + i * 16; } return 0; }

static uint32_t menu_parse(uint32_t *pp)
{
    uint32_t h = menu_new(); Menu *m = M(h);
    for (;;) {
        uint32_t p = *pp;
        uint16_t fl = rd16(p); p += 2;
        uint16_t id = 0;
        if (!(fl & 0x10)) { id = rd16(p); p += 2; }
        MenuItem it = { id, fl, 0, "" };
        int i = 0; while (rd16(p)) { if (i < 63) it.text[i++] = (char)rd16(p); p += 2; } p += 2; it.text[i] = 0;
        *pp = p;
        if (fl & 0x10) it.sub = menu_parse(pp);
        if (m && m->n < 40) m->it[m->n++] = it;
        if (fl & 0x80) break;
    }
    return h;
}
extern uint32_t res_find(uint32_t, uint32_t), res_data(uint32_t);
static uint32_t w_LoadMenuA(Cpu *c)
{
    uint32_t r = res_find(A(1), 4);
    if (!r) return menu_new();
    uint32_t p = res_data(r) + 4;
    return menu_parse(&p);
}
static MenuItem *menu_item(uint32_t hm, uint32_t id, uint32_t byPos)
{
    Menu *m = M(hm); if (!m) return NULL;
    if (byPos & 0x400) return id < (uint32_t)m->n ? &m->it[id] : NULL;
    for (int i = 0; i < m->n; i++) {
        if (m->it[i].id == id && !m->it[i].sub) return &m->it[i];
        if (m->it[i].sub) { MenuItem *r = menu_item(m->it[i].sub, id, 0); if (r) return r; }
    }
    return NULL;
}
static uint32_t w_GetSubMenu(Cpu *c) { Menu *m = M(A(0)); return (m && A(1) < (uint32_t)m->n) ? m->it[A(1)].sub : 0; }
static uint32_t w_GetMenuItemCount(Cpu *c) { Menu *m = M(A(0)); return m ? (uint32_t)m->n : 0xffffffffu; }
static uint32_t w_GetMenuItemID(Cpu *c) { Menu *m = M(A(0)); if (!m || A(1) >= (uint32_t)m->n) return 0xffffffffu; return m->it[A(1)].sub ? 0xffffffffu : m->it[A(1)].id; }
static uint32_t w_GetMenuState(Cpu *c) { MenuItem *it = menu_item(A(0), A(1), A(2)); return it ? (it->flags & 0x0b) : 0xffffffffu; }
static uint32_t w_CheckMenuItem(Cpu *c) { MenuItem *it = menu_item(A(0), A(1), A(2)); if (!it) return 0xffffffffu; uint32_t o = it->flags & 8; it->flags = (it->flags & ~8u) | (A(2) & 8); return o; }
static uint32_t w_EnableMenuItem(Cpu *c) { MenuItem *it = menu_item(A(0), A(1), A(2)); if (!it) return 0xffffffffu; uint32_t o = it->flags & 3; it->flags = (it->flags & ~3u) | (A(2) & 3); return o; }
static uint32_t w_CheckMenuRadioItem(Cpu *c) { (void)c; return 1; }
static uint32_t w_ModifyMenuA(Cpu *c) { MenuItem *it = menu_item(A(0), A(1), A(2)); if (it && !(A(2) & 0x10) && A(4) >= 0x10000) snprintf(it->text, 64, "%s", gstr(A(4))); return 1; }
static uint32_t w_SetMenuItemInfoW(Cpu *c) { (void)c; return 1; }
static uint32_t w_SetMenuItemBitmaps(Cpu *c) { (void)c; return 1; }
static uint32_t w_GetMenuCheckMarkDimensions(Cpu *c) { (void)c; return 0x000d000d; }
static uint32_t w_GetMenu(Cpu *c) { Wnd *w = W(A(0)); return w ? w->menu : 0; }
static uint32_t w_SetMenu(Cpu *c) { Wnd *w = W(A(0)); if (w) w->menu = A(1); return 1; }
static uint32_t w_DestroyMenu(Cpu *c) { Menu *m = M(A(0)); if (m) m->used = 0; return 1; }
static uint32_t w_DrawMenuBar(Cpu *c) { (void)c; return 1; }
static uint32_t w_LoadBitmapA(Cpu *c) { (void)c; return 0x6604; }
static uint32_t w_LoadStringA(Cpu *c)
{
    uint32_t id = A(1), buf = A(2), cap = A(3);
    uint32_t r = res_find((id >> 4) + 1, 6);
    if (!r || !cap) { if (cap) wr8(buf, 0); return 0; }
    uint32_t p = res_data(r);
    for (uint32_t i = 0; i < (id & 15); i++) p += 2 + rd16(p) * 2;
    uint32_t n = rd16(p), i;
    for (i = 0; i < n && i < cap - 1; i++) wr8(buf + i, (uint8_t)rd16(p + 2 + i * 2));
    wr8(buf + i, 0);
    return i;
}

/* ---------------------------------------------------------------- dialogi: nieobslugiwane w porcie */
static uint32_t w_CreateDialogIndirectParamA(Cpu *c) { lp_log("CreateDialogIndirectParamA - pomijam\n"); (void)c; return 0; }
static uint32_t w_EndDialog(Cpu *c) { (void)c; return 1; }
static uint32_t w_SendDlgItemMessageA(Cpu *c) { (void)c; return 0; }
static uint32_t w_MapDialogRect(Cpu *c) { (void)c; return 1; }
static uint32_t w_MonitorFromWindow(Cpu *c) { (void)c; return 0x6605; }
static uint32_t w_GetMonitorInfoA(Cpu *c)
{
    uint32_t o = A(1);
    wr32(o + 4, 0); wr32(o + 8, 0); wr32(o + 12, host_screen_w()); wr32(o + 16, host_screen_h());
    wr32(o + 20, 0); wr32(o + 24, 0); wr32(o + 28, host_screen_w()); wr32(o + 32, host_screen_h()); wr32(o + 36, 1);
    return 1;
}

/* ---------------------------------------------------------------- DC okien - w gdi32.c */
uint32_t gdi_window_dc(uint32_t hwnd);
static uint32_t w_GetDC(Cpu *c) { return gdi_window_dc(A(0)); }
static uint32_t w_GetWindowDC(Cpu *c) { return gdi_window_dc(A(0)); }
static uint32_t w_ReleaseDC(Cpu *c) { (void)c; return 1; }
static uint32_t w_BeginPaint(Cpu *c)
{
    uint32_t ps = A(1); Wnd *w = W(A(0));
    memset(gp(ps), 0, 64);
    uint32_t dc = gdi_window_dc(A(0));
    wr32(ps, dc); wr32(ps + 16, w ? w->w : 640); wr32(ps + 20, w ? w->h : 480);
    return dc;
}
static uint32_t w_EndPaint(Cpu *c) { (void)c; return 1; }
static uint32_t w_FillRect(Cpu *c) { (void)c; return 1; }
static uint32_t w_DrawTextA(Cpu *c) { (void)c; return 16; }
static uint32_t w_DrawFocusRect(Cpu *c) { (void)c; return 1; }
static uint32_t w_GrayStringA(Cpu *c) { (void)c; return 1; }
static uint32_t w_TabbedTextOutA(Cpu *c) { (void)c; return 0; }

#define U(n, k) STDCALL("USER32.dll", n, k)
static const ApiDef u32[] = {
    U(PeekMessageA, 5), U(GetMessageA, 4), U(WaitMessage, 0), U(TranslateMessage, 1), U(DispatchMessageA, 1),
    U(PostMessageA, 4), U(SendMessageA, 4), U(PostQuitMessage, 1), U(GetMessageTime, 0), U(GetMessagePos, 0),
    U(IsDialogMessageA, 2), U(RegisterWindowMessageA, 1), U(SetTimer, 4), U(KillTimer, 2),
    U(RegisterClassA, 1), U(UnregisterClassA, 2), U(GetClassInfoA, 3), U(GetClassNameA, 3),
    U(CreateWindowExA, 12), U(DestroyWindow, 1), U(DefWindowProcA, 4), U(DefDlgProcA, 4), U(CallWindowProcA, 5),
    U(IsWindowUnicode, 1), U(SetWindowsHookExA, 4), U(UnhookWindowsHookEx, 1), U(CallNextHookEx, 4),
    U(GetWindowLongA, 2), U(SetWindowLongA, 3), U(SetPropA, 3), U(GetPropA, 2), U(RemovePropA, 2),
    U(IsWindow, 1), U(IsWindowVisible, 1), U(IsWindowEnabled, 1), U(EnableWindow, 2), U(IsZoomed, 1), U(IsIconic, 1),
    U(GetParent, 1), U(GetWindow, 2), U(GetTopWindow, 1), U(GetLastActivePopup, 1), U(GetDlgItem, 2), U(GetDlgCtrlID, 1),
    U(GetNextDlgTabItem, 3), U(SetWindowTextA, 2), U(GetWindowTextA, 3), U(GetWindowTextLengthA, 1),
    U(ShowWindow, 2), U(UpdateWindow, 1), U(SetWindowPos, 7), U(GetWindowRect, 2), U(GetClientRect, 2),
    U(AdjustWindowRect, 3), U(AdjustWindowRectEx, 4), U(ClientToScreen, 2), U(ScreenToClient, 2), U(MapWindowPoints, 4),
    U(WindowFromPoint, 2), U(SetFocus, 1), U(GetFocus, 0), U(GetActiveWindow, 0), U(SetActiveWindow, 1),
    U(GetForegroundWindow, 0), U(SetForegroundWindow, 1), U(GetCapture, 0), U(InvalidateRect, 3), U(ValidateRect, 2),
    U(ExcludeUpdateRgn, 2), U(HideCaret, 1), U(ShowCaret, 1),
    U(GetSystemMetrics, 1), U(SystemParametersInfoA, 4), U(GetCursorPos, 1), U(SetCursor, 1), U(ShowCursor, 1),
    U(LoadCursorA, 2), U(LoadIconA, 2), U(DrawIcon, 4), U(GetKeyState, 1), U(GetAsyncKeyState, 1),
    U(GetSysColor, 1), U(GetSysColorBrush, 1), U(MessageBoxA, 4), U(WinHelpA, 4), U(CharUpperA, 1), U(CharNextA, 1),
    U(PtInRect, 3), U(IntersectRect, 3), U(InflateRect, 3), U(OffsetRect, 3),
    CDECL("USER32.dll", wsprintfA), U(wvsprintfA, 3), U(wvsprintfW, 3),
    U(LoadMenuA, 2), U(GetSubMenu, 2), U(GetMenuItemCount, 1), U(GetMenuItemID, 2), U(GetMenuState, 3),
    U(CheckMenuItem, 3), U(EnableMenuItem, 3), U(CheckMenuRadioItem, 5), U(ModifyMenuA, 5), U(SetMenuItemInfoW, 4),
    U(SetMenuItemBitmaps, 5), U(GetMenuCheckMarkDimensions, 0), U(GetMenu, 1), U(SetMenu, 2), U(DestroyMenu, 1),
    U(DrawMenuBar, 1), U(LoadBitmapA, 2), U(LoadStringA, 4),
    U(CreateDialogIndirectParamA, 5), U(EndDialog, 2), U(SendDlgItemMessageA, 5), U(MapDialogRect, 2),
    U(MonitorFromWindow, 2), U(GetMonitorInfoA, 2),
    U(GetDC, 1), U(GetWindowDC, 1), U(ReleaseDC, 2), U(BeginPaint, 2), U(EndPaint, 2), U(FillRect, 3),
    U(DrawTextA, 5), U(DrawFocusRect, 2), U(GrayStringA, 9), U(TabbedTextOutA, 8),
    { 0 }
};

void user32_init(void) { api_register(u32); }
