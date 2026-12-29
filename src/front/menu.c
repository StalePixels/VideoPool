/* The menu, the variations of the game, and the keys. */
#include <stdint.h>
#include <string.h>
#include "game.h"

/* Lists of the original: an address of a text each, then 0 */
#define TEXTS_MENU    0xB464
#define TEXTS_RULES   0xB731
#define TEXT_KEYS     0xB65F
#define TEXT_ASK_LEFT 0xB407
#define TEXT_ASK_RIGHT 0xB426
#define TEXT_ASK_FIRE 0xB445
#define IDLE_TICKS    1500          /* then the intro comes */

static uint16_t idle;

static void texts(uint16_t list)
{
    uint16_t record;

    while ((record = orig16(list))) {
        text(record);
        list += 2;
    }
}

/* The mark before a line. */
static void mark(uint8_t row, uint8_t on)
{
    uint8_t n, y = FIELD_Y + (row << 3) + 3;

    if (!on) {
        box_restore(FIELD_X + 5, y - 5, 9, 9);
        return;
    }
    for (n = 0; n != 9; ++n)
        box_fill(FIELD_X + 5 + n, n < 2 ? y + n : y + 4 - n, 1, 2, HUE(HUE_GOLD) + 3);
}

static uint16_t rules_text(void)
{
    return variation == 0 ? 0xB5D0 : variation == 1 ? 0xB5E3 : 0xB5F4;
}

static void key_name(uint8_t code, char *to)
{
    const char *s = code == KEY_ENTER ? "ent" : code == KEY_SYMBOL ? "s/s" : code == KEY_CAPS ? "c/s" : 0;

    if (s) {
        memcpy(to, s, 3);
        return;
    }
    to[0] = to[2] = '\'';
    to[1] = code >= 'A' && code <= 'Z' ? code + 32 : code;
}

static char line[32];

static void keys_put(void)
{
    uint8_t n = orig8(TEXT_KEYS + 3);

    original_take(TEXT_KEYS + 4, line, n);
    key_name(key_left, line + 5);
    key_name(key_right, line + 15);
    key_name(key_fire, line + 24);
    text_put(orig8(TEXT_KEYS), orig8(TEXT_KEYS + 1), orig8(TEXT_KEYS + 2), line, n);
}

static uint8_t key_ask(uint16_t question)
{
    uint8_t code;

    text(question);
    keys_up();
    do {
        tick();
        code = key_code();
    } while (code == KEY_NONE);
    return code;
}

/* A key, or 0 when the fire button starts the game. */
static uint8_t key_wait(void)
{
    uint8_t code;

    keys_up();
    for (idle = IDLE_TICKS; idle; --idle) {
        tick();
        if (control == CONTROL_KEMPSTON && controls_read() & KEY_FIRE)
            return 0;
        code = key_code();
        if (code != KEY_NONE && code != KEY_CAPS && code != KEY_SYMBOL) {
            BEEP_KEY();
            return code;
        }
    }
    front_intro();
    return KEY_NONE;
}

static uint8_t fire_starts(void) { return control != CONTROL_KEYS && controls_read() & KEY_FIRE; }

/* Returns 1 for the game, 0 for the menu. */
static uint8_t rules_menu(void)
{
    uint8_t code, now;

    CALL(VIEW, draw_blank);
    texts(TEXTS_RULES);
    mark(variation == 0 ? 4 : variation == 1 ? 7 : 11, 1);
    for (;;) {
        code = key_wait();
        if (code == KEY_NONE || code == 'M')
            return 0;
        if (!code || code == 'B')
            return 1;
        now = code == 'S' ? 0 : code == '1' ? 1 : code == '2' ? 2 : 3;
        if (now == 3) {
            if (fire_starts())
                return 1;
            continue;
        }
        mark(variation == 0 ? 4 : variation == 1 ? 7 : 11, 0);
        variation = now;
        mark(variation == 0 ? 4 : variation == 1 ? 7 : 11, 1);
    }
}

static void menu_put(void)
{
    scene_draw(SCENE(SCENE_FRAME, LIGHT_BLUE));
    texts(TEXTS_MENU);
    text(rules_text());
    keys_put();
    mark(4 + two_players, 1);
    mark(7 + large_pockets, 1);
    mark(10 + control, 1);
}

static void choose(uint8_t *what, uint8_t row, uint8_t v)
{
    if (*what == v)
        return;
    mark(row + *what, 0);
    *what = v;
    mark(row + v, 1);
}

void *front_menu(void)
{
    uint8_t code, before;

    menu_put();
    for (;;) {
        code = key_wait();
        switch (code) {
        case 0:
        case 'B':
            return 0;
        case KEY_NONE:
            menu_put();
            break;
        case '1':
        case '2':
            choose(&two_players, 4, code - '1');
            break;
        case 'S':
        case 'L':
            choose(&large_pockets, 7, code == 'L');
            break;
        case 'K':
            choose(&control, 10, CONTROL_KEYS);
            break;
        case 'I':
            choose(&control, 10, CONTROL_INTERFACE);
            break;
        case 'J':                           /* with nothing there, the port can have ones */
            before = control;
            control = CONTROL_KEMPSTON;
            code = controls_read();
            control = before;
            if (!code)
                choose(&control, 10, CONTROL_KEMPSTON);
            break;
        case 'C':
            choose(&control, 10, CONTROL_CURSOR);
            break;
        case 'V':
            if (rules_menu())
                return 0;
            menu_put();
            break;
        case 'E':
            front_editor();
            menu_put();
            break;
        case 'R':
            key_left = key_ask(TEXT_ASK_LEFT);
            key_right = key_ask(TEXT_ASK_RIGHT);
            key_fire = key_ask(TEXT_ASK_FIRE);
            keys_put();
            break;
        default:
            if (fire_starts())
                return 0;
        }
    }
}
