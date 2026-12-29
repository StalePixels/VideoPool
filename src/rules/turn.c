/* A turn: the aim, the power, the end of a shot, and what a player has. */
#include <string.h>
#include "bank.h"
#include "rules.h"

#define ROUND_RIGHT   249           /* the way round, from the left end of the top */
#define ROUND_BOTTOM  378
#define ROUND_LEFT    627
#define ROUND         756
#define AIM_TICKS     10            /* from one speed to the next */
#define AIM_SPEEDS    6

static uint8_t aim_wait, aim_keys;

/* ---- the aim ---- */

/* random is a number of the machine: the aim starts in the middle, or a pixel off. */
void aim_start(uint8_t random)
{
    aim_x = AIM_RIGHT;
    aim_y = 0x73;
    if (random & 0x40)
        aim_y += random & 1 ? 1 : -1;
    aim_speed = 0;
    aim_keys = 0;
    power = 0;
}

/* The key says a direction on the screen, and the side where the aim is says which way
 * round that is. A key that stays down makes it faster. */
void aim_tick(uint8_t keys)
{
    int8_t way;

    if (keys != aim_keys) {
        aim_keys = keys;
        if (keys & KEY_RIGHT)
            way = aim_y < 0x72 ? 1 : -1;
        else if (keys & KEY_LEFT)
            way = aim_y >= 0x72 ? 1 : -1;
        else if (keys & KEY_UP)
            way = aim_x < 0x80 ? 1 : -1;
        else if (keys & KEY_DOWN)
            way = aim_x >= 0x80 ? 1 : -1;
        else {
            aim_speed = 0;
            return;
        }
        if (!aim_speed || (aim_speed ^ way) < 0) {
            aim_speed = way;
            aim_wait = AIM_TICKS;
            return;
        }
    }
    if (!aim_speed || --aim_wait)
        return;
    aim_wait = AIM_TICKS;
    if (aim_speed > 0 && aim_speed < AIM_SPEEDS)
        ++aim_speed;
    else if (aim_speed < 0 && aim_speed > -AIM_SPEEDS)
        --aim_speed;
}

void aim_step(void)
{
    int16_t at;

    if (!aim_speed)
        return;
    if (aim_y == AIM_TOP)
        at = aim_x - AIM_LEFT;
    else if (aim_y == AIM_BOTTOM)
        at = ROUND_BOTTOM + (AIM_RIGHT - aim_x);
    else if (aim_x == AIM_RIGHT)
        at = ROUND_RIGHT + (aim_y - AIM_TOP);
    else
        at = ROUND_LEFT + (AIM_BOTTOM - aim_y);
    at += aim_speed;
    if (at < 0)
        at += ROUND;
    else if (at >= ROUND)
        at -= ROUND;
    if (at >= ROUND_LEFT) {
        aim_x = AIM_LEFT;
        aim_y = AIM_BOTTOM - (uint8_t)(at - ROUND_LEFT);
    } else if (at >= ROUND_BOTTOM) {
        aim_x = AIM_RIGHT - (uint8_t)(at - ROUND_BOTTOM);
        aim_y = AIM_BOTTOM;
    } else if (at >= ROUND_RIGHT) {
        aim_x = AIM_RIGHT;
        aim_y = AIM_TOP + (uint8_t)(at - ROUND_RIGHT);
    } else {
        aim_x = AIM_LEFT + (uint8_t)at;
        aim_y = AIM_TOP;
    }
}

/* The power grows while the key is down, starts again after the most, and the ball goes
 * when the key comes up. */
uint8_t power_tick(uint8_t keys)
{
    if (!(keys & KEY_FIRE))
        return power != 0;
    power += 2;
    if (power >= POWER_END)
        power = 0;
    return 0;
}

/* ---- the end of a shot ---- */

void balls_shown(void)
{
    ball_t *b = player.ball;
    uint8_t n;

    for (n = BALLS; n; --n, ++b) {
        if ((b->flags & (BALL_ON | BALL_NEW)) != (BALL_ON | BALL_NEW))
            continue;
        b->flags &= ~BALL_NEW;
        if (b->flags & BALL_POTTED)
            b->flags = 0;
    }
}

uint8_t balls_left(void)
{
    uint8_t n, left = 0;

    for (n = 1; n != BALLS; ++n)
        if (player.ball[n].flags & BALL_ON)
            ++left;
    return left;
}

/* The last ball in ends the shot, wherever the cue ball is. */
uint8_t shot_over(void)
{
    uint8_t n;

    if (!balls_left())
        return 1;
    for (n = 0; n != BALLS; ++n)
        if (player.ball[n].flags & (BALL_MOVES | BALL_POTTED | BALL_NEW))
            return 0;
    return 1;
}

/* ---- what a player has ---- */

#define SHOTS         0x9C05        /* + the frame: its shots, for frames 1 to 9 */
BANK_ARRAY(uint8_t, frame_shots, 10);

void shots_take(void) { original_take(SHOTS, frame_shots, 10); }

uint8_t shots_of(uint8_t frame)
{
    uint8_t n = frame < 10 ? frame_shots[frame] : 2;

    return variation ? n + variation + 1 : n;
}

void frame_next(void)
{
    if (player.frame < 99)
        ++player.frame;
    player.turn = player.turn ? player.turn - 1 : 5;
    shots = shots_of(player.frame);
}

void player_new(player_t *p)
{
    memset(p, 0, sizeof *p);
    p->frame = 1;
    p->cues = 3;
}

void players_swap(void)
{
    uint8_t *a = (uint8_t *)&player, *b = (uint8_t *)&other, n, v;

    for (n = sizeof player; n; --n, ++a, ++b) {
        v = *a;
        *a = *b;
        *b = v;
    }
}

/* After a new rack. The original takes the fraction of the place from the machine. */
void cue_spot(void *fraction)
{
    ball_put(player.ball, 0x28, 0x73);
    player.ball[0].x |= (uint8_t)(uint16_t)fraction;
    player.ball[0].y |= (uint8_t)(uint16_t)fraction;
}

/* The cue ball comes back at its spot, or to the right of a ball that is there. */
void cue_place(void)
{
    ball_t *b;
    uint8_t x = 0x28, y = 0x73, n, dx, dy;

again:
    for (n = 1, b = player.ball + 1; n != BALLS; ++n, ++b) {
        if (!(b->flags & BALL_ON))
            continue;
        dx = (uint8_t)(b->x >> 8);
        dx = dx > x ? dx - x : x - dx;
        dy = (uint8_t)(b->y >> 8);
        dy = dy > y ? dy - y : y - dy;
        if (dx < 16 && dy < 16 && ++x < 0xC8)
            goto again;
    }
    ball_put(player.ball, x, y);
}
