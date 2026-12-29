/* A 48K Spectrum around the Z80, for original.py: the keyboard, the Kempston port,
 * the speaker and the interrupt of each frame. */
#include <string.h>
#include "z80.h"

#define FRAME_T 69888

uint8_t rig_keys[8], rig_kempston;      /* half rows from CAPS to SPACE, 1 = pressed */
long long rig_edge[1 << 20];            /* the time of each change of the speaker */
int rig_edges;
int rig_watch = -1;                     /* an address; its visits are counted */
int rig_visits;
int rig_random = -1;                    /* what LD A,R gives, or -1 for R itself */
long long rig_lost;                     /* interrupts that came with DI */
static uint8_t speaker;
static long long due;

static uint8_t in(uint16_t port)
{
    uint8_t v = 0, n;

    if ((port & 0xFF) == 0x1F)
        return rig_kempston;
    if (port & 1)
        return 0xFF;
    for (n = 0; n != 8; ++n)
        if (!(port >> (8 + n) & 1))
            v |= rig_keys[n];
    return (uint8_t)~v & 0xBF;
}

static void out(uint16_t port, uint8_t v)
{
    if (port & 1)
        return;
    v &= 16;
    if (v != speaker && rig_edges < (int)(sizeof rig_edge / sizeof *rig_edge))
        rig_edge[rig_edges++] = z.t;
    speaker = v;
}

z80_t *rig_state(void) { return &z; }
uint8_t *rig_mem(void) { return z.m; }
long long rig_time(void) { return z.t; }

void rig_reset(const uint8_t *rom)
{
    memset(&z, 0, sizeof z);
    memcpy(z.m, rom, 16384);
    z80_in = in;
    z80_out = out;
    z80_contended = 1;
    due = FRAME_T;
    rig_edges = 0;
    rig_lost = 0;
}

/* Runs to PC stop or for so many T-states. Returns 1 at stop. */
int rig_run(int stop, long long limit)
{
    long long end = z.t + limit;

    while (z.t < end) {
        if (z.t >= due) {
            due += FRAME_T;
            if (z.iff) {
                z.iff = 0;
                z.halt = 0;
                z80_interrupt();
            } else
                ++rig_lost;
        }
        if (z.halt) {
            z.t += 4 * ((due - z.t + 3) / 4);
            continue;
        }
        z80_step();
        if (z.pc == rig_watch)
            ++rig_visits;
        if (z.pc == stop)
            return 1;
    }
    return 0;
}

void rig_go(int pc, int sp) { z.pc = (uint16_t)pc; z.sp = (uint16_t)sp; z.halt = 0; }
int rig_pc(void) { return z.pc; }
int rig_call(int pc, long limit) { return z80_call((uint16_t)pc, limit); }
void rig_ix(int v) { z.ix = (uint16_t)v; }
