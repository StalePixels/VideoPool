/* The balls: how they roll, meet, turn back at the cushions and go into the pockets.
 *
 * A place is in 1/256 pixel, and a rule looks at whole pixels. A ball that is too deep
 * in something goes back along its way, less than a pixel at a time, until the
 * original's tables say that it only touches. */
#include <string.h>
#include "bank.h"
#include "rules.h"

#define TABLES        0xDBFA        /* four tables, one after the other */
#define TABLES_SIZE   0x3FA
#define MEET          0x000         /* 16 x 16: distance of two balls */
#define CORNER        0x100         /* 8 x 8: distance from the point of a cushion */
#define FRICTION      0x140         /* 16 x 16: both speeds */
#define SHARE         0x240         /* 6 bytes for each way that two balls touch */
#define DEEP          0x80          /* in MEET and CORNER */

BANK_ARRAY(uint8_t, tables, TABLES_SIZE);
uint8_t spin;                       /* the ball that gets its friction again */
static uint8_t meetings;            /* in this pass */
static uint8_t channel;             /* half the width of the way into a corner pocket */
static uint8_t went_back;

void tables_take(void)
{
    original_take(TABLES, tables, TABLES_SIZE);
    shots_take();
}

#define PX(b) ((uint8_t)((b)->x >> 8))
#define PY(b) ((uint8_t)((b)->y >> 8))
#define PIXELS(n) ((uint16_t)(n) << 8)

static uint8_t apart(uint8_t a, uint8_t b) { return a > b ? a - b : b - a; }

/* a x b / 256, rounded, with the sign of b. a is 0 to 256. */
static int16_t part(uint16_t a, int16_t b)
{
    uint16_t m;
    uint8_t w = (uint8_t)a;

    if (a & 256)
        return b;
    m = b < 0 ? 0 - (uint16_t)b : (uint16_t)b;
    m = (uint16_t)w * (uint8_t)(m >> 8) + (((uint16_t)w * (uint8_t)m + 128) >> 8);
    return b < 0 ? (int16_t)(0 - m) : (int16_t)m;
}

/* Back along the way that it came, less than a pixel. */
static void back(ball_t *b)
{
    int16_t dx = b->vx, dy = b->vy;

    while (dx > 255 || dx < -255 || dy > 255 || dy < -255) {
        dx >>= 1;
        dy >>= 1;
    }
    b->x -= dx;
    b->y -= dy;
}

static void friction(ball_t *b)
{
    uint16_t x = b->vx < 0 ? 0 - (uint16_t)b->vx : (uint16_t)b->vx;
    uint16_t y = b->vy < 0 ? 0 - (uint16_t)b->vy : (uint16_t)b->vy;
    uint8_t n = 8, f;

    while (n && !((x | y) & 0x0800)) {
        x <<= 1;
        y <<= 1;
        --n;
    }
    f = tables[FRICTION + (uint8_t)((uint8_t)(y >> 8) * 16 + (uint8_t)(x >> 8))];
    b->ax = f & 15;
    b->ay = f >> 4;
    if (b->vx >= 0)
        b->ax = -b->ax;
    if (b->vy >= 0)
        b->ay = -b->ay;
}

/* ---- two balls ---- */

static uint8_t meet_way;            /* bit 1: b is left of the other. Bit 0: above it */

static uint8_t meet_at(const ball_t *b, const ball_t *o)
{
    meet_way = (PX(b) < PX(o)) << 1 | (PY(b) < PY(o));
    return tables[MEET + (uint8_t)((uint8_t)(apart(PY(b), PY(o)) << 4) + apart(PX(b), PX(o)))];
}

