/* Lomax Plus port - x87 na double (precyzja 64-bit wystarcza dla gry). */
#include "cpu.h"
#include <math.h>
#include <stdlib.h>

#define ST(i) c->st[(c->ftop + (i)) & 7]

void fpu_init(Cpu *c) { c->ftop = 0; c->fsw = 0; c->fcw = 0x037f; c->ftag = 0xff; }

static void fpush(Cpu *c, double v) { c->ftop = (c->ftop - 1) & 7; c->st[c->ftop] = v; c->ftag &= ~(1 << c->ftop); }
static void fpop(Cpu *c) { c->ftag |= 1 << c->ftop; c->ftop = (c->ftop + 1) & 7; }

static uint16_t fsw_get(Cpu *c) { return (c->fsw & ~0x3800) | ((c->ftop & 7) << 11); }

static void fcompare(Cpu *c, double a, double b)
{
    c->fsw &= ~0x4500;
    if (isnan(a) || isnan(b)) c->fsw |= 0x4500;
    else if (a < b) c->fsw |= 0x0100;
    else if (a == b) c->fsw |= 0x4000;
}

static void fcomi(Cpu *c, double a, double b)
{
    uint32_t f = cpu_flags(c) & ~(F_ZF | F_PF | F_CF | F_OF | F_SF | F_AF);
    if (isnan(a) || isnan(b)) f |= F_ZF | F_PF | F_CF;
    else if (a < b) f |= F_CF;
    else if (a == b) f |= F_ZF;
    cpu_set_flags(c, f);
}

static double fround(Cpu *c, double v)
{
    switch ((c->fcw >> 10) & 3) {
    case 0: return nearbyint(v);
    case 1: return floor(v);
    case 2: return ceil(v);
    default: return trunc(v);
    }
}

static int64_t to_int(Cpu *c, double v, int64_t lo, int64_t hi, int64_t indef)
{
    v = fround(c, v);
    if (isnan(v) || v < (double)lo || v > (double)hi) return indef;
    return (int64_t)v;
}

static double ld80(uint32_t a)
{
    uint64_t mant; memcpy(&mant, gp(a), 8);
    uint16_t se = rd16(a + 8);
    int sign = se >> 15, e = se & 0x7fff;
    double v;
    if (e == 0 && mant == 0) v = 0;
    else if (e == 0x7fff) v = (mant << 1) ? NAN : INFINITY;
    else v = ldexp((double)mant, e - 16383 - 63);
    return sign ? -v : v;
}

static void st80(uint32_t a, double v)
{
    uint64_t mant = 0; uint16_t se = 0;
    if (signbit(v)) { se = 0x8000; v = -v; }
    if (v == 0) { }
    else if (isinf(v)) { se |= 0x7fff; mant = 1ull << 63; }
    else if (isnan(v)) { se |= 0x7fff; mant = 3ull << 62; }
    else {
        int e; double f = frexp(v, &e);           /* v = f*2^e, f in [0.5,1) */
        mant = (uint64_t)ldexp(f, 64);
        se |= (uint16_t)(e - 1 + 16383);
    }
    memcpy(gp(a), &mant, 8); wr16(a + 8, se);
}

static double ldf32(uint32_t a) { float f; uint32_t v = rd32(a); memcpy(&f, &v, 4); return f; }
static double ldf64(uint32_t a) { double d; memcpy(&d, gp(a), 8); return d; }
static void stf32(uint32_t a, double d) { float f = (float)d; uint32_t v; memcpy(&v, &f, 4); wr32(a, v); }
static void stf64(uint32_t a, double d) { memcpy(gp(a), &d, 8); }

/* arytmetyka: op 0 add,1 mul,2 com,3 comp,4 sub,5 subr,6 div,7 divr ; wynik do ST0 */
static void arith_st0(Cpu *c, int op, double v)
{
    double a = ST(0);
    switch (op) {
    case 0: ST(0) = a + v; break;
    case 1: ST(0) = a * v; break;
    case 2: fcompare(c, a, v); break;
    case 3: fcompare(c, a, v); fpop(c); break;
    case 4: ST(0) = a - v; break;
    case 5: ST(0) = v - a; break;
    case 6: ST(0) = a / v; break;
    case 7: ST(0) = v / a; break;
    }
}

static void fenv_store(Cpu *c, uint32_t a)
{
    memset(gp(a), 0, 28);
    wr16(a, c->fcw); wr16(a + 4, fsw_get(c));
    uint16_t tag = 0;
    for (int i = 0; i < 8; i++) if (c->ftag & (1 << i)) tag |= 3 << (i * 2);
    wr16(a + 8, tag);
}
static void fenv_load(Cpu *c, uint32_t a)
{
    c->fcw = rd16(a); c->fsw = rd16(a + 4); c->ftop = (c->fsw >> 11) & 7;
    uint16_t tag = rd16(a + 8); c->ftag = 0;
    for (int i = 0; i < 8; i++) if (((tag >> (i * 2)) & 3) == 3) c->ftag |= 1 << i;
}

