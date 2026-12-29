#ifndef Z80_H
#define Z80_H
#include <stdint.h>
typedef struct {
    uint8_t a, f, b, c, d, e, h, l, a2, f2, b2, c2, d2, e2, h2, l2;
    uint16_t ix, iy, sp, pc;
    uint8_t i, iff, halt, im, r;
    long long t;                /* T-states */
    uint8_t m[65536];
} z80_t;
extern z80_t z;
extern uint8_t (*z80_in)(uint16_t port);
extern void (*z80_out)(uint16_t port, uint8_t v);
extern int z80_contended;     /* count the ULA's waits too */
void z80_step(void);
void z80_interrupt(void);   /* mode 1, or 2 with vector FF */
int z80_call(uint16_t pc, long limit);      /* 0: it did not come back */
#endif