static void balls_meet(ball_t *b)
{
    ball_t *o = player.ball, *met = 0;
    const uint8_t *share;
    uint8_t n, t, way;
    int16_t dx, dy, xx, yx, xy, yy;

    share = 0;
    way = 0;
    for (n = BALLS; n; --n, ++o) {
        if (!(o->flags & BALL_ON) || apart(PX(b), PX(o)) > 15 || apart(PY(b), PY(o)) > 15 ||
            (PX(b) == PX(o) && PY(b) == PY(o)))
            continue;
        if (!((t = meet_at(b, o)) & DEEP))
            continue;
        do
            back(b);
        while ((t = meet_at(b, o)) & DEEP);
        share = tables + SHARE + (uint8_t)((uint8_t)(t - 1) * 6);
        way = meet_way;
        met = o;
    }
    if (!met)
        return;
    if (!((way >> 1 ^ (b->vx < 0)) & 1) && !((way ^ (b->vy < 0)) & 1)) {
        b->x = (b->x & 0xFF00) | 0x80;      /* they go apart already */
        b->y = (b->y & 0xFF00) | 0x80;
        return;
    }
    dx = met->vx - b->vx;
    dy = met->vy - b->vy;
    xx = part(share[0] | (uint16_t)share[1] << 8, dx);
    yx = part(share[4] | (uint16_t)share[5] << 8, dx);
    xy = part(share[4] | (uint16_t)share[5] << 8, dy);
    yy = part(share[2] | (uint16_t)share[3] << 8, dy);
    if (way == 1 || way == 2) {
        xy = -xy;
        yx = -yx;
    }
    b->vx += xx + xy;
    b->vy += yy + yx;
    met->vx -= xx + xy;
    met->vy -= yy + yx;
    met->flags |= BALL_MOVES;
    struck = 1;
    touched = TOUCH_BALL;
    meetings += 2;
    friction(b);
    friction(met);
    b->x = (b->x & 0xFF00) | 0x80;
    b->y = (b->y & 0xFF00) | 0x80;
}

/* ---- the cushions ---- */

#define HIGH_HALF(v) ((v) & 0x8000 ? 0xFF : 0)

static void cushion(void)
{
    touched = TOUCH_CUSHION;
    ++meetings;
}

static void turn_x(ball_t *b)
{
    b->vx = -b->vx;
    b->ax = -b->ax;
    b->x = (b->x & 0xFF00) | HIGH_HALF(b->x);
    cushion();
}

static void turn_y(ball_t *b)
{
    b->vy = -b->vy;
    b->ay = -b->ay;
    b->y = (b->y & 0xFF00) | HIGH_HALF(b->y);
    cushion();
}

/* A cushion at 45 degrees. sx and sy are 0 or 0xFF, or a place on that side: when they
 * agree the speeds change places with their signs turned. */
static void turn_both(ball_t *b, uint8_t sx, uint8_t sy)
{
    int16_t vx = b->vx, vy = b->vy;
    int8_t ax = b->ax, ay = b->ay;

    if (!((sx ^ sy) & 0x80)) {
        vx = -vx;
        vy = -vy;
        ax = -ax;
        ay = -ay;
    }
    b->vx = vy;
    b->vy = vx;
    b->ax = ay;
    b->ay = ax;
    cushion();
}

/* The way into a corner pocket. d is how far the ball is from the line of its side, and
 * near says that d is below 0. Returns 1 when the ball went back and the cushions have
 * to look again. */
static uint8_t corner_way(ball_t *b, uint8_t sx, uint8_t sy, uint8_t d, uint8_t near)
{
    uint8_t x, y;
    uint16_t mx, my;

    if (near) {
        d = -d;
        sx = ~sx;
        sy = ~sy;
    }
    if (d != channel && d != channel + 1) {
        if (d < channel) {
            if (!went_back)
                return 0;
        } else {
            went_back = 1;
            back(b);
            return 1;
        }
    }
    x = (sx ^ (uint8_t)((uint16_t)b->vx >> 8)) & 0x80;
    y = (sy ^ (uint8_t)((uint16_t)b->vy >> 8)) & 0x80;
    if (x != y) {
        mx = b->vx < 0 ? 0 - (uint16_t)b->vx : (uint16_t)b->vx;
        my = b->vy < 0 ? 0 - (uint16_t)b->vy : (uint16_t)b->vy;
        if (x ? mx <= my : my <= mx)
            x = 0;
        else
            x = 0x80;
    }
    if (x) {
        b->x = (b->x & 0xFF00) | sx;
        b->y = (b->y & 0xFF00) | sy;
        turn_both(b, sx, sy);
    } else {
        b->x = (b->x & 0xFF00) | (uint8_t)~sx;
        b->y = (b->y & 0xFF00) | (uint8_t)~sy;
    }
    return 0;
}

/* The round point of a cushion, with its centre at cx, cy. */
static void corner_point(ball_t *b, uint8_t cx, uint8_t cy)
{
    uint8_t dx = apart(PX(b), cx), dy, t;

    if (dx >= 8)
        return;
    dy = apart(PY(b), cy);
    if (dy >= 8 || (dx == dy && dx >= 5))
        return;
    t = tables[CORNER + (uint8_t)(dy * 8 + dx)];
    if (!t)
        return;
    while (t & DEEP) {
        back(b);
        t = tables[CORNER + (uint8_t)(apart(PY(b), cy) * 8 + apart(PX(b), cx))];
    }
    dx = (cx ^ (uint8_t)((uint16_t)b->vx >> 8)) & 0x80;     /* it goes to the point */
    dy = (cy ^ (uint8_t)((uint16_t)b->vy >> 8)) & 0x80;
    if (dx && dy) {
        b->x = (b->x & 0xFF00) | HIGH_HALF(b->x);
        b->y = (b->y & 0xFF00) | HIGH_HALF(b->y);
        turn_both(b, cx, cy);
    } else if (dy)
        turn_y(b);
    else if (dx)
        turn_x(b);
}

