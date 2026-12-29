/* The intro: OCP comes in line by line and its letters turn into POOL, then a pen signs.
 * All of it is from the original's data: the lines of the logo, the parts of its letters,
 * the widths of a letter that turns, and the way of the pen. */
#include <stdint.h>
#include <string.h>
#include "game.h"

#define LOGO          0xBA86        /* 37 lines: bit 7 on, the others half the length */
#define LOGO_SIZE     141
#define LOGO_TOP      32
#define LOGO_ROWS     72
#define LOGO_LEFT     8
#define LOGO_W        240
#define TEXT_PRESENTS 0xB936
#define TEXT_NONE     0xB942
#define TEXT_ANY_KEY  0xB94E
#define LETTER_O      0xBB98        /* the parts of a letter: 0 or 1, y, kind. Then 0xFF */
#define LETTER_C      0xBBBD
#define LETTER_P      0xBBDC
#define LETTER_L      0xBBFB
#define WIDTH_IN      0xBC74        /* half the width inside a letter, at 21 angles */
#define WIDTH_OUT     0xBC89
#define TURN          20
#define WORD_VIDEO    0xBD04
#define PEN           0xDA80
#define PEN_X         0x10
#define PEN_Y         0x80

#define PAPER         (FELT + 3)
#define BLACK         HUE(HUE_DARK)

static uint8_t stop;                /* a key is down */

static uint8_t step(void)
{
    tick();
    return stop = any_key();
}

static uint8_t steps(uint16_t n)
{
    while (n--)
        if (step())
            return 1;
    return 0;
}

/* A pixel of the field, at x 0 to 255. */
static uint8_t *pixel(uint8_t x, uint8_t y)
{
    uint16_t at = x + FIELD_X;

    ZXN_WRITE_MMU2(PAGE_L2 + (uint8_t)(at >> 5));
    return SP_PTR(WIN_A | (uint16_t)((uint8_t)at & 31) << 8 | (uint8_t)(y + FIELD_Y));
}

/* Rows of the logo: magenta that gets darker. */
BANK_ARRAY(uint8_t, inks, LOGO_ROWS);

/* ---- the logo comes in ---- */

BANK_ARRAY(uint8_t, logo, LOGO_SIZE);
BANK_ARRAY(uint8_t, line_at, LOGO_ROWS / 2 + 1);      /* where each line is in logo */

static void lines_find(void)
{
    uint8_t n, left, v, at = 0;

    original_take(LOGO, logo, LOGO_SIZE);
    for (n = 0; n != LOGO_ROWS; ++n)
        inks[n] = HUE(HUE_MAGENTA) + n / 9;
    for (n = 0; n != LOGO_ROWS / 2 + 1; ++n) {
        line_at[n] = at;
        for (left = LOGO_W / 2; left; left -= v)
            v = logo[at++] & 127;
    }
}

static void four(int16_t x, uint8_t y, uint8_t index)
{
    uint8_t n;

    for (n = 4; n; --n, ++x)
        if (x >= 0 && x < 256)
            *pixel((uint8_t)x, y) = index;
}

/* A row goes 4 pixels to the right: what is at the ends of its parts changes. */
static void row_slide(uint8_t row, int16_t x)
{
    uint8_t left, v, n, ink = inks[row];
    const uint8_t *at = logo + line_at[(uint8_t)(row + 1) >> 1];

    for (left = LOGO_W / 2; left; left -= n) {
        v = *at++;
        n = v & 127;
        if (v & 128)
            four(x - 4, LOGO_TOP + row, PAPER);
        x += (uint16_t)n << 1;
        if (v & 128)
            four(x - 4, LOGO_TOP + row, ink);
    }
}

/* Each row starts 5 ticks after the one above. */
static uint8_t logo_in(void)
{
    uint16_t t;
    uint8_t row, first = 0;
    int16_t gone;

    lines_find();
    for (t = 1; first != LOGO_ROWS; ++t) {
        for (row = first; row != LOGO_ROWS; ++row) {
            gone = (int16_t)(t - row * 5) * 4;
            if (gone <= 0)
                break;
            row_slide(row, LOGO_LEFT - LOGO_W + gone);
            if (gone == LOGO_W)
                ++first;
        }
        if (step())
            return 1;
    }
    return 0;
}

/* ---- the letters turn ---- */

static const uint8_t bits_room[6] = { 1, 2, 4, 8, 16, 32 };
BANK_TABLE(uint8_t, bits);

#define LETTER_TOP    45            /* 6 parts, with 4 rows of the logo each, and 2 between */