void fpu_op(Cpu *c, int op, int modrm, uint32_t ea)
{
    int mod = modrm >> 6, reg = (modrm >> 3) & 7, rm = modrm & 7;
    if (mod != 3) {
        switch (op) {
        case 0xd8: arith_st0(c, reg, ldf32(ea)); return;
        case 0xdc: arith_st0(c, reg, ldf64(ea)); return;
        case 0xda: arith_st0(c, reg, (double)(int32_t)rd32(ea)); return;
        case 0xde: arith_st0(c, reg, (double)(int16_t)rd16(ea)); return;
        case 0xd9:
            switch (reg) {
            case 0: fpush(c, ldf32(ea)); return;
            case 2: stf32(ea, ST(0)); return;
            case 3: stf32(ea, ST(0)); fpop(c); return;
            case 4: fenv_load(c, ea); return;
            case 5: c->fcw = rd16(ea); return;
            case 6: fenv_store(c, ea); return;
            case 7: wr16(ea, c->fcw); return;
            }
            break;
        case 0xdb:
            switch (reg) {
            case 0: fpush(c, (double)(int32_t)rd32(ea)); return;
            case 2: wr32(ea, (uint32_t)to_int(c, ST(0), INT32_MIN, INT32_MAX, INT32_MIN)); return;
            case 3: wr32(ea, (uint32_t)to_int(c, ST(0), INT32_MIN, INT32_MAX, INT32_MIN)); fpop(c); return;
            case 5: fpush(c, ld80(ea)); return;
            case 7: st80(ea, ST(0)); fpop(c); return;
            }
            break;
        case 0xdd:
            switch (reg) {
            case 0: fpush(c, ldf64(ea)); return;
            case 2: stf64(ea, ST(0)); return;
            case 3: stf64(ea, ST(0)); fpop(c); return;
            case 4: fenv_load(c, ea); for (int i = 0; i < 8; i++) c->st[(c->ftop + i) & 7] = ld80(ea + 28 + i * 10); return;
            case 6: fenv_store(c, ea); for (int i = 0; i < 8; i++) st80(ea + 28 + i * 10, ST(i)); fpu_init(c); return;
            case 7: wr16(ea, fsw_get(c)); return;
            }
            break;
        case 0xdf:
            switch (reg) {
            case 0: fpush(c, (double)(int16_t)rd16(ea)); return;
            case 2: wr16(ea, (uint16_t)to_int(c, ST(0), INT16_MIN, INT16_MAX, INT16_MIN)); return;
            case 3: wr16(ea, (uint16_t)to_int(c, ST(0), INT16_MIN, INT16_MAX, INT16_MIN)); fpop(c); return;
            case 5: { int64_t v; memcpy(&v, gp(ea), 8); fpush(c, (double)v); return; }
            case 7: { int64_t v = to_int(c, ST(0), INT64_MIN, INT64_MAX, INT64_MIN); memcpy(gp(ea), &v, 8); fpop(c); return; }
            }
            break;
        }
        cpu_fault(c, "FPU mem %02x /%d", op, reg);
    }

    /* formy rejestrowe */
    switch (op) {
    case 0xd8: arith_st0(c, reg, ST(rm)); return;
    case 0xdc: case 0xde: {
        double a = ST(0), b = ST(rm), r = 0;
        if (op == 0xde && modrm == 0xd9) { fcompare(c, a, ST(1)); fpop(c); fpop(c); return; }   /* fcompp */
        switch (reg) {
        case 0: r = b + a; break;
        case 1: r = b * a; break;
        case 2: fcompare(c, a, b); return;
        case 3: fcompare(c, a, b); fpop(c); return;
        case 4: r = a - b; break;
        case 5: r = b - a; break;
        case 6: r = a / b; break;
        case 7: r = b / a; break;
        }
        ST(rm) = r;
        if (op == 0xde) fpop(c);
        return; }
    case 0xd9:
        if (modrm >= 0xc0 && modrm <= 0xc7) { double v = ST(rm); fpush(c, v); return; }
        if (modrm >= 0xc8 && modrm <= 0xcf) { double t = ST(0); ST(0) = ST(rm); ST(rm) = t; return; }
        switch (modrm) {
        case 0xd0: return;
        case 0xe0: ST(0) = -ST(0); return;
        case 0xe1: ST(0) = fabs(ST(0)); return;
        case 0xe4: fcompare(c, ST(0), 0.0); return;
        case 0xe5: {
            double v = ST(0);
            c->fsw &= ~0x4700;
            if (signbit(v)) c->fsw |= 0x0200;
            if (c->ftag & (1 << c->ftop)) c->fsw |= 0x4100;        /* empty */
            else if (isnan(v)) c->fsw |= 0x0100;
            else if (isinf(v)) c->fsw |= 0x0500;
            else if (v == 0) c->fsw |= 0x4000;
            else c->fsw |= 0x0400;
            return; }
        case 0xe8: fpush(c, 1.0); return;
        case 0xe9: fpush(c, 3.321928094887362); return;
        case 0xea: fpush(c, 1.4426950408889634); return;
        case 0xeb: fpush(c, M_PI); return;
        case 0xec: fpush(c, 0.3010299956639812); return;
        case 0xed: fpush(c, 0.6931471805599453); return;
        case 0xee: fpush(c, 0.0); return;
        case 0xf0: ST(0) = exp2(ST(0)) - 1.0; return;
        case 0xf1: ST(1) = ST(1) * log2(ST(0)); fpop(c); return;
        case 0xf2: ST(0) = tan(ST(0)); c->fsw &= ~0x0400; fpush(c, 1.0); return;
        case 0xf3: ST(1) = atan2(ST(1), ST(0)); fpop(c); return;
        case 0xf4: { int e; double f = frexp(ST(0), &e); ST(0) = (double)(e - 1); fpush(c, f * 2); return; }
        case 0xf5: ST(0) = remainder(ST(0), ST(1)); c->fsw &= ~0x0400; return;
        case 0xf6: c->ftop = (c->ftop - 1) & 7; return;
        case 0xf7: c->ftop = (c->ftop + 1) & 7; return;
        case 0xf8: ST(0) = fmod(ST(0), ST(1)); c->fsw &= ~0x0400; return;
        case 0xf9: ST(1) = ST(1) * log2(ST(0) + 1.0); fpop(c); return;
        case 0xfa: ST(0) = sqrt(ST(0)); return;
        case 0xfb: { double v = ST(0); ST(0) = sin(v); fpush(c, cos(v)); c->fsw &= ~0x0400; return; }
        case 0xfc: ST(0) = fround(c, ST(0)); return;
        case 0xfd: ST(0) = ldexp(ST(0), (int)trunc(ST(1))); return;
        case 0xfe: ST(0) = sin(ST(0)); c->fsw &= ~0x0400; return;
        case 0xff: ST(0) = cos(ST(0)); c->fsw &= ~0x0400; return;
        }
        break;
    case 0xda:
        if (modrm == 0xe9) { fcompare(c, ST(0), ST(1)); fpop(c); fpop(c); return; }
        if (modrm < 0xe0) {   /* fcmovb/e/be/u */
            uint32_t f = cpu_flags(c); int t;
            switch (reg) { case 0: t = f & F_CF; break; case 1: t = f & F_ZF; break; case 2: t = f & (F_CF | F_ZF); break; default: t = f & F_PF; }
            if (t) ST(0) = ST(rm);
            return;
        }
        break;
    case 0xdb:
        if (modrm == 0xe2) { c->fsw &= 0x7f00 & ~0x3800; return; }
        if (modrm == 0xe3) { fpu_init(c); return; }
        if (modrm >= 0xe8 && modrm <= 0xf7) { fcomi(c, ST(0), ST(rm)); return; }
        if (modrm < 0xe0) {
            uint32_t f = cpu_flags(c); int t;
            switch (reg) { case 0: t = f & F_CF; break; case 1: t = f & F_ZF; break; case 2: t = f & (F_CF | F_ZF); break; default: t = f & F_PF; }
            if (!t) ST(0) = ST(rm);
            return;
        }
        break;
    case 0xdd:
        if (reg == 0) { c->ftag |= 1 << ((c->ftop + rm) & 7); return; }
        if (reg == 2) { ST(rm) = ST(0); return; }
        if (reg == 3) { ST(rm) = ST(0); fpop(c); return; }
        if (reg == 4) { fcompare(c, ST(0), ST(rm)); return; }
        if (reg == 5) { fcompare(c, ST(0), ST(rm)); fpop(c); return; }
        break;
    case 0xdf:
        if (modrm == 0xe0) { c->r[EAX] = (c->r[EAX] & 0xffff0000u) | fsw_get(c); return; }
        if (modrm >= 0xe8 && modrm <= 0xf7) { fcomi(c, ST(0), ST(rm)); fpop(c); return; }
        break;
    }
    cpu_fault(c, "FPU reg %02x %02x", op, modrm);
}
