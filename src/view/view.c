/* The sprites, and the panel of a game. */
#include <stdint.h>
#include <string.h>
#include <arch/zxn.h>

#include "layer2/layer2.h"
#include "palette/palette.h"
#include "sprite/sprite.h"
#include "game.h"

#define PART_SPRITES  4             /* of data/scenes.bin */
#define PATTERN_BALL  0             /* 7 */
#define PATTERN_SHADOW 7            /* then the aim, and 16 of the pen */
#define PATTERN_AIM   8
#define PATTERN_PEN   9

/* Texts of the original's table */
#define TEXT_ONE_UP   0x969D
#define TEXT_NO_ONE   0x96A4
#define TEXT_TWO_UP   0x96AB
#define TEXT_HI       0x96B9
#define TEXT_FRAME    0x96D4
#define TEXT_SHOTS    0x96DD

#define RED_ON_WHITE  0x3A
#define BLUE_ON_WHITE 0x39

BANK_ARRAY(uint8_t, pattern, 256);

static uint8_t *put;

static void sprite(uint16_t x, uint8_t y, uint8_t n)
{
    *put++ = (uint8_t)x;
    *put++ = y;
    *put++ = (uint8_t)(x >> 8);
    *put++ = 0xC0 | n;
    *put++ = 0;
}

/* The nearest first: sprite 0 is on top. */
void *view_sprites(void)
{
    ball_t *b;
    uint8_t n, x, y;

    put = sprite_bytes;
    if (show_aim)
        sprite(FIELD_X - 7 + aim_x, FIELD_Y - 7 + aim_y, PATTERN_AIM);
    if (show_pen)
        for (y = 0; y != 4; ++y)
            for (x = 0; x != 4; ++x) {
                if (x > y + 1 || y > x + 1 || pen_y + (y << 4) > 255 - FIELD_Y)
                    continue;
                sprite(FIELD_X + pen_x + (x << 4), FIELD_Y + pen_y + (y << 4), PATTERN_PEN + (y << 2) + x);
            }
    if (show_balls) {
        for (n = 0, b = player.ball; n != BALLS; ++n, ++b)
            if (b->flags & BALL_ON)
                sprite(FIELD_X - 7 + (uint8_t)(b->x >> 8), FIELD_Y - 7 + (uint8_t)(b->y >> 8), PATTERN_BALL + n);
            else if (n && !message_on)
                sprite(FIELD_X + (n - 1) * 24, FIELD_Y + 20, PATTERN_BALL + n);
        for (n = 0; show_cues && !message_on && (int8_t)n < player.cues; ++n)
            sprite(FIELD_X + 160 + n * 24, FIELD_Y + 20, PATTERN_BALL);
        for (n = 0, b = player.ball; n != BALLS; ++n, ++b)
            if (b->flags & BALL_ON)
                sprite(FIELD_X - 5 + (uint8_t)(b->x >> 8), FIELD_Y - 5 + (uint8_t)(b->y >> 8), PATTERN_SHADOW);
    }
    while (put != sprite_bytes + SPRITES * 5) {
        put[3] = 0x40;                  /* off, with its fifth byte */
        put += 5;
    }
    return 0;
}

void *view_start(void)
{
    uint8_t n, i, page;
    uint8_t *to;
    uint16_t at;

    for (n = 0; n != BALLS; ++n) {      /* 24 x 16, with nothing in the last 8 columns */
        pic_get(PIC_BALLS_BALL0 + n, &picture_at);
        ZXN_WRITE_MMU3(picture_at.page);
        for (i = 0, to = pattern; i != 16; ++i, to += 16)
            memcpy(to, SP_PTR(WIN_B) + picture_at.off + (uint16_t)i * 24, 16);
        sp_spr_8bpp_pattern_upload(PATTERN_BALL + n, 1, pattern);
    }
    ZXN_WRITE_MMU3(PAGE_SCENES);
    at = *(const uint16_t *)SP_PTR(WIN_B + PART_SPRITES * 4);
    page = PAGE_SCENES + (uint8_t)*(const uint16_t *)SP_PTR(WIN_B + PART_SPRITES * 4 + 2) * 8 + (uint8_t)(at >> 13);
    at &= 0x1FFF;
    for (n = 0; n != 18; ++n) {
        for (to = pattern, i = 0; ; ++at, ++to) {
            if (at == 0x2000) {
                at = 0;
                ++page;
            }
            ZXN_WRITE_MMU3(page);
            *to = *SP_PTR(WIN_B + at);
            if (++i == 0)
                break;
        }
        ++at;
        sp_spr_8bpp_pattern_upload(PATTERN_SHADOW + n, 1, pattern);
    }
    ZXN_WRITE_MMU3(11);                 /* a read of the card needs it */
    load_palette(SET_BALLS, RPC_SELECT_SPRITES_PALETTE_0);
    sp_spr_transparency_set(PIC_TRANSPARENT);
    sp_spr_layers_set(RSLS_SPRITES_VISIBLE | RSLS_SPRITES_OVER_BORDER | RSLS_LAYER_PRIORITY_SLU | 0x40);
    view_sprites();
    return 0;
}

