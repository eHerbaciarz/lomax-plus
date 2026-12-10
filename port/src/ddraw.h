/* Lomax Plus port - wspolne struktury DirectDraw/Direct3D */
#ifndef LP_DDRAW_H
#define LP_DDRAW_H
#include "win32.h"
typedef struct { const char *name; ApiFn fn; int nargs; } Meth;
typedef struct {
    int used, w, h, bpp, pitch, primary, backbuf;
    uint32_t bits, pal, back, caps, ckey_lo, ckey_hi, obj, zbuf;
    int has_ckey, locked;
    uint8_t *rbits;          /* bufor prawego oka (3D na 3DS), pamiec hosta */
} Surf;
extern float g_stereo;
#define MAXS 8192
#define MAXP 256
extern Surf g_s[MAXS];
extern uint32_t pal_rgb[MAXP][256];
Surf *SF(uint32_t o);
uint32_t make_vtbl(const Meth *m, int n);
uint32_t com_new(uint32_t vtbl, int idx);
uint32_t m_ok(Cpu *c);
uint32_t m_addref(Cpu *c);
void surf_present(Surf *s);
#define OBJ(p) ((int)rd32((p) + 4))
#endif
