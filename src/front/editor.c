/* The editor: the player puts the balls where they like, then plays from there. */
#include <stdint.h>
#include "game.h"

#define TEXT_EDITOR   0xC54E
#define TEXT_PLAY     0xC55C
#define TEXT_RESET    0xC564
#define TEXT_NO_TITLE 0xC56D
#define PLACES        0x9D5D        /* x and y of each ball at the start */

#define BUTTON_TOP    0x14
#define BUTTON_BOTTOM 0x23
#define PLAY_LEFT     0x94
#define PLAY_RIGHT    0xBB
#define RESET_LEFT    0xCC
#define RESET_RIGHT   0xFB

#define TOP           0x12          /* of the pointer */

static uint8_t keys, last, wait, speed;

static uint8_t apart(uint8_t a, uint8_t b) { return a > b ? a - b : b - a; }

static uint8_t px(uint8_t n) { return (uint8_t)(player.ball[n].x >> 8); }
static uint8_t py(uint8_t n) { return (uint8_t)(player.ball[n].y >> 8); }

static void put(uint8_t n, uint8_t x, uint8_t y, uint8_t on)
{
    ball_t *b = player.ball + n;

    b->x = (uint16_t)x << 8;
    b->y = (uint16_t)y << 8;
    b->vx = b->vy = 0;
    b->ax = b->ay = 0;
    b->pocket = 0;
    b->flags = on ? BALL_ON : 0;
}

static void places(void)
{
    uint8_t n;

    for (n = 0; n != BALLS; ++n)
        put(n, orig8(PLACES + n * 2), orig8(PLACES + 1 + n * 2), 1);
}

static void button(uint8_t left, uint8_t right, uint8_t index)
{
    box_fill(FIELD_X + left, FIELD_Y + BUTTON_TOP, right - left + 1, 1, index);
    box_fill(FIELD_X + left, FIELD_Y + BUTTON_BOTTOM, right - left + 1, 1, index);
    box_fill(FIELD_X + left, FIELD_Y + BUTTON_TOP, 1, BUTTON_BOTTOM - BUTTON_TOP, index);
    box_fill(FIELD_X + right, FIELD_Y + BUTTON_TOP, 1, BUTTON_BOTTOM - BUTTON_TOP, index);
}

/* The keys of a tick, and the speed: a pixel, and one more after each 16 ticks. */
static void keys_next(void)
{
    tick();
    keys = controls_read();
    if (keys != last || !keys) {
        speed = 1;
        wait = 16;
    }
    last = keys;
    if (!--wait) {
        wait = 16;
        if (speed < 5)
            ++speed;
    }
}

/* Until fire is up. Returns 1 at a break. */
static uint8_t fire_up(void)
{
    uint8_t k;

    do {
        tick();
        k = controls_read();
        if (k & KEY_BREAK)
            return 1;
    } while (k & KEY_FIRE);
    last = 0;
    speed = 1;
    wait = 16;
    return 0;
}

static uint8_t inside(uint8_t left, uint8_t right)
{
    return aim_x > left && aim_x < right && aim_y > BUTTON_TOP && aim_y < BUTTON_BOTTOM;
}

/* A ball that is off comes back in the middle, or beside a ball that is there. */
static void comes_back(uint8_t n)
{
    uint8_t x = 0x80, i;

again:
    for (i = 0; i != BALLS; ++i)
        if (i != n && player.ball[i].flags & BALL_ON && apart(px(i), x) < 16 && apart(py(i), 0x73) < 16) {
            x = x > 0x80 ? 0xFF - x : 0x81 + (0x80 - x);
            goto again;
        }
    put(n, x, 0x73, 1);
}

/* The ball goes with the keys, and the rules hold: it does not go into another ball or a
 * cushion, and it can go into a pocket. Returns 1 at a break. */
