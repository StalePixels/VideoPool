/* A small Z80, for the tests that run the original's code. It has the
 * documented instructions, the halves of IX and IY, the time of each
 * instruction, and roughly the ULA's waits of a 48K. */
#include "z80.h"

extern int rig_random;

z80_t z;
uint8_t (*z80_in)(uint16_t port);
void (*z80_out)(uint16_t port, uint8_t v);

#define F z.f
enum { CF = 1, NF = 2, PF = 4, XF = 8, HF = 16, YF = 32, ZF = 64, SF = 128 };

int z80_contended;
static void ula(uint16_t a)
{
    static const uint8_t wait[8] = { 6, 5, 4, 3, 2, 1, 0, 0 };
    int f, x;
    if (!z80_contended || a < 0x4000 || a >= 0x8000) return;
    f = (int)(z.t % 69888) - 14335;
    if (f < 0 || f >= 192 * 224) return;
    x = f % 224;
    if (x < 128) z.t += wait[x & 7];
}
static uint8_t rd(uint16_t a) { ula(a); return z.m[a]; }
static void wr(uint16_t a, uint8_t v) { ula(a); if (a >= 0x4000) z.m[a] = v; }
static uint8_t next(void) { ula(z.pc); return z.m[z.pc++]; }
static uint16_t next2(void) { uint16_t l = next(); return l | next() << 8; }
static void push(uint16_t v) { wr(--z.sp, v >> 8); wr(--z.sp, v & 255); }
static uint16_t pop(void) { uint16_t l = rd(z.sp++); return l | rd(z.sp++) << 8; }
static uint8_t szp(uint8_t v)
{
    uint8_t p = v;
    p ^= p >> 4, p ^= p >> 2, p ^= p >> 1;
    return (v & (SF | YF | XF)) | (v ? 0 : ZF) | (p & 1 ? 0 : PF);
}

static void alu(int op, uint8_t v)
{
    int c = F & CF, r;
    switch (op) {
    case 0: case 1:
        c = op ? c : 0;
        r = z.a + v + c;
        F = (r & 0xA8) | ((uint8_t)r ? 0 : ZF) | ((z.a ^ v ^ r) & HF) | ((~(z.a ^ v) & (z.a ^ r) & 0x80) >> 5) | (r > 255);
        z.a = r;
        break;
    case 2: case 3: case 7:
        c = op == 3 ? c : 0;
        r = z.a - v - c;
        F = (r & 0xA8) | ((uint8_t)r ? 0 : ZF) | ((z.a ^ v ^ r) & HF) | (((z.a ^ v) & (z.a ^ r) & 0x80) >> 5) | NF | (r < 0);
        if (op != 7) z.a = r;
        break;
    case 4: z.a &= v; F = szp(z.a) | HF; break;
    case 5: z.a ^= v; F = szp(z.a); break;
    case 6: z.a |= v; F = szp(z.a); break;
    }
}

static uint8_t rot(int op, uint8_t v)
{
    int c = F & CF, o;
    switch (op) {
    case 0: o = v >> 7; v = v << 1 | o; break;
    case 1: o = v & 1; v = v >> 1 | o << 7; break;
    case 2: o = v >> 7; v = v << 1 | c; break;
    case 3: o = v & 1; v = v >> 1 | c << 7; break;
    case 4: o = v >> 7; v <<= 1; break;
    case 5: o = v & 1; v = (v & 0x80) | v >> 1; break;
    case 6: o = v >> 7; v = v << 1 | 1; break;
    default: o = v & 1; v >>= 1;
    }
    F = szp(v) | o;
    return v;
}

static const uint8_t base[256] = {
    4,10,7,6,4,4,7,4,4,11,7,6,4,4,7,4, 8,10,7,6,4,4,7,4,12,11,7,6,4,4,7,4,
    7,10,16,6,4,4,7,4,7,11,16,6,4,4,7,4, 7,10,13,6,11,11,10,4,7,11,13,6,4,4,7,4,
    4,4,4,4,4,4,7,4,4,4,4,4,4,4,7,4, 4,4,4,4,4,4,7,4,4,4,4,4,4,4,7,4,
    4,4,4,4,4,4,7,4,4,4,4,4,4,4,7,4, 7,7,7,7,7,7,4,7,4,4,4,4,4,4,7,4,
    4,4,4,4,4,4,7,4,4,4,4,4,4,4,7,4, 4,4,4,4,4,4,7,4,4,4,4,4,4,4,7,4,
    4,4,4,4,4,4,7,4,4,4,4,4,4,4,7,4, 4,4,4,4,4,4,7,4,4,4,4,4,4,4,7,4,
    5,10,10,10,10,11,7,11,5,10,10,0,10,17,7,11, 5,10,10,11,10,11,7,11,5,4,10,11,10,0,7,11,
    5,10,10,19,10,11,7,11,5,4,10,4,10,0,7,11, 5,10,10,4,10,11,7,11,5,6,10,4,10,0,7,11
};