#define SIDE_LEFT     17
#define SIDE_RIGHT    239
#define SIDE_TOP      65
#define SIDE_BOTTOM   167

static void cushions(ball_t *b)
{
    uint8_t x, y, d, cx, side, low, large = large_pockets, margin = large ? 4 : 0;
    uint16_t sum;

    channel = large ? 6 : 2;
    went_back = 0;
    for (;;) {
        x = PX(b);
        y = PY(b);
        if (x >= SIDE_LEFT && x < SIDE_RIGHT) {
            if (y >= SIDE_TOP && y < SIDE_BOTTOM)
                return;
            low = y >= SIDE_TOP;
again:
            /* the cushions above and below, with the way into the middle pocket */
            x = PX(b);
            y = PY(b);
            if (x >= 19 + margin && x < 236 - margin) {
                if (x >= (large ? 122 : 125) && x < (large ? 134 : 131))
                    return;
                side = x >= 128;
                if (side) {
                    cx = large ? 140 : 137;
                    d = x < (uint8_t)(cx + 1);
                } else {
                    cx = large ? 115 : 118;
                    d = x >= cx;
                }
                if (d) {                    /* in the way */
                    if (low ? y < 173 : y >= 58)
                        corner_point(b, cx, low ? 173 : 58);
                    else {
                        b->x = side ? PIXELS(large ? 133 : 130) | 0xFF : PIXELS(large ? 122 : 125);
                        turn_x(b);
                    }
                    return;
                }
                if (low ? y >= 174 : y < 57) {
                    b->x = PIXELS(cx) | (uint8_t)b->x;
                    b->y = PIXELS(low ? 173 : 58) | (uint8_t)b->y;
                    corner_point(b, cx, low ? 173 : 58);
                    return;
                }
                if (low ? y < SIDE_BOTTOM : y >= SIDE_TOP) {
                    turn_y(b);
                    return;
                }
                back(b);
                goto again;
            }
            side = x >= 128;
        } else
            side = x >= SIDE_RIGHT;
        /* the cushions at the sides, with the ways into the corner pockets */
        for (;;) {
            x = PX(b);
            y = PY(b);
            if (y >= 164 - margin || y < 67 + margin)
                break;
            if (side ? x < SIDE_RIGHT : x >= SIDE_LEFT) {
                turn_x(b);
                return;
            }
            back(b);
        }
        d = y < 128 ? y - 48 : 183 - y;
        if (side) {
            sum = (uint16_t)(uint8_t)(d + 1) + x;
            d = (uint8_t)sum;
            cx = sum < 256;
        } else {
            cx = d < x;
            d -= x;
        }
        if (!corner_way(b, side ? 0xFF : 0, y < 128 ? 0xFF : 0, d, cx))
            return;
    }
}

/* ---- the pockets ---- */

static uint8_t between(uint8_t v, uint8_t low, uint8_t high) { return v < low ? low : v < high ? v : high; }

static void potted(uint8_t n, ball_t *b)
{
    uint8_t x = PX(b), y = PY(b), p, i;
    uint8_t large = large_pockets;

    if (x < 64)
        x = between(x, 8, large ? 15 : 11);
    else if (x < 192)
        x = large ? between(x, 122, 133) : between(x, 125, 130);
    else
        x = between(x, large ? 240 : 244, 247);
    y = y < 115 ? between(y, 56, large ? 63 : 59) : between(y, large ? 168 : 172, 175);
    p = x < 64 ? 1 : x < 192 ? 2 : 3;
    b->x = PIXELS(x);
    b->y = PIXELS(y);
    if (y & 0x80)
        p = 7 - p;
    b->pocket = p;
    b->flags = (b->flags | BALL_POTTED | BALL_NEW) & ~BALL_MOVES;
    touched = TOUCH_POCKET;
    if (!n || foul || !(player.ball[0].flags & BALL_ON) || !variation)
        return;
    if (variation == 1) {
        for (i = 1; i != n; ++i)
            if ((player.ball[i].flags & (BALL_ON | BALL_POTTED)) == BALL_ON)
                foul = FOUL_ORDER;
    } else if (pocket_value(p) != n)
        foul = FOUL_POCKET;
}

