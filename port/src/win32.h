/* Lomax Plus port - wspolne definicje warstwy HLE Win32 */
#ifndef LP_WIN32_H
#define LP_WIN32_H
#include "cpu.h"
#include <stdio.h>

/* uklad pamieci goscia */
#define TEB_ADDR      0x00008000u
#define SENTINEL      0x0000f000u   /* adres powrotu z guest_call */
#define THUNK_BASE    0x00010000u   /* 4 bajty na thunk */
#define STATIC_BASE   0x00030000u   /* napisy, struktury statyczne */
#define STATIC_END    0x00100000u
#define STACK_TOP     0x003f0000u
#define STACK_SIZE    0x00200000u
#define HEAP_BASE     0x00800000u   /* obraz EXE z Lomax Plus konczy sie na 0x7dc000 */
#define HEAP_END      GMEM_ALLOC

typedef uint32_t (*ApiFn)(Cpu *c);
typedef struct { const char *dll, *name; ApiFn fn; int nargs; } ApiDef;   /* nargs<0: cdecl */

#define STDCALL(dll, name, n) { dll, #name, w_##name, n }
#define CDECL(dll, name)      { dll, #name, w_##name, -1 }

/* rejestracja tabel z poszczegolnych modulow */
void api_register(const ApiDef *t);
uint32_t api_thunk(const char *dll, const char *name);   /* thunk po nazwie (stub jesli brak) */
uint32_t native_thunk(const char *name, ApiFn fn, int nargs);  /* np. metody COM */

uint32_t guest_call(uint32_t fn, int nargs, ...);        /* wywolanie kodu gry z natywnego */

/* pamiec */
uint32_t g_alloc(uint32_t size);          /* sterta goscia, wyzerowana */
void     g_free(uint32_t p);
uint32_t g_size(uint32_t p);
uint32_t g_realloc(uint32_t p, uint32_t size);
uint32_t s_alloc(uint32_t size);          /* statyczna, nigdy nie zwalniana */
uint32_t s_str(const char *s);

static inline char *gstr(uint32_t a) { return (char *)gp(a); }

/* uchwyty */
enum { H_FREE, H_FILE, H_FIND, H_EVENT, H_HEAP, H_MISC };
uint32_t h_new(int type, void *p);
void    *h_get(uint32_t h, int type);
void     h_del(uint32_t h);

/* log */
extern int g_verbose;
void lp_log(const char *fmt, ...);
void lp_trace_api(const char *name);

/* sciezki: gra pracuje w katalogu g_gamedir */
extern char g_gamedir[512];
void path_host(const char *winpath, char *out, int outsz);

/* moduly */
void kernel32_init(void);
void user32_init(void);
void gdi32_init(void);
void ddraw_init(void);
void misc_init(void);
void sched_tick(void);

#endif
