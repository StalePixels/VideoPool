/* What the parts of the program share: the pages, main memory, and the calls into the
 * banks. The rules are in rules/rules.h. docs/map.md has the original. */
#ifndef GAME_H
#define GAME_H

#include <stdint.h>
#include <arch/zxn.h>

#include "mem/mem.h"
#include "spooge.h"
#include "bank.h"
#include "scenes.h"
#include "rules/rules.h"

/* --- pages above 11 ---------------------------------------------------------
 *
 * 18 to 27     Layer 2, 320 x 256
 * 28, 29       SPO/OGE: where the files are on the card
 * 32, 33       bank rules (16)
 * 34, 35       bank view (17)
 * 36, 37       bank front (18)
 * 40 to 42     SPO/OGE: pages boot and disk, and the index of the pictures
 * 48 to 51     the original's block, from its address 0x8000
 * 52           the finished pictures of the balls
 * 54 to 63     the scene with nothing on it
 * 64 to 72     data/scenes.bin
 * 74           the flags of the hall of fame
 */
#define BANK_RULES    16
#define BANK_VIEW     17
#define BANK_FRONT    18
#define PAGE_L2       18
#define PAGE_GAME     DATA_GAME
#define PAGE_CLEAN    54
#define PAGE_SCENES   64
#define PAGE_FLAGS    74

#define VIEW          SP_BANK16(BANK_VIEW)
#define RULES         SP_BANK16(BANK_RULES)
#define FRONT         SP_BANK16(BANK_FRONT)

/* MMU2 and MMU3 are windows. A function that uses one maps it first, and nothing
 * expects to find it as it was. */
#define WIN_A         0x4000        /* MMU2 */
#define WIN_B         0x6000        /* MMU3 */

/* The original's screen is at 32, 32 of the picture. */
#define FIELD_X       32
#define FIELD_Y       32U

/* --- main memory: sys.c ----------------------------------------------------
 * A tick is 1/50 second, at 60 Hz too. */

void sys_start(void);
extern volatile uint8_t ticks;
extern uint8_t hz60;
void tick(void);                    /* shows the sprites, and waits for the next tick */
void ticks_wait(uint16_t n);
extern uint16_t ticks_late;         /* ticks that came before the work was ready */

uint8_t orig8(uint16_t address);
uint16_t orig16(uint16_t address);

/* What the next interrupt sends: SPRITES sprites of 5 bytes. */
#define SPRITES       40
extern uint8_t sprite_bytes[SPRITES * 5];
extern volatile uint8_t picture_ready;

extern pic_t picture_at;            /* for pic_get, which cannot write to a bank */
extern uint8_t scenes_bad;          /* the scenes could not be read */
void scenes_load(void);             /* from the NEX to PAGE_SCENES, once */

uint8_t random8(void);

/* A text. The original has each as a record: row, column, attribute, length, letters. */
extern uint16_t text_x;             /* in the picture */
extern uint8_t text_y, text_attr, text_n;
extern char text_line[33];
void text(uint16_t record);
void text_as(uint16_t record, uint8_t row, uint8_t col);
void text_put(uint8_t row, uint8_t col, uint8_t attr, const char *s, uint8_t n);
void text_put_at(uint16_t x, uint8_t y, uint8_t attr, const char *s, uint8_t n);
void text_number(uint8_t row, uint8_t col, uint8_t attr, uint16_t n);
uint8_t digits(uint16_t n, char *to);   /* returns how many */

void scene_draw(uint8_t scene);     /* SCENE(). The sprites of the last one go first */

/* What the sprites show. */
extern uint8_t show_balls, show_aim, show_cues, show_pen;
extern uint8_t message_on;          /* a message is where the balls that are in would be */
extern uint8_t two_players, who;    /* who: 0 or 1 */
extern uint16_t best;               /* the best score, in tens */
extern uint8_t pen_x, pen_y;

/* --- main memory: keys.c ---------------------------------------------------*/