/* ---- a tick ---- */

static uint16_t moved(uint16_t from, int16_t by, uint16_t low, uint16_t high)
{
    uint16_t to = from + by;

    if (by >= 0)
        return to < from || to >= high ? high : to;
    return to >= from || to < low ? low : to;
}

/* The friction stops a speed at 0. */
static int16_t slower(int16_t v, int8_t a)
{
    int16_t to = v + a;

    if (!a)
        return v;
    if (v < 0)
        return a < 0 || to >= 0 ? 0 : to;
    return a >= 0 || to < 0 ? 0 : to;
}

void ball_move(uint8_t n)
{
    ball_t *b = player.ball + n;
    uint8_t x, y;

    if ((uint8_t)(spin + n) == BALLS - 1)
        friction(b);
    b->x = moved(b->x, b->vx, PIXELS(7), PIXELS(0xF8));
    b->y = moved(b->y, b->vy, PIXELS(0x37), PIXELS(0xB0));
    b->flags &= ~BALL_NEW;
    balls_meet(b);
    x = PX(b);
    y = PY(b);
    if (x < 8 || x >= 248 || y < 56 || y >= 176)
        potted(n, b);
    else
        cushions(b);
    b->vx = slower(b->vx, b->ax);
    b->vy = slower(b->vy, b->ay);
    if (!b->vx && !b->vy)
        b->flags &= ~BALL_MOVES;
    b->flags |= BALL_NEW;
}

void balls_move(void)
{
    uint8_t n;

    do {
        meetings = 0;
        for (n = 0; n != BALLS; ++n)
            if ((player.ball[n].flags & (BALL_ON | BALL_MOVES | BALL_POTTED)) == (BALL_ON | BALL_MOVES))
                ball_move(n);
        if (++spin == BALLS)
            spin = 0;
    } while (meetings >= 7);
}

void balls_still(void)
{
    ball_t *b = player.ball;
    uint8_t n;

    for (n = BALLS; n; --n, ++b) {
        b->vx = b->vy = 0;
        b->ax = b->ay = 0;
        b->pocket = 0;
        b->flags &= BALL_ON;
    }
}

void ball_put(ball_t *b, uint8_t x, uint8_t y)
{
    memset(b, 0, sizeof *b);
    b->x = PIXELS(x);
    b->y = PIXELS(y);
    b->flags = BALL_ON;
}

/* ---- the shot ---- */

/* a x b, 64 bits as two of 32 */
static uint32_t wide_high, wide_low;

static void wide(uint32_t a, uint32_t b)
{
    uint32_t al = a & 0xFFFF, ah = a >> 16, bl = b & 0xFFFF, bh = b >> 16;
    uint32_t low = al * bl, mid = ah * bl + (low >> 16), mid2 = al * bh + (mid & 0xFFFF);

    wide_low = mid2 << 16 | (low & 0xFFFF);
    wide_high = ah * bh + (mid >> 16) + (mid2 >> 16);
}

/* strength x d / sqrt(square), to the nearest: the largest v with
 * (2v - 1) sqrt(square) <= 2 x strength x d. */
static int16_t along(uint16_t strength, int16_t d, uint32_t square)
{
    uint32_t want, want_high, want_low, twice;
    uint16_t v = 0, bit;

    twice = (uint32_t)strength * (uint16_t)(d < 0 ? -d : d) * 2;
    wide(twice, twice);
    want_high = wide_high;
    want_low = wide_low;
    for (bit = 1024; bit; bit >>= 1) {
        want = (uint32_t)(v + bit) * 2 - 1;
        want *= want;
        wide(want, square);
        if (wide_high < want_high || (wide_high == want_high && wide_low <= want_low))
            v += bit;
    }
    return d < 0 ? -(int16_t)v : (int16_t)v;
}

void shot_start(void)
{
    ball_t *b = player.ball;
    int16_t dx = (int16_t)aim_x - PX(b), dy = (int16_t)aim_y - PY(b);
    uint32_t square = (uint32_t)((int32_t)dx * dx) + (uint32_t)((int32_t)dy * dy);
    uint16_t strength = (uint16_t)(power < 128 ? power : POWER_MOST) << 4;

    struck = 0;
    foul = FOUL_NONE;
    touched = TOUCH_NONE;
    spin = 0;
    balls_still();
    b->vx = along(strength, dx, square);
    b->vy = along(strength, dy, square);
    b->flags |= BALL_MOVES;
    friction(b);
}
