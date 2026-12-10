/* Lomax Plus port - interpreter i386 (calkowitoliczbowy). x87 w fpu.c. */
#include "cpu.h"
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>

uint8_t *g_mem;
Cpu cpu;

void fpu_op(Cpu *c, int op, int modrm, uint32_t ea);   /* fpu.c */
void sched_tick(void);                                 /* win32: timery */
void lp_native(Cpu *c, unsigned idx);                  /* win32.c */

static const uint32_t MASK[5] = { 0, 0xff, 0xffff, 0, 0xffffffffu };
static const uint32_t SIGN[5] = { 0, 0x80, 0x8000, 0, 0x80000000u };

void cpu_fault(Cpu *c, const char *fmt, ...)
{
    va_list ap; va_start(ap, fmt);
    fprintf(stderr, "\n*** CPU FAULT @%08x: ", c->last_eip);
    vfprintf(stderr, fmt, ap); va_end(ap);
    fprintf(stderr, "\n eax=%08x ecx=%08x edx=%08x ebx=%08x esp=%08x ebp=%08x esi=%08x edi=%08x\n",
            c->r[0], c->r[1], c->r[2], c->r[3], c->r[4], c->r[5], c->r[6], c->r[7]);
    fprintf(stderr, " bytes:");
    for (int i = 0; i < 12; i++) fprintf(stderr, " %02x", rd8(c->last_eip + i));
    fprintf(stderr, "\n stack:");
    for (int i = 0; i < 12; i++) fprintf(stderr, " %08x", rd32(c->r[ESP] + 4 * i));
    fprintf(stderr, "\n icount=%llu\n", (unsigned long long)c->icount);
    extern void lp_backtrace(void); lp_backtrace();
    exit(3);
}

/* ---------------- flagi ---------------- */
static inline int parity(uint32_t v) { v &= 0xff; v ^= v >> 4; v ^= v >> 2; v ^= v >> 1; return !(v & 1); }

static int get_cf(Cpu *c)
{
    uint32_t m = MASK[c->cc_size], d = c->cc_dst & m, s = c->cc_src & m, r = c->cc_res & m;
    switch (c->cc_op) {
    case CC_ADD: return r < d;
    case CC_ADC: return r < d || (c->cc_cf_in && r == d);
    case CC_SUB: return d < s;
    case CC_SBB: return d < s || (c->cc_cf_in && d == s);
    case CC_LOGIC: return 0;
    case CC_INC: case CC_DEC: return c->cc_cf_in;
    case CC_SHL: return s <= (uint32_t)c->cc_size * 8 ? (d >> (c->cc_size * 8 - s)) & 1 : 0;
    case CC_SHR: return (d >> (s - 1)) & 1;
    case CC_SAR: {
        int32_t sd = c->cc_size == 1 ? (int8_t)d : c->cc_size == 2 ? (int16_t)d : (int32_t)d;
        return s >= 32 ? sd < 0 : (sd >> (s - 1)) & 1; }
    case CC_NEG: return s != 0;
    default: return c->eflags & F_CF;
    }
}

static int get_zf(Cpu *c) { return c->cc_op == CC_EAGER ? !!(c->eflags & F_ZF) : (c->cc_res & MASK[c->cc_size]) == 0; }
static int get_sf(Cpu *c) { return c->cc_op == CC_EAGER ? !!(c->eflags & F_SF) : !!(c->cc_res & SIGN[c->cc_size]); }
static int get_pf(Cpu *c) { return c->cc_op == CC_EAGER ? !!(c->eflags & F_PF) : parity(c->cc_res); }

static int get_of(Cpu *c)
{
    uint32_t sb = SIGN[c->cc_size], d = c->cc_dst, s = c->cc_src, r = c->cc_res;
    switch (c->cc_op) {
    case CC_ADD: case CC_ADC: return !!((d ^ r) & (s ^ r) & sb);
    case CC_SUB: case CC_SBB: return !!((d ^ s) & (d ^ r) & sb);
    case CC_LOGIC: return 0;
    case CC_INC: return (r & MASK[c->cc_size]) == sb;
    case CC_DEC: return (r & MASK[c->cc_size]) == sb - 1;
    case CC_SHL: return (!!(r & sb)) ^ get_cf(c);
    case CC_SHR: return !!(d & sb);
    case CC_SAR: return 0;
    case CC_NEG: return (r & MASK[c->cc_size]) == sb;
    default: return !!(c->eflags & F_OF);
    }
}

static int get_af(Cpu *c)
{
    switch (c->cc_op) {
    case CC_EAGER: return !!(c->eflags & F_AF);
    case CC_LOGIC: case CC_SHL: case CC_SHR: case CC_SAR: return 0;
    case CC_INC: return (c->cc_res & 0xf) == 0;
    case CC_DEC: return (c->cc_res & 0xf) == 0xf;
    default: return !!((c->cc_dst ^ c->cc_src ^ c->cc_res) & 0x10);
    }
}

uint32_t cpu_flags(Cpu *c)
{
    uint32_t f = c->eflags & ~F_ARITH;
    if (c->cc_op == CC_EAGER) return c->eflags | 2;
    if (get_cf(c)) f |= F_CF;
    if (get_pf(c)) f |= F_PF;
    if (get_af(c)) f |= F_AF;
    if (get_zf(c)) f |= F_ZF;
    if (get_sf(c)) f |= F_SF;
    if (get_of(c)) f |= F_OF;
    return f | 2;
}

