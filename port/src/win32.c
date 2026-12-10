/* Lomax Plus port - rdzen HLE: thunki, wywolania goscia, sterta, uchwyty, loader PE */
#include "win32.h"
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include <strings.h>

int g_verbose = 0;
int g_game_lp = 0;
char g_gamedir[512] = ".";

/* ------------------------------------------------ log */
static FILE *g_logf;
void lp_log(const char *fmt, ...)
{
    va_list ap;
    if (!g_logf) { char p[600]; snprintf(p, sizeof p, "%s/lomaxplus_port.log", g_gamedir); g_logf = fopen(p, "w"); if (!g_logf) g_logf = stderr; }
    va_start(ap, fmt); vfprintf(g_logf, fmt, ap); va_end(ap);
    fflush(g_logf);
    if (g_verbose && g_logf != stderr) { va_start(ap, fmt); vfprintf(stderr, fmt, ap); va_end(ap); }
}

#define RING 48
static const char *g_ring[RING]; static uint32_t g_ring_ret[RING]; static int g_ring_pos;
void lp_trace_api(const char *name)
{
    g_ring[g_ring_pos] = name; g_ring_ret[g_ring_pos] = rd32(cpu.r[ESP]); g_ring_pos = (g_ring_pos + 1) % RING;
}
void lp_backtrace(void)
{
    fprintf(stderr, " ostatnie API:\n");
    for (int i = 0; i < RING; i++) {
        int k = (g_ring_pos + i) % RING;
        if (g_ring[k]) fprintf(stderr, "   %s (ret %08x)\n", g_ring[k], g_ring_ret[k]);
    }
    /* lancuch ramek ebp */
    fprintf(stderr, " ramki:");
    uint32_t bp = cpu.r[EBP];
    for (int i = 0; i < 12 && bp > 0x100000 && bp < STACK_TOP; i++) { fprintf(stderr, " %08x", rd32(bp + 4)); bp = rd32(bp); }
    fprintf(stderr, "\n");
}

/* ------------------------------------------------ rejestr API i thunki */
#define MAX_API 2048
typedef struct { const char *dll, *name; ApiFn fn; int nargs; uint32_t thunk; } Api;
static Api g_api[MAX_API];
static int g_napi;
static const ApiDef *g_tables[64];
static int g_ntables;

void api_register(const ApiDef *t) { g_tables[g_ntables++] = t; }

static uint32_t thunk_make(const char *dll, const char *name, ApiFn fn, int nargs)
{
    if (g_napi >= MAX_API) { fprintf(stderr, "za duzo thunkow\n"); exit(2); }
    int i = g_napi++;
    g_api[i].dll = dll; g_api[i].name = name; g_api[i].fn = fn; g_api[i].nargs = nargs;
    uint32_t a = THUNK_BASE + i * 4;
    wr8(a, 0x0f); wr8(a + 1, 0x0b); wr16(a + 2, (uint16_t)i);
    g_api[i].thunk = a;
    return a;
}

uint32_t native_thunk(const char *name, ApiFn fn, int nargs) { return thunk_make("native", name, fn, nargs); }

uint32_t api_thunk(const char *dll, const char *name)
{
    for (int i = 0; i < g_napi; i++)
        if (!strcasecmp(g_api[i].name, name) && (!dll || !g_api[i].dll || !strcasecmp(g_api[i].dll, dll)))
            return g_api[i].thunk;
    for (int t = 0; t < g_ntables; t++)
        for (const ApiDef *d = g_tables[t]; d->name; d++)
            if (!strcmp(d->name, name))
                return thunk_make(d->dll, d->name, d->fn, d->nargs);
    /* brak implementacji: stub, ktory zglosi blad przy wywolaniu */
    char *nm = strdup(name);
    return thunk_make(dll ? strdup(dll) : "?", nm, NULL, 0);
}

int api_exists(const char *name)
{
    for (int t = 0; t < g_ntables; t++)
        for (const ApiDef *d = g_tables[t]; d->name; d++)
            if (!strcmp(d->name, name)) return 1;
    return 0;
}

