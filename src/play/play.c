/* A game: the order of its turns, and what each part of it waits for. In the original
 * the aim and the shot are tasks of the interrupt, and the rest is code that waits. Here
 * both are loops with a tick() in them. */
#include <stdint.h>
#include <arch/zxn.h>

#include "game.h"

/* Texts of the original, and the numbers that belong to them */
#define TEXT_ONE_UP   0x969D
#define TEXT_NO_ONE   0x96A4
#define TEXT_TWO_UP   0x96AB
#define TEXT_NO_TWO   0x96B2
#define TEXT_SHOTS    0x96DD
#define TEXT_LAST     0x9740
#define TEXT_SHOT     0x974A
#define TEXT_FRAME    0x9B8E        /* its text is FRAME */
#define TEXT_BLANK    0x9B98        /* 28 spaces */
#define TEXT_OVER     0x9890
#define TEXT_OVER_ONE 0x989D
#define TEXT_OVER_TWO 0x98A9
#define TEXT_TURN_ONE 0x9C8F
#define TEXT_TURN_TWO 0x9C9B
#define TEXT_FOUL     0x9CFD
#define TEXT_ORDER    0x9D0B
#define TEXT_POCKET   0x9D1B

#define ON_TABLE      0xE0          /* attributes: double width, on the cloth */
#define ON_PANEL      0xB8

static uint8_t keys;
static uint8_t broken;                  /* CAPS SHIFT and SPACE: back to the menu */
static uint8_t blink_who, blink_shots, wait_who, wait_shots, wait_beep, shots_blank;
static uint8_t second_began, scored;     /* scored: a game, not the table of the editor */

/* n ticks, or to a key or the fire button. */
void pause_or_key(uint16_t n)
{
    for (; n; --n) {
        tick();
        if (controls_read() & KEY_FIRE || any_key())
            return;
    }
}

/* ---- the texts that blink while a player has the turn ---- */

static void blink_start(void)
{
    blink_who = blink_shots = 0;
    wait_who = wait_shots = wait_beep = 0;
}

static void who_put(uint8_t on)
{
    text(who ? (on ? TEXT_TWO_UP : TEXT_NO_TWO) : on ? TEXT_ONE_UP : TEXT_NO_ONE);
}

static void shots_put(void)
{
    text(TEXT_SHOTS);
    CALL(VIEW, view_shots);
}

static void blink(uint8_t beeps)
{
    if (!scored)
        return;
    if (!wait_who--) {
        wait_who = 20;
        who_put(blink_who);
        blink_who = !blink_who;
    }
    if (!wait_shots--) {
        wait_shots = 25;
        if (shots == 1) {
            text(blink_shots ? TEXT_SHOT : TEXT_LAST);
            blink_shots = !blink_shots;
            shots_blank = 1;
        }
    }
    if (beeps && !wait_beep--) {
        wait_beep = 25;
        if (shots == 1)
            sound_beep(500, 10);
    }
}

static void blink_stop(void)
{
    if (!scored)
        return;
    who_put(1);
    if (shots_blank)
        shots_put();
    shots_blank = 0;
}

/* ---- the message of a foul ---- */

#define MESSAGE_ON    2
#define MESSAGE_OFF   0x4E
#define MESSAGE_BALLS 0x4F
#define MESSAGE_END   0x50

static uint8_t message;                 /* the ticks since the foul */

static void message_tick(void)
{
    if (!scored || (!message && !foul))
        return;
    if (message >= MESSAGE_END)
        return;
    if (message == 1 || message == MESSAGE_OFF) {
        message_on = 1;
        CALL(VIEW, view_lines_clear);
    } else if (message == MESSAGE_ON)
        text(foul == FOUL_SHOT ? TEXT_FOUL : foul == FOUL_ORDER ? TEXT_ORDER : TEXT_POCKET);
    else if (message == MESSAGE_BALLS)
        message_on = 0;
    ++message;
}

static uint8_t pots(void)
{
    uint8_t n;

    for (n = 1; n != BALLS; ++n)
        if (player.ball[n].pocket)
            return 1;
    return 0;
}

/* When a ball went in, its points come before the last part. */
static void message_wait(void)
{
    if (!message && !foul)
        return;
    while (message < MESSAGE_END && !(message == MESSAGE_BALLS && pots())) {
        tick();
        message_tick();
    }
}

/* ---- the points of a shot ---- */

static uint8_t line_col;

static void line_number(uint16_t n)
{
    char s[5];
    uint8_t k = digits(n, s);

    text_put(3, line_col, ON_PANEL, s, k);
    line_col += k << 1;
}

static void line_char(char c)
{
    text_put(3, line_col, ON_PANEL, &c, 1);
    line_col += 2;
}

/* frame x ball x pocket x 10 */
static uint16_t line_put(uint8_t ball, uint8_t value)
{
    line_number(player.frame);
    ticks_wait(15);
    line_char('x');
    line_number(ball);
    ticks_wait(15);
    line_char('x');
    line_number(value);
    ticks_wait(15);
    line_char('x');
    line_number(10);
    return (uint16_t)(uint8_t)(ball * value) * player.frame;
}