void cpu_set_flags(Cpu *c, uint32_t f) { c->eflags = f; c->cc_op = CC_EAGER; }

static inline void set_cc(Cpu *c, int op, int sz, uint32_t d, uint32_t s, uint32_t r)
{
    c->cc_op = op; c->cc_size = sz; c->cc_dst = d; c->cc_src = s; c->cc_res = r;
}

/* ustaw pojedyncza flage (np. CF po bt) zachowujac reszte */
static void set_flag(Cpu *c, uint32_t flag, int v)
{
    uint32_t f = cpu_flags(c);
    f = v ? (f | flag) : (f & ~flag);
    cpu_set_flags(c, f);
}

static int cond(Cpu *c, int cc)
{
    int r;
    if (c->cc_op == CC_SUB && cc >= 2) {          /* szybka sciezka po cmp/sub */
        uint32_t m = MASK[c->cc_size], d = c->cc_dst & m, s = c->cc_src & m;
        int32_t sd, ss;
        if (c->cc_size == 4) { sd = (int32_t)d; ss = (int32_t)s; }
        else if (c->cc_size == 2) { sd = (int16_t)d; ss = (int16_t)s; }
        else { sd = (int8_t)d; ss = (int8_t)s; }
        switch (cc >> 1) {
        case 1: r = d < s; break;            /* b */
        case 2: r = d == s; break;           /* e */
        case 3: r = d <= s; break;           /* be */
        case 6: r = sd < ss; break;          /* l */
        case 7: r = sd <= ss; break;         /* le */
        default: goto slow;
        }
        return (cc & 1) ? !r : r;
    }
slow:
    switch (cc >> 1) {
    case 0: r = get_of(c); break;
    case 1: r = get_cf(c); break;
    case 2: r = get_zf(c); break;
    case 3: r = get_cf(c) || get_zf(c); break;
    case 4: r = get_sf(c); break;
    case 5: r = get_pf(c); break;
    case 6: r = get_sf(c) != get_of(c); break;
    default: r = get_zf(c) || (get_sf(c) != get_of(c)); break;
    }
    return (cc & 1) ? !r : r;
}

/* ---------------- dekodowanie ---------------- */
typedef struct {
    int mod, reg, rm;
    uint32_t ea;
} ModRM;

static inline uint8_t f8(Cpu *c) { return rd8(c->eip++); }
static inline uint16_t f16(Cpu *c) { uint16_t v = rd16(c->eip); c->eip += 2; return v; }
static inline uint32_t f32(Cpu *c) { uint32_t v = rd32(c->eip); c->eip += 4; return v; }

static uint32_t g_seg;   /* baza segmentu z prefiksu (fs) */

static void decode_modrm(Cpu *c, ModRM *m)
{
    uint8_t b = f8(c);
    m->mod = b >> 6; m->reg = (b >> 3) & 7; m->rm = b & 7;
    if (m->mod == 3) return;
    uint32_t ea;
    if (m->rm == 4) {
        uint8_t sib = f8(c);
        int base = sib & 7, idx = (sib >> 3) & 7, sc = sib >> 6;
        if (base == 5 && m->mod == 0) ea = f32(c);
        else ea = c->r[base];
        if (idx != 4) ea += c->r[idx] << sc;
    } else if (m->rm == 5 && m->mod == 0) {
        ea = f32(c);
    } else ea = c->r[m->rm];
    if (m->mod == 1) ea += (int8_t)f8(c);
    else if (m->mod == 2) ea += f32(c);
    m->ea = ea + g_seg;
}

static inline uint32_t getreg(Cpu *c, int sz, int r)
{
    if (sz == 4) return c->r[r];
    if (sz == 2) return c->r[r] & 0xffff;
    return r < 4 ? c->r[r] & 0xff : (c->r[r - 4] >> 8) & 0xff;
}
static inline void setreg(Cpu *c, int sz, int r, uint32_t v)
{
    if (sz == 4) c->r[r] = v;
    else if (sz == 2) c->r[r] = (c->r[r] & 0xffff0000u) | (v & 0xffff);
    else if (r < 4) c->r[r] = (c->r[r] & 0xffffff00u) | (v & 0xff);
    else c->r[r - 4] = (c->r[r - 4] & 0xffff00ffu) | ((v & 0xff) << 8);
}
static inline uint32_t rdm(int sz, uint32_t a) { return sz == 4 ? rd32(a) : sz == 2 ? rd16(a) : rd8(a); }
static inline void wrm(int sz, uint32_t a, uint32_t v) { if (sz == 4) wr32(a, v); else if (sz == 2) wr16(a, v); else wr8(a, v); }
static inline uint32_t getrm(Cpu *c, ModRM *m, int sz) { return m->mod == 3 ? getreg(c, sz, m->rm) : rdm(sz, m->ea); }
static inline void setrm(Cpu *c, ModRM *m, int sz, uint32_t v) { if (m->mod == 3) setreg(c, sz, m->rm, v); else wrm(sz, m->ea, v); }
static inline uint32_t fimm(Cpu *c, int sz) { return sz == 4 ? f32(c) : sz == 2 ? f16(c) : f8(c); }
static inline uint32_t sext(int sz, uint32_t v) { return sz == 1 ? (uint32_t)(int8_t)v : sz == 2 ? (uint32_t)(int16_t)v : v; }

