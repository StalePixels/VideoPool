/* The balls come in along the paths of the original: six ways, and each frame has the
 * next one. A path is a list of commands:
 *     0            the end
 *     1 x y        be here
 *     2 n dx dy    go so far, n times
 *     3 n          wait n turns, and one more */
#include "bank.h"
#include "rules.h"

#define PATHS         0xA0C4        /* six tables of six addresses, then the paths */
#define PATHS_SIZE    0x63E
#define WAYS          6

BANK_ARRAY(uint8_t, paths, PATHS_SIZE);
BANK_ARRAY(uint16_t, at, BALLS);
BANK_ARRAY(uint8_t, waits, BALLS);
BANK_ARRAY(uint8_t, times, BALLS);
static uint8_t ends;

#define WORD(a) (paths[a] | (uint16_t)paths[(a) + 1] << 8)

void rack_start(void)
{
    uint8_t n, way = ((uint8_t)(player.frame - 1) >> 1) % WAYS;
    uint16_t table;

    original_take(PATHS, paths, PATHS_SIZE);
    way <<= 1;
    table = WORD(way) - PATHS;
    for (n = 1; n != BALLS; ++n, table += 2) {
        ball_put(player.ball + n, 0, 0);
        player.ball[n].flags = 0;           /* in the tray until its path begins */
        at[n] = WORD(table) - PATHS;
        waits[n] = times[n] = 0;
    }
    ends = 0;
}

static void path_step(uint8_t n)
{
    ball_t *b = player.ball + n;
    const uint8_t *p = paths + at[n];

    if (waits[n]) {
        --waits[n];
        return;
    }
    for (;;) {
        if (times[n]) {
            b->x += (uint16_t)p[0] << 8;
            b->y += (uint16_t)p[1] << 8;
            b->flags = BALL_ON | BALL_NEW;
            if (!--times[n])
                at[n] += 2;
            return;
        }
        switch (*p) {
        case 1:
            b->x = (uint16_t)p[1] << 8;
            b->y = (uint16_t)p[2] << 8;
            b->flags = BALL_ON | BALL_NEW;
            at[n] += 3;
            return;
        case 2:
            times[n] = p[1];
            at[n] += 2;
            p += 2;
            break;
        case 3:
            waits[n] = p[1];
            at[n] += 2;
            return;
        default:
            ++ends;
            return;
        }
    }
}

/* All must be at their end in the same tick. */
uint8_t rack_tick(void)
{
    uint8_t n;

    ends = 0;
    for (n = 1; n != BALLS; ++n)
        path_step(n);
    return ends != BALLS - 1;
}
