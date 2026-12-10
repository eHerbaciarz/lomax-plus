/* Lomax Plus port - interpreter i386 (tryb plaski 32-bit) + x87.
 * Pamiec goscia: jeden blok GMEM_SIZE bajtow, adres gosc -> host przez maske. */
#ifndef LP_CPU_H
#define LP_CPU_H
#include <stdint.h>
#include <string.h>

#define GMEM_SIZE  0x04000000u          /* 64 MB przestrzeni adresowej (maska) */
#define GMEM_MASK  (GMEM_SIZE - 1)
#if defined(__3DS__) || defined(LP_SMALLMEM)
#define GMEM_ALLOC 0x02800000u          /* 3DS: przydzielamy tylko 40 MB */
#else
#define GMEM_ALLOC GMEM_SIZE
#endif

extern uint8_t *g_mem;

static inline uint8_t *gp(uint32_t a) { return g_mem + (a & GMEM_MASK); }
static inline uint8_t  rd8 (uint32_t a) { return g_mem[a & GMEM_MASK]; }
static inline uint16_t rd16(uint32_t a) { uint16_t v; memcpy(&v, gp(a), 2); return v; }
static inline uint32_t rd32(uint32_t a) { uint32_t v; memcpy(&v, gp(a), 4); return v; }
static inline void wr8 (uint32_t a, uint8_t v)  { g_mem[a & GMEM_MASK] = v; }
static inline void wr16(uint32_t a, uint16_t v) { memcpy(gp(a), &v, 2); }
static inline void wr32(uint32_t a, uint32_t v) { memcpy(gp(a), &v, 4); }

enum { EAX, ECX, EDX, EBX, ESP, EBP, ESI, EDI };

/* leniwe flagi */
enum { CC_EAGER, CC_ADD, CC_ADC, CC_SUB, CC_SBB, CC_LOGIC, CC_INC, CC_DEC,
       CC_SHL, CC_SHR, CC_SAR, CC_NEG };

#define F_CF 0x001
#define F_PF 0x004
#define F_AF 0x010
#define F_ZF 0x040
#define F_SF 0x080
#define F_TF 0x100
#define F_IF 0x200
#define F_DF 0x400
#define F_OF 0x800
#define F_ARITH (F_CF|F_PF|F_AF|F_ZF|F_SF|F_OF)

typedef struct Cpu {
    uint32_t r[8];
    uint32_t eip;
    uint32_t fs_base;
    /* flagi */
    uint32_t eflags;      /* DF, IF i flagi gdy cc_op == CC_EAGER */
    int cc_op, cc_size;   /* size: 1,2,4 */
    uint32_t cc_dst, cc_src, cc_res, cc_cf_in;
    /* x87 */
    double st[8];
    int ftop;
    uint16_t fsw, fcw, ftag;
    /* stan */
    int halted;
    uint64_t icount;
    uint32_t last_eip;
} Cpu;

extern Cpu cpu;

/* thunk: bajty 0F 0B lo hi -> lp_native(c, hi<<8|lo) */

uint32_t cpu_flags(Cpu *c);             /* pelne eflags */
void     cpu_set_flags(Cpu *c, uint32_t f);
void     cpu_run(Cpu *c, uint32_t stop_eip);   /* do momentu gdy eip == stop_eip */
void     cpu_fault(Cpu *c, const char *fmt, ...);
void     fpu_init(Cpu *c);

static inline void push32(Cpu *c, uint32_t v) { c->r[ESP] -= 4; wr32(c->r[ESP], v); }
static inline uint32_t pop32(Cpu *c) { uint32_t v = rd32(c->r[ESP]); c->r[ESP] += 4; return v; }
/* argument stdcall/cdecl nr i (od 0) po wejsciu do thunka (ret addr na [esp]) */
static inline uint32_t arg(Cpu *c, int i) { return rd32(c->r[ESP] + 4 + 4 * i); }

#endif