static int cond(int n)
{
    static const uint8_t bit[4] = { ZF, CF, PF, SF };
    return !(F & bit[n >> 1]) == !(n & 1);
}

static uint16_t *xy;        /* IX or IY, or 0 */
static uint16_t at;         /* the address of (HL) or (IX+d) */

static uint8_t get(int n)
{
    switch (n) {
    case 0: return z.b; case 1: return z.c; case 2: return z.d; case 3: return z.e;
    case 4: return xy ? *xy >> 8 : z.h; case 5: return xy ? *xy & 255 : z.l;
    case 6: return rd(at);
    }
    return z.a;
}
static void put(int n, uint8_t v)
{
    switch (n) {
    case 0: z.b = v; break; case 1: z.c = v; break; case 2: z.d = v; break; case 3: z.e = v; break;
    case 4: if (xy) *xy = (*xy & 255) | v << 8; else z.h = v; break;
    case 5: if (xy) *xy = (*xy & 0xFF00) | v; else z.l = v; break;
    case 6: wr(at, v); break;
    default: z.a = v;
    }
}
#define HL (z.h << 8 | z.l)
#define DE (z.d << 8 | z.e)
#define BC (z.b << 8 | z.c)
static void hl(uint16_t v) { z.h = v >> 8; z.l = v; }
static void de(uint16_t v) { z.d = v >> 8; z.e = v; }
static void bc(uint16_t v) { z.b = v >> 8; z.c = v; }
static uint16_t rp(int n) { return n == 0 ? BC : n == 1 ? DE : n == 2 ? (xy ? *xy : HL) : z.sp; }
static void rpset(int n, uint16_t v) { if (!n) bc(v); else if (n == 1) de(v); else if (n == 3) z.sp = v; else if (xy) *xy = v; else hl(v); }
static void place(void) { if (xy) at = *xy + (int8_t)next(); else at = HL; }
static void swap(uint8_t *a, uint8_t *b) { uint8_t t = *a; *a = *b; *b = t; }

static void ed(void)
{
    static const uint8_t slow[8] = { 12, 12, 15, 20, 8, 14, 8, 9 };
    uint8_t op = next(), y = op >> 3 & 7, k = op & 7, v;
    uint32_t r;
    int c;

    if (op >= 0x40 && op < 0x80) {
        z.t += k == 7 && (y & 4) ? 18 : slow[k];
        switch (k) {
        case 0: v = z80_in ? z80_in(BC) : 255; if (y != 6) put(y, v); F = szp(v) | (F & CF); break;
        case 1: if (z80_out) z80_out(BC, y == 6 ? 0 : get(y)); break;
        case 2:
            c = F & CF;
            v = 0;
            if (y & 1) {
                r = HL + rp(y >> 1) + c;
                F = ((HL ^ rp(y >> 1) ^ r) >> 8 & HF) | (r > 65535) | ((~(HL ^ rp(y >> 1)) & (HL ^ r) & 0x8000) >> 13);
            } else {
                r = HL - rp(y >> 1) - c;
                F = NF | ((HL ^ rp(y >> 1) ^ r) >> 8 & HF) | (r > 65535) | (((HL ^ rp(y >> 1)) & (HL ^ r) & 0x8000) >> 13);
            }
            F |= (r >> 8 & 0xA8) | ((uint16_t)r ? 0 : ZF);
            hl(r);
            break;
        case 3:
            at = next2();
            if (y & 1) rpset(y >> 1, rd(at) | rd(at + 1) << 8);
            else wr(at, rp(y >> 1) & 255), wr(at + 1, rp(y >> 1) >> 8);
            break;
        case 4: v = z.a; z.a = 0; alu(2, v); break;
        case 5: z.pc = pop(); break;
        case 6: z.im = y == 2 || y == 6 ? 1 : y == 3 || y == 7 ? 2 : 0; break;
        case 7:
            if (y == 4) { v = rd(HL); wr(HL, z.a << 4 | v >> 4); z.a = (z.a & 0xF0) | (v & 15); F = szp(z.a) | (F & CF); }
            else if (y == 5) { v = rd(HL); wr(HL, v << 4 | (z.a & 15)); z.a = (z.a & 0xF0) | v >> 4; F = szp(z.a) | (F & CF); }
            else if (y == 2) { z.a = z.i; F = szp(z.a) & ~PF | (F & CF) | (z.iff ? PF : 0); }
            else if (y == 3) { z.a = rig_random < 0 ? z.r : rig_random; F = szp(z.a) & ~PF | (F & CF) | (z.iff ? PF : 0); }
            else if (y == 0) z.i = z.a;
        }
        return;
    }
    c = y & 1 ? -1 : 1;
    if (k == 0) {
        z.t -= 5;
        do { z.t += 21; wr(DE, rd(HL)); hl(HL + c); de(DE + c); bc(BC - 1); } while (y >= 6 && BC);
        F = (F & (SF | ZF | CF)) | (BC ? PF : 0);
    } else if (k == 1) {
        z.t -= 5;
        do { z.t += 21; v = z.a - rd(HL); hl(HL + c); bc(BC - 1); } while (y >= 6 && BC && v);
        F = (F & CF) | NF | (v & SF) | (v ? 0 : ZF) | (BC ? PF : 0);
    }
}