static void points(uint16_t n, uint16_t *pitch)
{
    player.score += n;
    CALL(VIEW, view_scores);
    sound_beep(*pitch, 6000 / *pitch);
    if (*pitch >= 10)
        *pitch -= 10;
}

static void tally(void)
{
    uint8_t n, last = 0, value, left;
    uint16_t total = 0, step, pitch = 1200;

    for (n = 1; n != BALLS; ++n)
        if (player.ball[n].pocket)
            last = n;
    if (!last)
        return;
    ticks_wait(15);
    message_on = 1;
    CALL(VIEW, view_lines_clear);
    for (n = 1; n != last; ++n)
        if (player.ball[n].pocket) {
            line_col = player.frame < 10 ? 7 : 6;
            total += line_put(n, pocket_value(player.ball[n].pocket));
            line_char('+');
            ticks_wait(15);
            CALL(VIEW, view_lines_clear);
        }
    value = pocket_value(player.ball[last].pocket);
    step = total + (uint16_t)(uint8_t)(last * value) * player.frame;
    line_col = player.frame < 10 ? 2 : 1;
    line_col += step < 10 ? 3 : step < 100 ? 2 : step < 1000 ? 1 : 0;
    total += line_put(last, value);
    ticks_wait(15);
    line_char('=');
    line_number(total);
    line_char('0');

    step = total << 1;
    step = (step >> 8) + (step >> 7 & 1) + 1;
    for (left = 45; total >= step; --left) {
        total -= step;
        points(step, &pitch);
        tick();
    }
    points(total, &pitch);
    if ((int8_t)left > 0)
        ticks_wait(left);
    CALL(VIEW, view_lines_clear);
    message_on = 0;
    shots = ASK_U8(RULES, (sp_far16_u8_fn_t)shots_of, player.frame);
    ticks_wait(5);
}

/* ---- the balls of a new frame ---- */

/* FRAME and its number, below the name of the player when that is there. */
static void rack(uint8_t row)
{
    uint8_t col = player.frame < 10 ? 9 : 8;

    text_as(TEXT_FRAME, row, col);
    text_number(row, col + 12, ON_TABLE, player.frame);
    ticks_wait(75);
    text_as(TEXT_BLANK, 9, 2);
    text_as(TEXT_BLANK, 11, 2);
    player.ball[0].flags = 0;
    CALL(RULES, (sp_far16_fn_t)rack_start);
    do
        tick();
    while (ASK(RULES, (sp_far16_fn_t)rack_tick));
    sp_far16_ptr((sp_far16_ptr_fn_t)cue_spot, (void *)(uint16_t)(uint8_t)(random8() << 1), RULES);
    tick();
}

static void frame_new(void)
{
    CALL(RULES, (sp_far16_fn_t)frame_next);
    CALL(VIEW, view_frame);
    CALL(VIEW, view_values);
    CALL(VIEW, view_shots);
    power = 0;
    CALL(VIEW, view_power);
}

/* ---- a cue ball is lost ---- */

#define LOST_GO_ON    0
#define LOST_NEXT     1                 /* the other player, or a new frame: aim */
#define LOST_OVER     2

/* The balls where the text comes go away. */
static void over_put(void)
{
    ball_t *b = player.ball;
    uint8_t n, x, y;

    for (n = BALLS; n; --n, ++b) {
        x = (uint8_t)(b->x >> 8) - 7;
        y = (uint8_t)(b->y >> 8) - 7;
        if (b->flags & BALL_ON && x >= 0x29 && x < 0xC8 && y >= 0x39 && y <= (two_players ? 104 : 88))
            b->flags = 0;
    }
    text(TEXT_OVER);
    if (two_players)
        text(who ? TEXT_OVER_TWO : TEXT_OVER_ONE);
}

static uint8_t player_change(void)
{
    if (!two_players) {
        shots = ASK_U8(RULES, (sp_far16_u8_fn_t)shots_of, player.frame);
        CALL(VIEW, view_shots);
        return LOST_GO_ON;
    }
    ticks_wait(40);
    text_as(TEXT_BLANK, 9, 2);
    text_as(TEXT_BLANK, 11, 2);
    if (other.cues >= 0) {
        CALL(RULES, (sp_far16_fn_t)players_swap);
        who = !who;
    }
    power = 0;
    CALL(VIEW, view_power);
    shots = ASK_U8(RULES, (sp_far16_u8_fn_t)shots_of, player.frame);
    CALL(VIEW, view_frame);
    CALL(VIEW, view_shots);
    CALL(VIEW, view_values);
    text(who ? TEXT_TURN_TWO : TEXT_TURN_ONE);
    if (ASK(RULES, (sp_far16_fn_t)balls_left)) {
        show_balls = 0;
        ticks_wait(100);
        show_balls = 1;
        text_as(TEXT_BLANK, 9, 2);
        if (!(player.ball[0].flags & BALL_ON))
            CALL(RULES, (sp_far16_fn_t)cue_place);
        return LOST_NEXT;
    }
    if (second_began)
        frame_new();
    second_began = 1;
    rack(11);
    return LOST_NEXT;
}