void lp_native(Cpu *c, unsigned idx)
{
    if (idx >= (unsigned)g_napi) cpu_fault(c, "zly thunk %u", idx);
    Api *a = &g_api[idx];
    if (!a->fn) cpu_fault(c, "niezaimplementowane API: %s!%s", a->dll, a->name);
    lp_trace_api(a->name);
    if (g_verbose > 1) lp_log("API %s (ret %08x)\n", a->name, rd32(c->r[ESP]));
    uint32_t r = a->fn(c);
    if (c->eip != c->last_eip + 4) return;     /* funkcja sama zmienila przeplyw */
    c->r[EAX] = r;
    c->eip = pop32(c);
    if (a->nargs > 0) c->r[ESP] += 4 * a->nargs;
}

/* ------------------------------------------------ wywolanie kodu gry */
uint32_t guest_call(uint32_t fn, int nargs, ...)
{
    uint32_t args[16];
    va_list ap; va_start(ap, nargs);
    for (int i = 0; i < nargs; i++) args[i] = va_arg(ap, uint32_t);
    va_end(ap);
    Cpu save = cpu;                       /* zachowaj stan (wywolanie z wnetrza API) */
    uint32_t sp = cpu.r[ESP];
    for (int i = nargs - 1; i >= 0; i--) push32(&cpu, args[i]);
    push32(&cpu, SENTINEL);
    cpu.eip = fn;
    cpu_run(&cpu, SENTINEL);
    uint32_t r = cpu.r[EAX];
    /* przywroc wszystko poza licznikiem; esp jak przed */
    uint64_t ic = cpu.icount;
    uint32_t fsw = cpu.fsw; int ftop = cpu.ftop; uint16_t ftag = cpu.ftag, fcw = cpu.fcw;
    double st[8]; memcpy(st, cpu.st, sizeof st);
    cpu = save;
    cpu.icount = ic; cpu.r[ESP] = sp;
    /* stan FPU nalezy do watku - zostaw zmiany (callbacki zwykle go nie ruszaja) */
    cpu.fsw = fsw; cpu.ftop = ftop; cpu.ftag = ftag; cpu.fcw = fcw; memcpy(cpu.st, st, sizeof st);
    return r;
}

/* ------------------------------------------------ pamiec statyczna */
static uint32_t g_static = STATIC_BASE;
uint32_t s_alloc(uint32_t size)
{
    uint32_t a = (g_static + 15) & ~15u;
    g_static = a + size;
    if (g_static > STATIC_END) { fprintf(stderr, "brak pamieci statycznej\n"); exit(2); }
    memset(gp(a), 0, size);
    return a;
}
uint32_t s_str(const char *s) { uint32_t a = s_alloc(strlen(s) + 1); strcpy(gstr(a), s); return a; }

/* ------------------------------------------------ sterta goscia
 * klasy potegi dwojki 16B..1MB z listami wolnych; wieksze - lista first-fit.
 * naglowek 16 B: [rozmiar zadany][klasa][magic][pad] */
#define HMAGIC 0x4c504831u
static uint32_t g_brk = HEAP_BASE + 0x10000;
static uint32_t g_free_cls[32];
static uint32_t g_big_free;   /* lista: blok.next w [ptr] */

static int size_class(uint32_t n) { int k = 4; while ((1u << k) < n) k++; return k; }

static uint32_t brk_take(uint32_t n)
{
    uint32_t a = (g_brk + 15) & ~15u;
    if (a + n > HEAP_END - 0x100000) { fprintf(stderr, "sterta goscia pelna (%u)\n", n); lp_log("HEAP FULL\n"); exit(2); }
    g_brk = a + n;
    return a;
}

uint32_t heap_used(void) { return g_brk - HEAP_BASE; }
uint32_t g_alloc(uint32_t size)
{
    uint32_t need = size + 16, blk;
    int k = size_class(need);
    if (k <= 20) {
        if (g_free_cls[k]) { blk = g_free_cls[k]; g_free_cls[k] = rd32(blk + 16); }
        else blk = brk_take(1u << k);
    } else {
        uint32_t cap = (need + 0xffff) & ~0xffffu, prev = 0;
        blk = 0;
        for (uint32_t p = g_big_free; p; prev = p, p = rd32(p + 16))
            if (rd32(p + 4) - 100 >= cap) {   /* klasa>20 trzyma pojemnosc+100 */
                blk = p;
                if (prev) wr32(prev + 16, rd32(p + 16)); else g_big_free = rd32(p + 16);
                cap = rd32(p + 4) - 100;
                break;
            }
        if (!blk) blk = brk_take(cap);
        k = 100 + cap;
    }
    wr32(blk, size); wr32(blk + 4, (uint32_t)k); wr32(blk + 8, HMAGIC);
    memset(gp(blk + 16), 0, size);
    return blk + 16;
}