/* ---------------- ALU ---------------- */
static uint32_t alu(Cpu *c, int op, int sz, uint32_t d, uint32_t s)
{
    uint32_t r, m = MASK[sz], cf;
    switch (op) {
    case 0: r = (d + s) & m; set_cc(c, CC_ADD, sz, d, s, r); return r;
    case 1: r = (d | s) & m; set_cc(c, CC_LOGIC, sz, d, s, r); return r;
    case 2: cf = get_cf(c); r = (d + s + cf) & m; set_cc(c, CC_ADC, sz, d, s, r); c->cc_cf_in = cf; return r;
    case 3: cf = get_cf(c); r = (d - s - cf) & m; set_cc(c, CC_SBB, sz, d, s, r); c->cc_cf_in = cf; return r;
    case 4: r = (d & s) & m; set_cc(c, CC_LOGIC, sz, d, s, r); return r;
    case 5: case 7: r = (d - s) & m; set_cc(c, CC_SUB, sz, d, s, r); return r;
    default: r = (d ^ s) & m; set_cc(c, CC_LOGIC, sz, d, s, r); return r;
    }
}

static uint32_t incdec(Cpu *c, int dec, int sz, uint32_t d)
{
    uint32_t cf = get_cf(c);
    uint32_t r = (dec ? d - 1 : d + 1) & MASK[sz];
    set_cc(c, dec ? CC_DEC : CC_INC, sz, d, 1, r);
    c->cc_cf_in = cf;
    return r;
}

static uint32_t shift(Cpu *c, int op, int sz, uint32_t d, uint32_t cnt)
{
    uint32_t m = MASK[sz], bits = sz * 8, r;
    cnt &= 31;
    if (!cnt) return d;
    d &= m;
    switch (op) {
    case 0: case 1: case 2: case 3: {     /* rol ror rcl rcr - flagi zachlannie */
        uint32_t f = cpu_flags(c), cf = f & F_CF;
        if (op == 0) { uint32_t n = cnt % bits; r = n ? ((d << n) | (d >> (bits - n))) & m : d; cf = r & 1;
                       f = (f & ~(F_CF | F_OF)) | (cf ? F_CF : 0) | ((((r >> (bits - 1)) & 1) ^ cf) ? F_OF : 0); }
        else if (op == 1) { uint32_t n = cnt % bits; r = n ? ((d >> n) | (d << (bits - n))) & m : d; cf = (r >> (bits - 1)) & 1;
                       f = (f & ~(F_CF | F_OF)) | (cf ? F_CF : 0) | ((((r >> (bits - 1)) ^ (r >> (bits - 2))) & 1) ? F_OF : 0); }
        else {
            uint64_t v = d; uint32_t n = cnt % (bits + 1); int c1 = !!cf;
            r = d;
            for (uint32_t i = 0; i < n; i++) {
                if (op == 2) { int nc = (r >> (bits - 1)) & 1; r = ((r << 1) | c1) & m; c1 = nc; }
                else { int nc = r & 1; r = (r >> 1) | ((uint32_t)c1 << (bits - 1)); c1 = nc; }
            }
            (void)v;
            f = (f & ~(F_CF | F_OF)) | (c1 ? F_CF : 0);
            if (op == 2) { if ((((r >> (bits - 1)) & 1) ^ c1)) f |= F_OF; }
            else { if (((r >> (bits - 1)) ^ (r >> (bits - 2))) & 1) f |= F_OF; }
        }
        cpu_set_flags(c, f);
        return r;
    }
    case 4: case 6: r = cnt >= bits ? 0 : (d << cnt) & m; set_cc(c, CC_SHL, sz, d, cnt, r); return r;
    case 5: r = cnt >= bits ? 0 : d >> cnt; set_cc(c, CC_SHR, sz, d, cnt, r); return r;
    default: {
        int32_t sd = sz == 1 ? (int8_t)d : sz == 2 ? (int16_t)d : (int32_t)d;
        r = (uint32_t)(sd >> (cnt >= bits ? bits - 1 : cnt)) & m;
        set_cc(c, CC_SAR, sz, d, cnt, r); return r; }
    }
}

