/* The rules on this computer, for run.py. */
#include <stdio.h>
#include <string.h>
#include "rules.h"

static unsigned char tape[65536];

void original_take(uint16_t address, void *to, uint16_t n) { memcpy(to, tape + address, n); }
void host_tape(const unsigned char *from, int n) { memcpy(tape + 0x8000, from, n); }

/* 14 numbers of a ball, as the original has them */
void host_get(int n, int *v)
{
    ball_t *b = player.ball + n;
    v[0] = b->x; v[1] = b->y; v[2] = (uint16_t)b->vx; v[3] = (uint16_t)b->vy;
    v[4] = (uint8_t)b->ax; v[5] = (uint8_t)b->ay; v[6] = b->pocket; v[7] = b->flags;
}
void host_put(int n, const int *v)
{
    ball_t *b = player.ball + n;
    b->x = v[0]; b->y = v[1]; b->vx = v[2]; b->vy = v[3];
    b->ax = v[4]; b->ay = v[5]; b->pocket = v[6]; b->flags = v[7];
}