static void daa(void)
{
    int a = z.a, d = 0, c = F & CF;
    if ((F & HF) || (a & 15) > 9) d = 6;
    if (c || a > 0x99) d |= 0x60, c = CF;
    z.a = F & NF ? a - d : a + d;
    F = szp(z.a) | c | (F & NF) | ((a ^ z.a) & HF);
}

void z80_step(void)
{
    uint8_t op, y, k, v;
    uint16_t w;
    uint32_t r;

    xy = 0;
    ++z.r;
    z.r &= 127;
    op = next();
    while (op == 0xDD || op == 0xFD) {
        xy = op == 0xDD ? &z.ix : &z.iy;
        op = next();
        z.t += 4;
    }
    y = op >> 3 & 7, k = op & 7;
    z.t += base[op];
    if (xy && op != 0xCB && op != 0xED && op != 0x34 && op != 0x35 && (op == 0x36 ? 1 : (op >= 0x40 && op < 0xC0 && op != 0x76 && (k == 6 || (op < 0x80 && y == 6))))) z.t += op == 0x36 ? 5 : 8;
    if (xy && (op == 0x34 || op == 0x35)) z.t += 8;
    if (op == 0xED) { xy = 0; ed(); return; }
    if (op == 0xCB) {
        place();
        op = next();
        y = op >> 3 & 7, k = op & 7;
        z.t += xy ? (op >> 6 == 1 ? 16 : 19) : k == 6 ? (op >> 6 == 1 ? 12 : 15) : 8;
        if (xy) k = 6, xy = 0;
        v = get(k);
        switch (op >> 6) {
        case 0: put(k, rot(y, v)); break;
        case 1: F = (F & CF) | HF | (v >> y & 1 ? (y == 7 ? SF : 0) : ZF | PF); break;
        case 2: put(k, v & ~(1 << y)); break;
        case 3: put(k, v | 1 << y); break;
        }
        return;
    }
    switch (op >> 6) {
    case 0:
        switch (k) {
        case 0:
            if (y == 1) { swap(&z.a, &z.a2); swap(&z.f, &z.f2); }
            else if (y == 2) { v = next(); if (--z.b) z.pc += (int8_t)v, z.t += 5; }
            else if (y == 3) { v = next(); z.pc += (int8_t)v; }
            else if (y > 3) { v = next(); if (cond(y - 4)) z.pc += (int8_t)v, z.t += 5; }
            break;
        case 1:
            if (y & 1) { r = rp(2) + rp(y >> 1); F = (F & (SF | ZF | PF)) | (r > 65535) | ((rp(2) ^ rp(y >> 1) ^ r) >> 8 & HF); rpset(2, r); }
            else rpset(y >> 1, next2());
            break;
        case 2:
            switch (y) {
            case 0: wr(BC, z.a); break; case 1: z.a = rd(BC); break;
            case 2: wr(DE, z.a); break; case 3: z.a = rd(DE); break;
            case 4: w = next2(); wr(w, rp(2) & 255); wr(w + 1, rp(2) >> 8); break;
            case 5: w = next2(); rpset(2, rd(w) | rd(w + 1) << 8); break;
            case 6: wr(next2(), z.a); break;
            case 7: z.a = rd(next2());
            }
            break;
        case 3: rpset(y >> 1, rp(y >> 1) + (y & 1 ? -1 : 1)); break;
        case 4: if (y == 6) place(); v = get(y) + 1; put(y, v); F = (F & CF) | (v & 0xA8) | (v ? 0 : ZF) | (v & 15 ? 0 : HF) | (v == 0x80 ? PF : 0); break;
        case 5: if (y == 6) place(); v = get(y) - 1; put(y, v); F = (F & CF) | NF | (v & 0xA8) | (v ? 0 : ZF) | ((v & 15) == 15 ? HF : 0) | (v == 0x7F ? PF : 0); break;
        case 6: if (y == 6) place(); put(y, next()); break;
        case 7:
            if (y < 4) { v = F & (SF | ZF | PF); z.a = rot(y, z.a); F = v | (F & CF); }
            else if (y == 4) daa();
            else if (y == 5) { z.a = ~z.a; F |= HF | NF; }
            else if (y == 6) F = (F & (SF | ZF | PF)) | CF;
            else F = (F & (SF | ZF | PF)) | (F & CF ? HF : CF);
        }
        break;
    case 1:
        if (op == 0x76) { z.halt = 1; break; }
        if (y == 6 || k == 6) {
            uint16_t *keep = xy;
            place();
            xy = 0;             /* the other operand is H or L itself */
            put(y, get(k));
            xy = keep;
        } else put(y, get(k));
        break;
    case 2: if (k == 6) place(); alu(y, get(k)); break;
    case 3:
        switch (k) {
        case 0: if (cond(y)) z.pc = pop(), z.t += 6; break;
        case 1:
            if (!(y & 1)) { w = pop(); if (y == 6) { z.a = w >> 8; z.f = w; } else rpset(y >> 1, w); }
            else if (y == 1) z.pc = pop();
            else if (y == 3) { swap(&z.b, &z.b2); swap(&z.c, &z.c2); swap(&z.d, &z.d2); swap(&z.e, &z.e2); swap(&z.h, &z.h2); swap(&z.l, &z.l2); }
            else if (y == 5) z.pc = rp(2);
            else z.sp = rp(2);
            break;
        case 2: w = next2(); if (cond(y)) z.pc = w; break;
        case 3:
            if (y == 0) z.pc = next2();
            else if (y == 2) { v = next(); if (z80_out) z80_out(z.a << 8 | v, z.a); }
            else if (y == 3) { v = next(); z.a = z80_in ? z80_in(z.a << 8 | v) : 255; }
            else if (y == 4) { w = rd(z.sp) | rd(z.sp + 1) << 8; wr(z.sp, rp(2) & 255); wr(z.sp + 1, rp(2) >> 8); rpset(2, w); }
            else if (y == 5) { swap(&z.d, &z.h); swap(&z.e, &z.l); }
            else z.iff = y == 7;
            break;
        case 4: w = next2(); if (cond(y)) { push(z.pc); z.pc = w; z.t += 7; } break;
        case 5:
            if (y & 1) { w = next2(); push(z.pc); z.pc = w; }
            else push(y == 6 ? z.a << 8 | z.f : rp(y >> 1));
            break;
        case 6: alu(y, next()); break;
        case 7: push(z.pc); z.pc = y * 8;
        }
    }
}

void z80_interrupt(void)
{
    push(z.pc);
    if (z.im != 2) {
        z.pc = 0x38;
        z.t += 13;
        return;
    }
    z.pc = z.m[z.i << 8 | 255] | z.m[(uint16_t)((z.i << 8 | 255) + 1)] << 8;
    z.t += 19;
}

int z80_call(uint16_t pc, long limit)
{
    push(0x0008);
    z.pc = pc;
    while (z.pc != 0x0008 && limit--)
        z80_step();
    return z.pc == 0x0008;
}