static int blk_ok(uint32_t p) { return p >= HEAP_BASE && p < g_brk && rd32(p - 8) == HMAGIC; }

void g_free(uint32_t p)
{
    if (!p) return;
    if (!blk_ok(p)) { lp_log("g_free: zly wskaznik %08x\n", p); return; }
    uint32_t b = p - 16; uint32_t k = rd32(b + 4);
    wr32(b + 8, 0);
    if (k <= 20) { wr32(b + 16, g_free_cls[k]); g_free_cls[k] = b; }
    else { wr32(b + 16, g_big_free); g_big_free = b; }
}

uint32_t g_size(uint32_t p) { return blk_ok(p) ? rd32(p - 16) : 0; }

uint32_t g_realloc(uint32_t p, uint32_t size)
{
    if (!p) return g_alloc(size);
    if (!blk_ok(p)) { lp_log("g_realloc: zly wskaznik %08x\n", p); return 0; }
    uint32_t k = rd32(p - 12);
    uint32_t cap = k <= 20 ? (1u << k) - 16 : k - 100 - 16;
    uint32_t old = rd32(p - 16);
    if (size <= cap) {
        if (size > old) memset(gp(p + old), 0, size - old);
        wr32(p - 16, size); return p;
    }
    uint32_t n = g_alloc(size);
    memcpy(gp(n), gp(p), old);
    g_free(p);
    return n;
}

/* ------------------------------------------------ uchwyty */
#define MAX_H 512
static struct { int type; void *p; } g_h[MAX_H];
uint32_t h_new(int type, void *p)
{
    for (int i = 8; i < MAX_H; i++) if (g_h[i].type == H_FREE) { g_h[i].type = type; g_h[i].p = p; return 0x1000 + i * 4; }
    fprintf(stderr, "brak uchwytow\n"); exit(2);
}
static int h_idx(uint32_t h) { if (h < 0x1000 || (h & 3)) return -1; int i = (h - 0x1000) / 4; return i < MAX_H ? i : -1; }
void *h_get(uint32_t h, int type) { int i = h_idx(h); return (i >= 0 && g_h[i].type == type) ? g_h[i].p : NULL; }
void h_del(uint32_t h) { int i = h_idx(h); if (i >= 0) { g_h[i].type = H_FREE; g_h[i].p = NULL; } }

/* ------------------------------------------------ sciezki */
void path_host(const char *w, char *out, int n)
{
    char tmp[512]; int j = 0;
    /* "C:\gra\x" lub ".\x" -> katalog gry. Bierzemy sciezke wzgledem katalogu gry. */
    const char *s = w;
    if (s[0] && s[1] == ':') s += 2;
    while (*s == '\\' || *s == '/') s++;
    if (!strncasecmp(s, "LOMAX\\", 6)) s += 6;            /* domyslny katalog instalacji */
    for (; *s && j < (int)sizeof tmp - 1; s++) tmp[j++] = *s == '\\' ? '/' : *s;
    tmp[j] = 0;
    extern int g_game_lp;
    if (g_game_lp && !strcasecmp(tmp, "GAME.TXT")) strcpy(tmp, "GAME_LP.TXT");
    snprintf(out, n, "%s/%s", g_gamedir, tmp);
    /* system plikow hosta moze rozrozniac wielkosc liter - dopasuj kazdy czlon */
    extern void path_fix_case(char *p, int skip);
    path_fix_case(out, (int)strlen(g_gamedir) + 1);
}

/* ------------------------------------------------ loader PE */
uint32_t g_image_base, g_entry;
static uint32_t g_res_base;

uint32_t pe_resource_dir(void) { return g_res_base; }