/* A letter around its axis x, at an angle: 0 is its full width, 20 is nothing. */
static void letter_turn(uint16_t parts, uint8_t x, uint8_t angle)
{
    uint8_t in = orig8(WIDTH_IN + angle), out = orig8(WIDTH_OUT + angle);
    uint8_t *p, n, k, kind, dx, from[12], to[12], part[12], count = 0, on;
    const uint8_t *ink;

    for (; orig8(parts) != 0xFF; parts += 3, ++count) {
        part[count] = bits[orig8(parts + 1) >> 3];
        kind = orig8(parts + 2);
        from[count] = kind & 8 ? in : 0;
        to[count] = kind & 12 ? out : in;
        if (!(kind & 2)) {                  /* the left half: from 128 down */
            from[count] |= 128;
            to[count] |= 128;
        }
    }
    for (dx = 0; dx != 48; ++dx) {
        on = 0;
        n = dx < 24 ? 128 | (23 - dx) : dx - 24;        /* how far from the axis */
        for (k = 0; k != count; ++k)
            if ((n & 128) == (from[k] & 128) && n >= from[k] && n < to[k])
                on |= part[k];
        p = pixel(x - 23 + dx, LETTER_TOP);     /* the axis is between x and x + 1 */
        ink = inks + (LETTER_TOP - LOGO_TOP);
        for (k = 6; k; --k, on >>= 1) {
            if (on & 1) {
                p[0] = p[1] = p[4] = p[5] = PAPER;
            } else {
                p[0] = ink[0];
                p[1] = ink[1];
                p[4] = ink[4];
                p[5] = ink[5];
            }
            p += 8;
            ink += 8;
        }
    }
}

static uint8_t letters_turn(void)
{
    uint8_t angle;

    for (angle = 1; angle <= TURN; ++angle) {
        letter_turn(LETTER_O, 0x3F, angle);
        letter_turn(LETTER_C, 0x7F, angle);
        letter_turn(LETTER_P, 0xBF, angle);
        if (steps(angle & 3 ? 2 : 1))
            return 1;
    }
    for (angle = TURN; angle--; ) {
        letter_turn(LETTER_P, 0x29, angle);
        letter_turn(LETTER_O, 0x65, angle);
        letter_turn(LETTER_O, 0xA1, angle);
        letter_turn(LETTER_L, 0xDD, angle);
        if (steps(angle & 1 ? 2 : 3))
            return 1;
    }
    return 0;
}

static const uint8_t halves_room[8] = { 128, 64, 32, 16, 8, 4, 2, 1 };
BANK_TABLE(uint8_t, halves);

/* The small word comes out of the left side of each of its letters. */
static uint8_t video_in(void)
{
    uint8_t shift, n, col, row, g[8], x, bit, *p;

    for (shift = 14; ; shift -= 2) {
        for (n = 0; n != 5; ++n) {
            original_take(0xDEF4 + ((uint16_t)(uint8_t)(orig8(WORD_VIDEO + n) - 'a') << 3), g, 8);
            for (col = shift; col != 16; ++col) {
                x = 8 + n * 24 + col - shift;
                p = pixel(x, 0x18);
                bit = halves[col >> 1];
                for (row = 0; row != 8; ++row)
                    p[row] = g[row] & bit ? BLACK : PAPER;
            }
        }
        if (steps(3))
            return 1;
        if (!shift)
            return 0;
    }
}

/* ---- the pen ---- */

static int8_t way(uint8_t bits) { return bits & 2 ? (int8_t)bits - 4 : (int8_t)bits; }

/* A byte of the way: two bits for y, two for x, and how many steps. With no direction it
 * is a command: 0 the end, 1 the pen is up, 2 it is down, 3 a dot at x y from here. */
static uint8_t pen_write(void)
{
    uint16_t at = PEN;
    uint8_t v, n, writes = 0;
    int8_t dx, dy;

    pen_x = PEN_X;
    pen_y = PEN_Y;
    show_pen = 1;
    for (;;) {
        v = orig8(at++);
        if (v >> 4) {
            dy = way(v >> 6);
            dx = way(v >> 4 & 3);
            for (n = v & 15; n; --n) {
                if (step())
                    return 1;
                if (writes)
                    *pixel(pen_x, pen_y - 1) = BLACK;
                pen_x += dx;
                pen_y += dy;
            }
        } else if (!v)
            break;
        else if (v == 3) {
            *pixel(pen_x + orig8(at), pen_y + orig8(at + 1)) = BLACK;
            at += 2;
        } else
            writes = v == 2;
    }
    return 0;
}

void *front_intro(void)
{
    static uint8_t flags;           /* not at the first time */

    show_balls = show_aim = 0;
    do {
        stop = 0;
        show_pen = 0;
        scene_draw(SCENE(SCENE_FRAME, LIGHT_PAPER));
        if (logo_in())
            break;
        text(TEXT_PRESENTS);
        if (steps(75))
            break;
        box_restore(FIELD_X + 96, (uint8_t)(FIELD_Y + 128), 64, 8);
        if (letters_turn() || video_in() || steps(50) || pen_write() || steps(25))
            break;
        text(TEXT_ANY_KEY);
        if (steps(500))
            break;
        if (flags) {
            show_pen = 0;
            fame_show();
            if (steps(500))
                break;
        }
    } while (1);
    flags = 1;
    show_pen = 0;
    return 0;
}