/* ---- the panel ---- */

static void score_put(uint8_t col, uint16_t score)
{
    char s[6];
    uint8_t n = digits(score, s), i;

    for (i = 5; i--; )
        s[i] = n ? s[--n] : '0';
    s[5] = '0';
    text_put(0, col, RED_ON_WHITE, s, 6);
}

/* These are in a bank and call main memory, which calls this bank again. */
void *view_scores(void)
{
    score_put(3, who ? other.score : player.score);
    score_put(26, who ? player.score : other.score);
    score_put(14, best);
    return 0;
}

static const uint16_t plate_x_room[3] = { 53, 179, 253 };
BANK_TABLE(uint16_t, plate_x);

/* The value of each pocket is on the rail beside it. */
void *view_values(void)
{
    uint8_t n;
    char s[2];

    s[0] = 'x';
    for (n = 0; n != 6; ++n) {
        s[1] = '0' + pocket_value(n + 1);
        text_put_at(plate_x[n < 3 ? n : 5 - n], n < 3 ? 71 : 219, BLUE_ON_WHITE, s, 2);
    }
    return 0;
}

void *view_frame(void)
{
    char s[3];
    uint8_t n = digits(player.frame, s);

    s[n++] = ' ';
    text_put(1, 22, RED_ON_WHITE, s, n > 2 ? 2 : n);
    return 0;
}

void *view_shots(void)
{
    text_number(1, 31, RED_ON_WHITE, shots);
    return 0;
}

#define BAR_X         (FIELD_X + 4)
#define BAR_Y         (FIELD_Y + 10)

static uint8_t bar;                     /* as it is on the screen */

/* The bar goes from green to red. */
void *view_power(void)
{
    uint8_t want = power > POWER_MOST ? POWER_MOST : power;

    if (want < bar) {
        box_restore(BAR_X + want, BAR_Y, bar - want, 4);
        bar = want;
    }
    for (; bar < want; ++bar)
        box_fill(BAR_X + bar, BAR_Y, 1, 4, HUE(HUE_POWER) + (bar >> 4));
    return 0;
}

void *view_bar(void)
{
    bar = 0;
    box_fill(FIELD_X + 2, FIELD_Y + 8, 130, 1, HUE(HUE_BLUE) + 5);
    box_fill(FIELD_X + 2, FIELD_Y + 15, 130, 1, HUE(HUE_BLUE) + 5);
    box_fill(FIELD_X + 2, FIELD_Y + 9, 1, 6, HUE(HUE_BLUE) + 5);
    box_fill(FIELD_X + 131, FIELD_Y + 9, 1, 6, HUE(HUE_BLUE) + 5);
    return 0;
}

void *view_lines_clear(void)
{
    box_restore(FIELD_X, FIELD_Y + 16, 160, 24);
    box_restore(FIELD_X + 160, FIELD_Y + 16, 96, 24);
    return 0;
}

void *view_table(void)
{
    draw_scene(SCENE(large_pockets ? SCENE_LARGE : SCENE_SMALL, LIGHT_TABLE));
    text(TEXT_ONE_UP);
    text(TEXT_TWO_UP);
    text(TEXT_HI);
    text(TEXT_FRAME);
    text(TEXT_SHOTS);
    view_bar();
    view_scores();
    view_frame();
    view_values();
    return 0;
}