static int pe_load(uint8_t *b, long n)
{
    (void)n;
    uint32_t pe; memcpy(&pe, b + 0x3c, 4);
    uint16_t nsec, optsz; memcpy(&nsec, b + pe + 6, 2); memcpy(&optsz, b + pe + 20, 2);
    uint8_t *opt = b + pe + 24;
    uint32_t entry, base, hdrsz;
    memcpy(&entry, opt + 16, 4); memcpy(&base, opt + 28, 4); memcpy(&hdrsz, opt + 60, 4);
    g_image_base = base; g_entry = base + entry;
    memcpy(gp(base), b, hdrsz);
    uint8_t *sec = opt + optsz;
    for (int i = 0; i < nsec; i++, sec += 40) {
        uint32_t vsz, va, rsz, roff;
        memcpy(&vsz, sec + 8, 4); memcpy(&va, sec + 12, 4); memcpy(&rsz, sec + 16, 4); memcpy(&roff, sec + 20, 4);
        uint32_t cp = rsz < vsz || !vsz ? rsz : vsz;
        if (cp) memcpy(gp(base + va), b + roff, cp);
        lp_log("sekcja %.8s va=%08x vsz=%x\n", (char *)sec, base + va, vsz);
    }
    /* importy */
    uint32_t imp_rva; memcpy(&imp_rva, opt + 104, 4);
    uint32_t res_rva; memcpy(&res_rva, opt + 112, 4);
    g_res_base = res_rva ? base + res_rva : 0;
    int nimp = 0, nmiss = 0;
    for (uint32_t d = base + imp_rva; rd32(d + 12); d += 20) {
        const char *dll = gstr(base + rd32(d + 12));
        uint32_t oft = rd32(d) ? rd32(d) : rd32(d + 16), ft = rd32(d + 16);
        for (uint32_t i = 0;; i++) {
            uint32_t e = rd32(base + oft + i * 4);
            if (!e) break;
            char nm[64];
            if (e & 0x80000000u) snprintf(nm, sizeof nm, "%s#%u", dll, e & 0xffff);
            else snprintf(nm, sizeof nm, "%s", gstr(base + e + 2));
            extern int api_exists(const char *);
            if (!api_exists(nm)) { nmiss++; if (g_verbose) lp_log("  brak: %s!%s\n", dll, nm); }
            wr32(base + ft + i * 4, api_thunk(strdup(dll), strdup(nm)));
            nimp++;
        }
    }
    lp_log("importy: %d (bez implementacji: %d)\n", nimp, nmiss);
    free(b);
    return 1;
}

/* ------------------------------------------------ start */
extern void host_init(int argc, char **argv);
extern void host_shutdown(void);
extern const char *g_exe_name;

int lp_main(int argc, char **argv)
{
    g_mem = calloc(1, GMEM_ALLOC + 64);
    if (!g_mem) { fprintf(stderr, "brak pamieci\n"); return 1; }
    host_init(argc, argv);
    kernel32_init(); user32_init(); gdi32_init(); ddraw_init(); misc_init();

    uint8_t *img; long imgn;
    extern int plus_load_exe(uint8_t **out, long *n);
    if (!plus_load_exe(&img, &imgn)) { lp_log("brak LOMAX.EXE / LOMAX_PLUS.EXE w %s\n", g_gamedir); host_shutdown(); return 1; }
    if (!pe_load(img, imgn)) return 1;
    extern void port_plus_init(void); port_plus_init();
    extern int plus_game_txt(void); g_game_lp = plus_game_txt();

    /* TEB */
    memset(gp(TEB_ADDR), 0, 0x1000);
    wr32(TEB_ADDR + 0, 0xffffffffu);
    wr32(TEB_ADDR + 4, STACK_TOP);
    wr32(TEB_ADDR + 8, STACK_TOP - STACK_SIZE);
    wr32(TEB_ADDR + 0x18, TEB_ADDR);
    wr32(TEB_ADDR + 0x30, TEB_ADDR + 0x800);
    wr32(TEB_ADDR + 0x800 + 8, g_image_base);
    /* sentinel: nieosiagalny w normalnym kodzie; cpu_run zatrzymuje sie przed wykonaniem */
    wr8(SENTINEL, 0xf4);

    memset(&cpu, 0, sizeof cpu);
    cpu.r[ESP] = STACK_TOP - 16;
    cpu.fs_base = TEB_ADDR;
    cpu.eflags = F_IF;
    fpu_init(&cpu);
    lp_log("start @%08x\n", g_entry);
    guest_call(g_entry, 0);
    lp_log("program zakonczony, eax=%08x\n", cpu.r[EAX]);
    host_shutdown();
    return 0;
}