static uint8_t carry(uint8_t n)
{
    ball_t *b = player.ball + n;

    if (!(b->flags & BALL_ON))
        comes_back(n);
    show_aim = 0;
    if (fire_up())
        return 1;
    for (;;) {
        keys_next();
        if (keys & KEY_BREAK)
            return 1;
        if (keys & KEY_FIRE) {
            BEEP_KEY();
            aim_x = px(n);
            aim_y = py(n);
            show_aim = 1;
            return fire_up();
        }
        if (!keys)
            continue;
        b->x &= 0xFF00;
        b->y &= 0xFF00;
        b->vx = keys & KEY_RIGHT ? speed << 8 : keys & KEY_LEFT ? -(speed << 8) : 0;
        b->vy = keys & KEY_DOWN ? speed << 8 : keys & KEY_UP ? -(speed << 8) : 0;
        foul = FOUL_POCKET;                     /* no check of the order */
        sp_far16_u8((sp_far16_u8_fn_t)ball_move, n, RULES);
        aim_x = px(n);
        aim_y = py(n);
        if (b->flags & BALL_POTTED) {
            if (n) {
                put(n, (n - 1) * 24 + 7, 0x1B, 0);
                BEEP_KEY();
                show_aim = 1;
                return 0;
            }
            b->flags = BALL_ON;
        }
    }
}

static void screen(void)
{
    show_balls = 0;
    scene_draw(SCENE(large_pockets ? SCENE_LARGE : SCENE_SMALL, LIGHT_TABLE));
    text(TEXT_EDITOR);
    text(TEXT_PLAY);
    text(TEXT_RESET);
    button(PLAY_LEFT, PLAY_RIGHT, HUE(HUE_BLUE) + 5);
    button(RESET_LEFT, RESET_RIGHT, HUE(HUE_BLUE) + 5);
}

void *front_editor(void)
{
    uint8_t n, was = control;

    if (control == CONTROL_KEYS)
        control = CONTROL_CURSOR;
    screen();
    if (!ASK(RULES, (sp_far16_fn_t)balls_left))
        places();
    for (n = 1; n != BALLS; ++n)
        if (!(player.ball[n].flags & BALL_ON))
            put(n, (n - 1) * 24 + 7, 0x1B, 0);
    if (!(player.ball[0].flags & BALL_ON))
        CALL(RULES, (sp_far16_fn_t)cue_place);
    show_balls = show_aim = 1;
    show_cues = message_on = 0;
    aim_x = 0x80;
    aim_y = 0x73;
    last = keys = 0;
    for (;;) {
        keys_next();
        if (keys & KEY_BREAK)
            break;
        if (keys & KEY_FIRE) {
            if (inside(PLAY_LEFT, PLAY_RIGHT)) {
                BEEP_KEY();
                box_restore(FIELD_X, FIELD_Y + 1, 160, 38);
                box_restore(FIELD_X + 160, FIELD_Y + 1, 96, 38);
                text(TEXT_NO_TITLE);
                CALL(VIEW, view_bar);
                n = fire_up();
                control = was;
                if (!n)
                    practice();
                break;
            }
            if (inside(RESET_LEFT, RESET_RIGHT)) {
                BEEP_KEY();
                places();
                if (fire_up())
                    break;
                continue;
            }
            for (n = 0; n != BALLS; ++n)
                if (apart(px(n), aim_x) < 5 && apart(py(n), aim_y) < 5)
                    break;
            if (n != BALLS) {
                BEEP_KEY();
                if (carry(n))
                    break;
            }
            continue;
        }
        if (keys & KEY_LEFT)
            aim_x = aim_x < AIM_LEFT + speed ? AIM_LEFT : aim_x - speed;
        if (keys & KEY_RIGHT)
            aim_x = aim_x > AIM_RIGHT - speed ? AIM_RIGHT : aim_x + speed;
        if (keys & KEY_UP)
            aim_y = aim_y < TOP + speed ? TOP : aim_y - speed;
        if (keys & KEY_DOWN)
            aim_y = aim_y > AIM_BOTTOM - speed ? AIM_BOTTOM : aim_y + speed;
    }
    control = was;
    show_balls = show_aim = 0;
    return 0;
}
