/* The rules of Video Pool: the balls, the shot, and what a player has. docs/map.md
 * describes them. Nothing here draws. The tables are the original's: tables_take gets
 * them from the player's file. */
#ifndef RULES_H
#define RULES_H

#include <stdint.h>

#define BALLS         7             /* 0 is the cue ball */

/* ball_t.flags */
#define BALL_ON       0x80          /* on the table */
#define BALL_MOVES    0x40
#define BALL_POTTED   0x20          /* in a pocket, until the picture has shown it */
#define BALL_NEW      0x10          /* at a place that no picture has shown */

typedef struct {
    uint16_t x, y;                  /* the centre, in 1/256 pixel of the original's screen */
    int16_t vx, vy;                 /* 1/256 pixel for each tick */
    int8_t ax, ay;                  /* the friction, added to vx and vy at each tick */
    uint8_t pocket;                 /* 1 to 6 when it went in during this shot */
    uint8_t flags;
} ball_t;

typedef struct {
    uint16_t score;                 /* in tens */
    uint8_t frame;                  /* 1 to 99 */
    uint8_t turn;                   /* 0 to 5: pocket p counts turn + p, from 1 to 6 */
    int8_t cues;                    /* cue balls that are left. Below 0: out */
    ball_t ball[BALLS];
} player_t;

/* What the shot did, for the sound: the last thing that touched. */
#define TOUCH_NONE    0
#define TOUCH_BALL    1
#define TOUCH_CUSHION 2
#define TOUCH_POCKET  3

#define FOUL_NONE     0
#define FOUL_SHOT     1
#define FOUL_ORDER    2
#define FOUL_POCKET   3

#define KEY_RIGHT     0x01
#define KEY_LEFT      0x02
#define KEY_UP        0x04
#define KEY_DOWN      0x08
#define KEY_FIRE      0x10
#define KEY_BREAK     0x20

#define AIM_TOP       0x33          /* the aim goes round this rectangle */
#define AIM_BOTTOM    0xB4
#define AIM_LEFT      0x03
#define AIM_RIGHT     0xFC
#define POWER_END     0x86
#define POWER_MOST    0x7E

extern player_t player;             /* the one who plays */
extern player_t other;
extern uint8_t large_pockets, variation;
extern uint8_t aim_x, aim_y, power;
extern int8_t aim_speed;
extern uint8_t touched, struck, foul, shots;
extern uint8_t spin;

uint8_t pocket_value(uint8_t pocket);   /* state.c, in main memory */

void tables_take(void);

/* balls.c */
void balls_still(void);
void balls_move(void);              /* one tick */
void ball_move(uint8_t n);
void shot_start(void);              /* the cue ball goes, from the aim and the power */
void ball_put(ball_t *b, uint8_t x, uint8_t y);

/* turn.c */
void aim_start(uint8_t random);
void aim_tick(uint8_t keys);
void aim_step(void);
uint8_t power_tick(uint8_t keys);   /* 1: the shot goes */
void balls_shown(void);             /* the picture has them: the potted ones are off */
uint8_t shot_over(void);
void shots_take(void);
uint8_t shots_of(uint8_t frame);
void frame_next(void);
void player_new(player_t *p);
void players_swap(void);
uint8_t balls_left(void);
void cue_place(void);
void cue_spot(void *fraction);      /* 0 to 255 */

/* rack.c: the balls come in. */
void rack_start(void);
uint8_t rack_tick(void);            /* 0 when all are in place */

/* The player's file, at an address of the original. */
void original_take(uint16_t address, void *to, uint16_t n);

#endif