static uint8_t cue_lost(void)
{
    if (!endless) {
        ticks_wait(10);
        sound_beep_wait(0x209E, 0x1A);
        ticks_wait(5);
        sound_beep_wait(0x29FE, 0x17);
        if (--player.cues < 0) {
            over_put();
            if (!two_players || other.cues < 0)
                return LOST_OVER;
            ticks_wait(125);
        }
    }
    return player_change();
}

/* ---- a shot ---- */

static void aim(void)
{
    sp_far16_u8((sp_far16_u8_fn_t)aim_start, random8(), RULES);
    keys = 0;
    CALL(VIEW, view_power);
    show_aim = 1;
    blink_start();
    while (!ASK_U8(RULES, (sp_far16_u8_fn_t)power_tick, keys)) {
        CALL(VIEW, view_power);
        sp_far16_u8((sp_far16_u8_fn_t)aim_tick, keys, RULES);
        CALL(RULES, (sp_far16_fn_t)aim_step);
        keys = controls_read();
        blink(1);
        tick();
        if (keys & KEY_BREAK) {
            broken = 1;
            break;
        }
    }
    show_aim = 0;
}

/* The balls roll. The first tick is that in which the key came up. */
static void roll(void)
{
    message = 0;
    CALL(RULES, (sp_far16_fn_t)shot_start);
    for (;;) {
        CALL(RULES, (sp_far16_fn_t)balls_move);
        if (ASK(RULES, (sp_far16_fn_t)shot_over))
            break;
        message_tick();
        sound_touch(touched);
        touched = TOUCH_NONE;
        blink(0);
        if (controls_read() & KEY_BREAK) {
            broken = 1;
            return;
        }
        tick();
        CALL(RULES, (sp_far16_fn_t)balls_shown);
    }
    blink_stop();
    tick();
}

/* What the shot was worth, and what comes next. Returns LOST_*. */
static uint8_t judge(void)
{
    uint8_t what, cleared = !ASK(RULES, (sp_far16_fn_t)balls_left);

    message_wait();
    if (!cleared && !foul && player.ball[0].flags & BALL_ON) {
        if (!struck || (!pots() && !--shots))
            foul = FOUL_SHOT;
        message_wait();
    }
    tally();
    if (foul || !(player.ball[0].flags & BALL_ON)) {
        what = cue_lost();
        if (what != LOST_GO_ON)
            return what;
    }
    if (cleared) {
        frame_new();
        rack(9);
        return LOST_NEXT;
    }
    if (!(player.ball[0].flags & BALL_ON) && player.cues >= 0)
        CALL(RULES, (sp_far16_fn_t)cue_place);
    CALL(VIEW, view_shots);
    return LOST_NEXT;
}

/* The table of the editor: no points and no fouls, until all balls are in. */
void practice(void)
{
    broken = scored = 0;
    while (!broken) {
        aim();
        if (!broken)
            roll();
        if (broken)
            break;
        if (!ASK(RULES, (sp_far16_fn_t)balls_left)) {
            pause_or_key(150);
            break;
        }
        if (!(player.ball[0].flags & BALL_ON))
            CALL(RULES, (sp_far16_fn_t)cue_place);
    }
}

/* ---- a game ---- */

void play(void)
{
    uint8_t what;

    broken = 0;
    scored = 1;
    second_began = 0;
    who = 0;
    message_on = 0;
    sp_far16_ptr((sp_far16_ptr_fn_t)player_new, &other, RULES);
    sp_far16_ptr((sp_far16_ptr_fn_t)player_new, &player, RULES);
    shots = ASK_U8(RULES, (sp_far16_u8_fn_t)shots_of, 1);
    power = 0;
    shots_blank = 0;
    show_balls = 0;
    tick();
    CALL(VIEW, view_table);
    CALL(VIEW, view_shots);
    show_balls = show_cues = 1;
    if (two_players)
        text(TEXT_TURN_ONE);
    rack(two_players ? 11 : 9);
    do {
        aim();
        if (broken)
            break;
        roll();
        if (broken)
            break;
        what = judge();
    } while (what != LOST_OVER);
    if (!broken) {
        if (player.score > best)
            best = player.score;
        if (other.score > best)
            best = other.score;
        CALL(VIEW, view_scores);
        if (who)
            CALL(RULES, (sp_far16_fn_t)players_swap);      /* the first player is in player */
        who = 0;
        pause_or_key(250);
        show_balls = show_cues = 0;
        CALL(FRONT, fame_enter);
        pause_or_key(500);
    }
    show_balls = show_cues = show_aim = 0;
}