static void muldiv(Cpu *c, int op, int sz, uint32_t s)
{
    uint32_t m = MASK[sz];
    switch (op) {
    case 4: {   /* mul */
        if (sz == 1) { uint32_t r = (c->r[EAX] & 0xff) * s; setreg(c, 2, EAX, r); set_flag(c, F_CF | F_OF, 0);
                       uint32_t f = cpu_flags(c) & ~(F_CF | F_OF); if (r >> 8) f |= F_CF | F_OF; cpu_set_flags(c, f); }
        else if (sz == 2) { uint32_t r = (c->r[EAX] & 0xffff) * s; setreg(c, 2, EAX, r); setreg(c, 2, EDX, r >> 16);
                       uint32_t f = cpu_flags(c) & ~(F_CF | F_OF); if (r >> 16) f |= F_CF | F_OF; cpu_set_flags(c, f); }
        else { uint64_t r = (uint64_t)c->r[EAX] * s; c->r[EAX] = (uint32_t)r; c->r[EDX] = (uint32_t)(r >> 32);
               uint32_t f = cpu_flags(c) & ~(F_CF | F_OF); if (r >> 32) f |= F_CF | F_OF; cpu_set_flags(c, f); }
        break; }
    case 5: {   /* imul 1-op */
        if (sz == 1) { int32_t r = (int8_t)c->r[EAX] * (int8_t)s; setreg(c, 2, EAX, r);
                       uint32_t f = cpu_flags(c) & ~(F_CF | F_OF); if (r != (int8_t)r) f |= F_CF | F_OF; cpu_set_flags(c, f); }
        else if (sz == 2) { int32_t r = (int16_t)c->r[EAX] * (int16_t)s; setreg(c, 2, EAX, r); setreg(c, 2, EDX, (uint32_t)r >> 16);
                       uint32_t f = cpu_flags(c) & ~(F_CF | F_OF); if (r != (int16_t)r) f |= F_CF | F_OF; cpu_set_flags(c, f); }
        else { int64_t r = (int64_t)(int32_t)c->r[EAX] * (int32_t)s; c->r[EAX] = (uint32_t)r; c->r[EDX] = (uint32_t)((uint64_t)r >> 32);
               uint32_t f = cpu_flags(c) & ~(F_CF | F_OF); if (r != (int32_t)r) f |= F_CF | F_OF; cpu_set_flags(c, f); }
        break; }
    case 6: {   /* div */
        if (!(s & m)) cpu_fault(c, "dzielenie przez zero");
        if (sz == 1) { uint32_t d = c->r[EAX] & 0xffff; uint32_t q = d / s; if (q > 0xff) cpu_fault(c, "div overflow");
                       setreg(c, 1, EAX, q); setreg(c, 1, 4, d % s); }
        else if (sz == 2) { uint32_t d = ((c->r[EDX] & 0xffff) << 16) | (c->r[EAX] & 0xffff); uint32_t q = d / s;
                       if (q > 0xffff) cpu_fault(c, "div overflow"); setreg(c, 2, EAX, q); setreg(c, 2, EDX, d % s); }
        else { uint64_t d = ((uint64_t)c->r[EDX] << 32) | c->r[EAX]; uint64_t q = d / s;
               if (q > 0xffffffffu) cpu_fault(c, "div overflow"); c->r[EAX] = (uint32_t)q; c->r[EDX] = (uint32_t)(d % s); }
        break; }
    default: {  /* idiv */
        if (!(s & m)) cpu_fault(c, "dzielenie przez zero");
        if (sz == 1) { int32_t d = (int16_t)c->r[EAX]; int32_t q = d / (int8_t)s; if (q != (int8_t)q) cpu_fault(c, "idiv overflow");
                       setreg(c, 1, EAX, q); setreg(c, 1, 4, d % (int8_t)s); }
        else if (sz == 2) { int32_t d = (int32_t)(((c->r[EDX] & 0xffff) << 16) | (c->r[EAX] & 0xffff)); int32_t q = d / (int16_t)s;
                       if (q != (int16_t)q) cpu_fault(c, "idiv overflow"); setreg(c, 2, EAX, q); setreg(c, 2, EDX, d % (int16_t)s); }
        else { int64_t d = (int64_t)(((uint64_t)c->r[EDX] << 32) | c->r[EAX]); int64_t q = d / (int32_t)s;
               if (q != (int32_t)q) cpu_fault(c, "idiv overflow"); c->r[EAX] = (uint32_t)q; c->r[EDX] = (uint32_t)(d % (int32_t)s); }
        break; }
    }
}

/* ---------------- operacje lancuchowe ---------------- */
static void string_op(Cpu *c, uint8_t op, int sz, int rep)
{
    int step = (c->eflags & F_DF) ? -sz : sz;
    /* szybkie sciezki */
    if (rep && step > 0 && (op == 0xa4 || op == 0xa5)) {
        uint32_t n = c->r[ECX] * sz, s = c->r[ESI] + g_seg, d = c->r[EDI];
        if (n) {
            if (d >= s && d < s + n) { for (uint32_t i = 0; i < n; i++) wr8(d + i, rd8(s + i)); }   /* nakladanie: bajt po bajcie */
            else memmove(gp(d), gp(s), n);
        }
        c->r[ESI] += n; c->r[EDI] += n; c->r[ECX] = 0; return;
    }
    if (rep && step > 0 && (op == 0xaa || op == 0xab)) {
        uint32_t n = c->r[ECX], d = c->r[EDI], v = c->r[EAX];
        if (sz == 1) memset(gp(d), v & 0xff, n);
        else for (uint32_t i = 0; i < n; i++) wrm(sz, d + i * sz, v);
        c->r[EDI] += n * sz; c->r[ECX] = 0; return;
    }
    for (;;) {
        if (rep && c->r[ECX] == 0) break;
        switch (op) {
        case 0xa4: case 0xa5: wrm(sz, c->r[EDI], rdm(sz, c->r[ESI] + g_seg)); c->r[ESI] += step; c->r[EDI] += step; break;
        case 0xa6: case 0xa7: alu(c, 7, sz, rdm(sz, c->r[ESI] + g_seg), rdm(sz, c->r[EDI])); c->r[ESI] += step; c->r[EDI] += step; break;
        case 0xaa: case 0xab: wrm(sz, c->r[EDI], c->r[EAX]); c->r[EDI] += step; break;
        case 0xac: case 0xad: setreg(c, sz, EAX, rdm(sz, c->r[ESI] + g_seg)); c->r[ESI] += step; break;
        case 0xae: case 0xaf: alu(c, 7, sz, getreg(c, sz, EAX), rdm(sz, c->r[EDI])); c->r[EDI] += step; break;
        }
        if (!rep) break;
        c->r[ECX]--;
        if (op == 0xa6 || op == 0xa7 || op == 0xae || op == 0xaf) {
            int z = get_zf(c);
            if (rep == 0xf3 && !z) break;
            if (rep == 0xf2 && z) break;
        }
    }
}

