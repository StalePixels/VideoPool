/* src/play/play.c on this computer: whole games, with the shots of a list. Each line of
 * the output is the state at the start of an aim. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game.h"

volatile uint8_t ticks;
uint8_t show_balls, show_aim, show_cues, show_pen, message_on, two_players, who, endless;
uint16_t best = 300;
static int random_byte, one_ball;

/* Each shot: the place of the aim, and the power. */
static int shot[4096][3], shots_n, at = -1;
static uint8_t aiming;
static unsigned char tape[65536];

void original_take(uint16_t address, void *to, uint16_t n) { memcpy(to, tape + address, n); }

static void state(const char *what)
{
    int n;
    printf("%s who %d score %d %d cues %d frame %d turn %d shots %d balls", what, who, player.score, other.score, player.cues, player.frame, player.turn, shots);
    for (n = 0; n != BALLS; ++n)
        if (player.ball[n].flags & BALL_ON) printf(" %d:%d,%d", n, player.ball[n].x, player.ball[n].y);
    printf("\n");
}

void tick(void)
{
    ++ticks;
    if (show_aim && !aiming) {
        if (++at == shots_n) { state("end"); exit(0); }
        state("aim");
        aim_x = shot[at][0];
        aim_y = shot[at][1];
        power = shot[at][2];
        if (one_ball) {
            int n;
            for (n = 2; n != BALLS; ++n) player.ball[n].flags = 0;
            player.cues = 9;
        }
    }
    aiming = show_aim;
}
void ticks_wait(uint16_t n) { while (n--) tick(); }
uint8_t controls_read(void)
{
    return 0;
}
uint8_t any_key(void) { return 0; }
uint8_t random8(void) { return random_byte; }
uint8_t digits(uint16_t n, char *to) { return sprintf(to, "%u", n); }
void text(uint16_t r) {} void text_as(uint16_t r, uint8_t a, uint8_t b) {}
void text_put(uint8_t r, uint8_t c, uint8_t a, const char *s, uint8_t n) {}
void text_number(uint8_t r, uint8_t c, uint8_t a, uint16_t n) {}
void sound_beep(uint16_t p, uint8_t c) {} void sound_beep_wait(uint16_t p, uint8_t c) {} void sound_touch(uint8_t k) {}
static uint8_t last_who;
void *view_table(void) { return 0; } void *view_scores(void) { last_who = who; return 0; } void *view_values(void) { return 0; }
void *view_frame(void) { return 0; } void *view_shots(void) { return 0; } void *view_power(void) { return 0; }
void *view_lines_clear(void) { return 0; } void *fame_enter(void) { return 0; }
void *sp_far16(sp_far16_fn_t f, uint8_t b) { return f(); }
void *sp_far16_u8(sp_far16_u8_fn_t f, uint8_t v, uint8_t b) { return f(v); }
void *sp_far16_ptr(sp_far16_ptr_fn_t f, void *p, uint8_t b) { return f(p); }

int main(int n, char **a)       /* TAPE players large variation random one-ball < shots */
{
    FILE *f = fopen(a[1], "rb");
    fseek(f, 545, SEEK_SET);
    if (fread(tape + 0x8000, 1, 25000, f) != 25000) return 1;
    two_players = atoi(a[2]) - 1;
    large_pockets = atoi(a[3]);
    variation = atoi(a[4]);
    random_byte = atoi(a[5]);
    one_ball = atoi(a[6]);
    while (scanf("%d %d %d", shot[shots_n], shot[shots_n] + 1, shot[shots_n] + 2) == 3) ++shots_n;
    tables_take();
    play();
    if (last_who) {                 /* play puts the first player back before the names */
        players_swap();
        who = 1;
    }
    state("over");
    return 0;
}