#define CONTROL_KEYS      0
#define CONTROL_INTERFACE 1
#define CONTROL_KEMPSTON  2
#define CONTROL_CURSOR    3
void keys_start(void);              /* the keys that the original starts with */
extern uint8_t control;
extern uint8_t key_left, key_right, key_fire;   /* codes of the ROM */
#define KEY_NONE      0xFF
#define KEY_CAPS      0x27
#define KEY_SYMBOL    0x18
#define KEY_ENTER     0x0D
uint8_t controls_read(void);        /* KEY_* of rules.h */
uint8_t key_code(void);             /* the one key that is down, or KEY_NONE */
uint8_t any_key(void);
extern uint8_t endless;             /* no cue ball is lost: CAPS SHIFT, SPACE, 1 and 0 */
void keys_up(void);                 /* waits until no key is down */

/* --- main memory: sound.c --------------------------------------------------*/

void sound_start(void);             /* the copper's list */
void sound_frame(void);             /* from the interrupt */
void sound_fill(void);              /* makes samples ahead: once for each tick */
uint8_t sound_busy(void);
void sound_beep(uint16_t pitch, uint8_t cycles);    /* the ROM's BEEPER: HL, and DE */
void sound_beep_wait(uint16_t pitch, uint8_t cycles);
void sound_touch(uint8_t kind);     /* TOUCH_* */
#define BEEP_KEY()    sound_beep_wait(1000, 20)      /* the original stops for it too */

/* --- bank view: draw.c, the picture on Layer 2 ------------------------------*/

enum { SCENE_SMALL, SCENE_LARGE, SCENE_FRAME };
enum { LIGHT_TABLE, LIGHT_BLUE, LIGHT_AMBER, LIGHT_PAPER };

#define SCENE(n, light) ((n) | (light) << 4)

void *draw_start(void);             /* once */
void *draw_scene(uint8_t scene);    /* SCENE() */
void *draw_blank(void);             /* the scene again, with nothing on it */
void *draw_text(void);              /* text_* */
void *draw_restore(void);           /* the box box_*, as in the scene */
void *draw_box(void);               /* the box box_*, in box_index */
extern uint16_t box_x;              /* in the picture */
extern uint8_t box_y, box_w, box_h, box_index;
void box_restore(uint16_t x, uint8_t y, uint8_t w, uint8_t h);
void box_fill(uint16_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t index);

/* Indexes, as tools/art/colours.py has them */
#define HUE(n)        ((n) << 3)
#define HUE_WHITE     0
#define HUE_GOLD      1
#define HUE_RED       2
#define HUE_BLUE      3
#define HUE_DARK      4
#define HUE_POWER     5
#define HUE_MAGENTA   6
#define HUE_GREY      7
#define FELT          72
#define BRASS         88
#define FLAG          112

/* --- bank view: view.c, the sprites and the panel --------------------------*/

void *view_start(void);             /* once */
void *view_sprites(void);           /* fills sprite_bytes. tick calls it */
void *view_table(void);             /* the screen of a game, with all its texts */
void *view_scores(void);
void *view_values(void);            /* the value of each pocket, of the turn */
void *view_frame(void);
void *view_shots(void);
void *view_bar(void);               /* the empty bar of the power */
void *view_power(void);
void *view_lines_clear(void);       /* the rows of the messages */

/* --- bank front: menu.c, editor.c, intro.c, fame.c -------------------------*/

void *front_menu(void);             /* returns when a game starts */
void *front_intro(void);            /* again and again, until a key is down */
void *front_editor(void);
void *fame_show(void);              /* the flags */
void *fame_enter(void);             /* after a game: new names, then the flags */
void *fame_start(void);             /* once: the names of the original */

/* --- main memory: play.c ---------------------------------------------------*/

void play(void);                    /* a game, to its end or a break */
void practice(void);                /* the table of the editor */
void pause_or_key(uint16_t n);

/* Calls from anywhere. A function in a bank takes nothing or one byte, and returns a
 * byte or nothing. */
#define CALL(bank, f) sp_far16(f, bank)
#define ASK(bank, f)  ((uint8_t)(uint16_t)sp_far16(f, bank))
#define ASK_U8(bank, f, v) ((uint8_t)(uint16_t)sp_far16_u8(f, v, bank))

#endif