/* ---------------- glowna petla ---------------- */
static int g_slice = 20000;
uint32_t g_bp[8]; int g_nbp; static unsigned g_bphits[8];
static void bp_hit(Cpu *c, int i)
{
    if (g_bphits[i]++ < 3 || (g_bphits[i] % 500) == 0) {
        extern void lp_log(const char *, ...);
        lp_log("BP %08x hit %u (ret %08x, esp=%08x)\n", g_bp[i], g_bphits[i], rd32(c->r[ESP]), c->r[ESP]);
    }
}

void cpu_run(Cpu *c, uint32_t stop)
{
    ModRM m;
    while (c->eip != stop) {
        if (--g_slice <= 0) { g_slice = 20000; sched_tick(); if (c->eip == stop) break; }
        c->last_eip = c->eip;
        c->icount++;
        if (g_nbp) for (int i = 0; i < g_nbp; i++) if (c->eip == g_bp[i]) bp_hit(c, i);
        int sz = 4, rep = 0;
        g_seg = 0;
        uint8_t op;
    prefix:
        op = f8(c);
        switch (op) {
        case 0x66: sz = 2; goto prefix;
        case 0xf2: case 0xf3: rep = op; goto prefix;
        case 0xf0: case 0x26: case 0x2e: case 0x36: case 0x3e: goto prefix;
        case 0x64: g_seg = c->fs_base; goto prefix;
        case 0x65: goto prefix;
        case 0x67: cpu_fault(c, "prefiks 0x67 nieobslugiwany");
        }

        if (op < 0x40 && (op & 7) < 6) {
            int aop = op >> 3, form = op & 7, s = (form & 1) ? sz : 1;
            uint32_t d, v, r;
            switch (form) {
            case 0: case 1: decode_modrm(c, &m); d = getrm(c, &m, s); v = getreg(c, s, m.reg);
                r = alu(c, aop, s, d, v); if (aop != 7) setrm(c, &m, s, r); break;
            case 2: case 3: decode_modrm(c, &m); d = getreg(c, s, m.reg); v = getrm(c, &m, s);
                r = alu(c, aop, s, d, v); if (aop != 7) setreg(c, s, m.reg, r); break;
            default: d = getreg(c, s, EAX); v = fimm(c, s);
                r = alu(c, aop, s, d, v); if (aop != 7) setreg(c, s, EAX, r); break;
            }
            continue;
        }

        switch (op) {
        case 0x0f: {
            uint8_t o2 = f8(c);
            if (o2 >= 0x80 && o2 <= 0x8f) { int32_t rel = sz == 4 ? (int32_t)f32(c) : (int16_t)f16(c); if (cond(c, o2 & 15)) c->eip += rel; break; }
            if (o2 >= 0x90 && o2 <= 0x9f) { decode_modrm(c, &m); setrm(c, &m, 1, cond(c, o2 & 15)); break; }
            if (o2 >= 0x40 && o2 <= 0x4f) { decode_modrm(c, &m); uint32_t v = getrm(c, &m, sz); if (cond(c, o2 & 15)) setreg(c, sz, m.reg, v); break; }
            if (o2 >= 0xc8 && o2 <= 0xcf) { uint32_t v = c->r[o2 - 0xc8]; c->r[o2 - 0xc8] = (v >> 24) | ((v >> 8) & 0xff00) | ((v << 8) & 0xff0000) | (v << 24); break; }
            switch (o2) {
            case 0x0b: {    /* thunk natywny */
                uint16_t idx = f16(c);
                lp_native(c, idx);
                break; }
            case 0x31: { uint64_t t = c->icount * 4; c->r[EAX] = (uint32_t)t; c->r[EDX] = (uint32_t)(t >> 32); break; }
            case 0xa2: c->r[EAX] = c->r[EBX] = c->r[ECX] = c->r[EDX] = 0; break;   /* cpuid: nic */
            case 0xaf: decode_modrm(c, &m); {
                int64_t r = sz == 4 ? (int64_t)(int32_t)c->r[m.reg] * (int32_t)getrm(c, &m, 4)
                                    : (int64_t)(int16_t)c->r[m.reg] * (int16_t)getrm(c, &m, 2);
                setreg(c, sz, m.reg, (uint32_t)r);
                uint32_t f = cpu_flags(c) & ~(F_CF | F_OF);
                if (sz == 4 ? r != (int32_t)r : r != (int16_t)r) f |= F_CF | F_OF;
                cpu_set_flags(c, f); break; }
            case 0xb6: decode_modrm(c, &m); setreg(c, sz, m.reg, getrm(c, &m, 1)); break;
            case 0xb7: decode_modrm(c, &m); setreg(c, sz, m.reg, getrm(c, &m, 2)); break;
            case 0xbe: decode_modrm(c, &m); setreg(c, sz, m.reg, (uint32_t)(int8_t)getrm(c, &m, 1)); break;
            case 0xbf: decode_modrm(c, &m); setreg(c, sz, m.reg, (uint32_t)(int16_t)getrm(c, &m, 2)); break;
            case 0xa3: case 0xab: case 0xb3: case 0xbb: case 0xba: {
                int kind; uint32_t bit;
                decode_modrm(c, &m);
                if (o2 == 0xba) { kind = m.reg - 4; bit = f8(c); }
                else { kind = o2 == 0xa3 ? 0 : o2 == 0xab ? 1 : o2 == 0xb3 ? 2 : 3; bit = getreg(c, sz, m.reg); }
                if (m.mod != 3 && o2 != 0xba) { m.ea += ((int32_t)bit >> 5) * 4; }
                bit &= sz * 8 - 1;
                uint32_t v = getrm(c, &m, sz);
                set_flag(c, F_CF, (v >> bit) & 1);
                if (kind == 1) setrm(c, &m, sz, v | (1u << bit));
                else if (kind == 2) setrm(c, &m, sz, v & ~(1u << bit));
                else if (kind == 3) setrm(c, &m, sz, v ^ (1u << bit));
                break; }
            case 0xbc: case 0xbd: {
                decode_modrm(c, &m); uint32_t v = getrm(c, &m, sz);
                if (!v) { set_flag(c, F_ZF, 1); break; }
                int i;
                if (o2 == 0xbc) for (i = 0; !(v >> i & 1); i++);
                else for (i = sz * 8 - 1; !(v >> i & 1); i--);
                setreg(c, sz, m.reg, i); set_flag(c, F_ZF, 0); break; }
            case 0xa4: case 0xa5: case 0xac: case 0xad: {
                decode_modrm(c, &m);
                uint32_t cnt = (o2 & 1) ? c->r[ECX] & 31 : f8(c) & 31;
                if (!cnt) break;
                uint32_t d = getrm(c, &m, sz), s = getreg(c, sz, m.reg), r;
                int bits = sz * 8;
                int cf;
                if (o2 <= 0xa5) { r = (d << cnt) | (s >> (bits - cnt)); cf = (d >> (bits - cnt)) & 1; }
                else { r = (d >> cnt) | (s << (bits - cnt)); cf = (d >> (cnt - 1)) & 1; }
                r &= MASK[sz];
                setrm(c, &m, sz, r);
                set_cc(c, CC_LOGIC, sz, d, s, r);
                set_flag(c, F_CF, cf);
                break; }
            case 0xc0: case 0xc1: {
                int s = o2 == 0xc0 ? 1 : sz; decode_modrm(c, &m);
                uint32_t d = getrm(c, &m, s), v = getreg(c, s, m.reg);
                uint32_t r = alu(c, 0, s, d, v); setreg(c, s, m.reg, d); setrm(c, &m, s, r); break; }
            case 0xb0: case 0xb1: {
                int s = o2 == 0xb0 ? 1 : sz; decode_modrm(c, &m);
                uint32_t d = getrm(c, &m, s);
                alu(c, 7, s, getreg(c, s, EAX), d);
                if (get_zf(c)) setrm(c, &m, s, getreg(c, s, m.reg)); else setreg(c, s, EAX, d);
                break; }
            default: cpu_fault(c, "nieznany opkod 0f %02x", o2);
            }
            break; }

        case 0x40: case 0x41: case 0x42: case 0x43: case 0x44: case 0x45: case 0x46: case 0x47:
            setreg(c, sz, op & 7, incdec(c, 0, sz, getreg(c, sz, op & 7))); break;
        case 0x48: case 0x49: case 0x4a: case 0x4b: case 0x4c: case 0x4d: case 0x4e: case 0x4f:
            setreg(c, sz, op & 7, incdec(c, 1, sz, getreg(c, sz, op & 7))); break;
        case 0x50: case 0x51: case 0x52: case 0x53: case 0x54: case 0x55: case 0x56: case 0x57:
            if (sz == 2) { c->r[ESP] -= 2; wr16(c->r[ESP], c->r[op & 7]); }
            else { uint32_t v = c->r[op & 7]; push32(c, v); }
            break;
        case 0x58: case 0x59: case 0x5a: case 0x5b: case 0x5c: case 0x5d: case 0x5e: case 0x5f:
            if (sz == 2) { uint16_t v = rd16(c->r[ESP]); c->r[ESP] += 2; setreg(c, 2, op & 7, v); }
            else { uint32_t v = pop32(c); c->r[op & 7] = v; }
            break;
        case 0x60: { uint32_t sp = c->r[ESP]; for (int i = 0; i < 8; i++) push32(c, i == ESP ? sp : c->r[i]); break; }
        case 0x61: for (int i = 7; i >= 0; i--) { uint32_t v = pop32(c); if (i != ESP) c->r[i] = v; } break;
        case 0x68: push32(c, sz == 4 ? f32(c) : (uint32_t)(int16_t)f16(c)); break;
        case 0x6a: push32(c, (uint32_t)(int8_t)f8(c)); break;
        case 0x69: case 0x6b: {
            decode_modrm(c, &m);
            uint32_t a = getrm(c, &m, sz);
            uint32_t b = op == 0x6b ? (uint32_t)(int8_t)f8(c) : fimm(c, sz);
            int64_t r = sz == 4 ? (int64_t)(int32_t)a * (int32_t)b : (int64_t)(int16_t)a * (int16_t)b;
            setreg(c, sz, m.reg, (uint32_t)r);
            uint32_t f = cpu_flags(c) & ~(F_CF | F_OF);
            if (sz == 4 ? r != (int32_t)r : r != (int16_t)r) f |= F_CF | F_OF;
            cpu_set_flags(c, f); break; }
        case 0x70: case 0x71: case 0x72: case 0x73: case 0x74: case 0x75: case 0x76: case 0x77:
        case 0x78: case 0x79: case 0x7a: case 0x7b: case 0x7c: case 0x7d: case 0x7e: case 0x7f: {
            int8_t rel = (int8_t)f8(c); if (cond(c, op & 15)) c->eip += rel; break; }
        case 0x80: case 0x81: case 0x82: case 0x83: {
            int s = (op & 1) ? sz : 1;
            decode_modrm(c, &m);
            uint32_t d = getrm(c, &m, s);
            uint32_t v = op == 0x83 ? sext(1, f8(c)) & MASK[s] : fimm(c, s);
            uint32_t r = alu(c, m.reg, s, d, v);
            if (m.reg != 7) setrm(c, &m, s, r);
            break; }
        case 0x84: case 0x85: { int s = op == 0x84 ? 1 : sz; decode_modrm(c, &m); alu(c, 4, s, getrm(c, &m, s), getreg(c, s, m.reg)); break; }
        case 0x86: case 0x87: { int s = op == 0x86 ? 1 : sz; decode_modrm(c, &m);
            uint32_t a = getrm(c, &m, s), b = getreg(c, s, m.reg); setrm(c, &m, s, b); setreg(c, s, m.reg, a); break; }
        case 0x88: decode_modrm(c, &m); setrm(c, &m, 1, getreg(c, 1, m.reg)); break;
        case 0x89: decode_modrm(c, &m); setrm(c, &m, sz, getreg(c, sz, m.reg)); break;
        case 0x8a: decode_modrm(c, &m); setreg(c, 1, m.reg, getrm(c, &m, 1)); break;
        case 0x8b: decode_modrm(c, &m); setreg(c, sz, m.reg, getrm(c, &m, sz)); break;
        case 0x8c: decode_modrm(c, &m); setrm(c, &m, 2, 0x23); break;      /* mov r/m, sreg */
        case 0x8e: decode_modrm(c, &m); break;                             /* mov sreg - ignoruj */
        case 0x8d: { uint32_t sv = g_seg; g_seg = 0; decode_modrm(c, &m); g_seg = sv; setreg(c, sz, m.reg, m.ea); break; }
        case 0x8f: { uint32_t v = pop32(c); decode_modrm(c, &m); setrm(c, &m, 4, v); break; }
        case 0x90: break;
        case 0x91: case 0x92: case 0x93: case 0x94: case 0x95: case 0x96: case 0x97: {
            uint32_t a = getreg(c, sz, EAX); setreg(c, sz, EAX, getreg(c, sz, op & 7)); setreg(c, sz, op & 7, a); break; }
        case 0x98: if (sz == 4) c->r[EAX] = (uint32_t)(int16_t)c->r[EAX]; else setreg(c, 2, EAX, (uint32_t)(int8_t)c->r[EAX]); break;
        case 0x99: if (sz == 4) c->r[EDX] = (int32_t)c->r[EAX] < 0 ? 0xffffffffu : 0;
                   else setreg(c, 2, EDX, (c->r[EAX] & 0x8000) ? 0xffff : 0); break;
        case 0x9b: break;   /* wait */
        case 0x9c: push32(c, cpu_flags(c)); break;
        case 0x9d: cpu_set_flags(c, (pop32(c) & 0x00000fd5u) | F_IF); break;
        case 0x9e: cpu_set_flags(c, (cpu_flags(c) & ~0xd5u) | ((c->r[EAX] >> 8) & 0xd5)); break;
        case 0x9f: setreg(c, 1, 4, cpu_flags(c) & 0xff); break;
        case 0xa0: setreg(c, 1, EAX, rd8(f32(c) + g_seg)); break;
        case 0xa1: setreg(c, sz, EAX, rdm(sz, f32(c) + g_seg)); break;
        case 0xa2: wr8(f32(c) + g_seg, c->r[EAX]); break;
        case 0xa3: wrm(sz, f32(c) + g_seg, c->r[EAX]); break;
        case 0xa4: case 0xa6: case 0xaa: case 0xac: case 0xae: string_op(c, op, 1, rep); break;
        case 0xa5: case 0xa7: case 0xab: case 0xad: case 0xaf: string_op(c, op, sz, rep); break;
        case 0xa8: alu(c, 4, 1, c->r[EAX] & 0xff, f8(c)); break;
        case 0xa9: alu(c, 4, sz, getreg(c, sz, EAX), fimm(c, sz)); break;
        case 0xb0: case 0xb1: case 0xb2: case 0xb3: case 0xb4: case 0xb5: case 0xb6: case 0xb7:
            setreg(c, 1, op & 7, f8(c)); break;
        case 0xb8: case 0xb9: case 0xba: case 0xbb: case 0xbc: case 0xbd: case 0xbe: case 0xbf:
            setreg(c, sz, op & 7, fimm(c, sz)); break;
        case 0xc0: case 0xc1: case 0xd0: case 0xd1: case 0xd2: case 0xd3: {
            int s = (op & 1) ? sz : 1;
            decode_modrm(c, &m);
            uint32_t d = getrm(c, &m, s);
            uint32_t cnt = op <= 0xc1 ? f8(c) : op <= 0xd1 ? 1 : c->r[ECX] & 0xff;
            uint32_t r = shift(c, m.reg, s, d, cnt);
            setrm(c, &m, s, r);
            break; }
        case 0xc2: { uint16_t n = f16(c); c->eip = pop32(c); c->r[ESP] += n; break; }
        case 0xc3: c->eip = pop32(c); break;
        case 0xc6: decode_modrm(c, &m); setrm(c, &m, 1, f8(c)); break;
        case 0xc7: decode_modrm(c, &m); setrm(c, &m, sz, fimm(c, sz)); break;
        case 0xc8: { uint16_t n = f16(c); uint8_t lvl = f8(c); if (lvl) cpu_fault(c, "enter z poziomem");
                     push32(c, c->r[EBP]); c->r[EBP] = c->r[ESP]; c->r[ESP] -= n; break; }
        case 0xc9: c->r[ESP] = c->r[EBP]; c->r[EBP] = pop32(c); break;
        case 0xcc: cpu_fault(c, "int3");
        case 0xcd: cpu_fault(c, "int %02x", f8(c));
        case 0xd8: case 0xd9: case 0xda: case 0xdb: case 0xdc: case 0xdd: case 0xde: case 0xdf: {
            uint8_t b = rd8(c->eip);
            uint32_t ea = 0;
            if ((b >> 6) != 3) { decode_modrm(c, &m); ea = m.ea; } else c->eip++;
            fpu_op(c, op, b, ea);
            break; }
        case 0xd7: setreg(c, 1, EAX, rd8(c->r[EBX] + (c->r[EAX] & 0xff) + g_seg)); break;
        case 0xe0: case 0xe1: case 0xe2: {
            int8_t rel = (int8_t)f8(c);
            c->r[ECX]--;
            int t = c->r[ECX] != 0;
            if (op == 0xe0) t = t && !get_zf(c);
            else if (op == 0xe1) t = t && get_zf(c);
            if (t) c->eip += rel;
            break; }
        case 0xe3: { int8_t rel = (int8_t)f8(c); if (!c->r[ECX]) c->eip += rel; break; }
        case 0xe8: { int32_t rel = (int32_t)f32(c); push32(c, c->eip); c->eip += rel; break; }
        case 0xe9: { int32_t rel = (int32_t)f32(c); c->eip += rel; break; }
        case 0xeb: { int8_t rel = (int8_t)f8(c); c->eip += rel; break; }
        case 0xf4: cpu_fault(c, "hlt");
        case 0xf5: set_flag(c, F_CF, !get_cf(c)); break;
        case 0xf6: case 0xf7: {
            int s = op == 0xf6 ? 1 : sz;
            decode_modrm(c, &m);
            uint32_t d = getrm(c, &m, s);
            switch (m.reg) {
            case 0: case 1: alu(c, 4, s, d, fimm(c, s)); break;
            case 2: setrm(c, &m, s, ~d & MASK[s]); break;
            case 3: { uint32_t r = (0 - d) & MASK[s]; setrm(c, &m, s, r); set_cc(c, CC_NEG, s, 0, d, r); break; }
            default: muldiv(c, m.reg, s, d); break;
            }
            break; }
        case 0xf8: set_flag(c, F_CF, 0); break;
        case 0xf9: set_flag(c, F_CF, 1); break;
        case 0xfa: case 0xfb: break;
        case 0xfc: c->eflags &= ~F_DF; break;
        case 0xfd: c->eflags |= F_DF; break;
        case 0xfe: decode_modrm(c, &m);
            if (m.reg > 1) cpu_fault(c, "fe /%d", m.reg);
            setrm(c, &m, 1, incdec(c, m.reg, 1, getrm(c, &m, 1))); break;
        case 0xff: {
            decode_modrm(c, &m);
            switch (m.reg) {
            case 0: case 1: setrm(c, &m, sz, incdec(c, m.reg, sz, getrm(c, &m, sz))); break;
            case 2: { uint32_t t = getrm(c, &m, 4); push32(c, c->eip); c->eip = t; break; }
            case 4: c->eip = getrm(c, &m, 4); break;
            case 6: { uint32_t v = getrm(c, &m, 4); push32(c, v); break; }
            default: cpu_fault(c, "ff /%d", m.reg);
            }
            break; }
        default:
            cpu_fault(c, "nieznany opkod %02x", op);
        }
    }
}
