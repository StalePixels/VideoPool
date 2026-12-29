/* The hall of fame: three flags on their poles, and the names of new players. */
#include <stdint.h>
#include <string.h>
#include "game.h"

#define ENTRIES       0xAC08        /* the best first */
#define ENTRY_SIZE    71
#define ENTRY_NAME    2
#define ENTRY_X       11
#define ENTRY_Y       12
#define TAIL          0xAB41        /* 2 x 29: the right byte first */
#define NAME          7

#define FLAG_W        64
#define FLAG_H        29
#define CLOTH_W       48
#define CLOTH_H       24
#define FIELD_H       192

/* Texts of the page for a name */
#define TEXT_WELL_DONE 0xAD4F
#define TEXT_WELL_ONE 0xAD63
#define TEXT_WELL_TWO 0xAD81
#define TEXTS_HELP    0xAD3D
#define GRID          0xB167        /* 3 x 14 characters. 12 is RUB, 13 is END */
#define WORD_RUB      0xB191        /* lines: x, y, length. Then 0xFF */
#define WORD_END      0xB1DA
#define RUB           12
#define END           13
#define LAST          12            /* column of END. RUB is at 10 */

typedef struct {
    uint16_t score;
    char name[NAME];
    uint8_t x, y;                   /* its place in the field */
    uint8_t at;                     /* the row of the flag now */
    uint8_t goes;
} entry_t;

static entry_t entry_room[3];
static entry_t *entry = entry_room;

void *fame_start(void)
{
    uint8_t n;
    uint16_t at = ENTRIES;

    for (n = 0; n != 3; ++n, at += ENTRY_SIZE) {
        entry[n].score = orig16(at);
        original_take(at + ENTRY_NAME, entry[n].name, NAME);
        entry[n].x = orig8(at + ENTRY_X);
        entry[n].y = orig8(at + ENTRY_Y);
    }
    return 0;
}

/* ---- the flags ---- */

static uint8_t *flag_column(uint8_t n, uint8_t x)
{
    ZXN_WRITE_MMU3(PAGE_FLAGS);
    return SP_PTR(WIN_B | (uint16_t)n << 11 | (uint16_t)x << 5);
}

/* Paints a flag with its name: light and dark folds, and the shape of its end from the
 * original. */
static void flag_make(uint8_t n)
{
    static const uint8_t fold[8] = { 1, 0, 0, 1, 2, 2, 1, 1 };
    uint8_t x, y, index, *p, g[8], bits[FLAG_H], bit = 128;
    char c;

    for (x = 0; x != FLAG_W; ++x) {
        index = FLAG + (n << 2) + fold[x >> 2 & 7];
        if (x < CLOTH_W) {
            p = flag_column(n, x);
            memset(p, index, CLOTH_H);
            p[0] = FLAG + (n << 2);
            p[CLOTH_H - 1] = FLAG + (n << 2) + 3;
            memset(p + CLOTH_H, PIC_TRANSPARENT, FLAG_H - CLOTH_H);
            continue;
        }
        for (y = 0; y != FLAG_H; ++y)
            bits[y] = orig8(TAIL + (y << 1) + (x < CLOTH_W + 8 ? 1 : 0));
        p = flag_column(n, x);
        for (y = 0; y != FLAG_H; ++y)
            p[y] = bits[y] & bit ? index : PIC_TRANSPARENT;
        bit = bit == 1 ? 128 : bit >> 1;
    }
    bit = 128;
    for (x = 0; x != NAME * 8; ++x) {
        if (!(x & 7)) {
            c = entry[n].name[x >> 3];
            memset(g, 0, 8);
            if (c >= 'a' && c <= 'z')
                original_take(0xDEF4 + ((uint16_t)(uint8_t)(c - 'a') << 3), g, 8);
            else if (c >= '0' && c <= '9')
                original_take(0xDFC4 + ((uint16_t)(uint8_t)(c - '0') << 3), g, 8);
            else if (c == '.')
                g[6] = g[7] = 0x18;
        }
        p = flag_column(n, x) + 8;
        for (y = 0; y != 8; ++y)
            if (g[y] & bit)
                p[y] = HUE(HUE_DARK);
        bit = bit == 1 ? 128 : bit >> 1;
    }
}

/* The flag at its row, and the row that it left. */
static void flag_put(uint8_t n)
{
    entry_t *e = entry + n;
    uint8_t x, k, y = e->at, h, first = y ? y - 1 : 0, all;
    const uint8_t *from;
    uint8_t *to;
    uint16_t at = FIELD_X + e->x + 8;

    if (first >= FIELD_H)
        return;
    all = FLAG_H + 2 > FIELD_H - first ? FIELD_H - first : FLAG_H + 2;
    h = y >= FIELD_H ? 0 : FLAG_H > FIELD_H - y ? FIELD_H - y : FLAG_H;
    for (x = 0; x != FLAG_W; ++x, ++at) {
        ZXN_WRITE_MMU2(PAGE_L2 + (uint8_t)(at >> 5));
        to = SP_PTR(WIN_A | (uint16_t)((uint8_t)at & 31) << 8 | (uint8_t)(first + FIELD_Y));
        ZXN_WRITE_MMU3(PAGE_CLEAN + (uint8_t)(at >> 5));
        if (x < CLOTH_W) {
            *to = to[WIN_B - WIN_A];
            for (k = CLOTH_H; k < all; ++k)
                to[k] = to[k + (WIN_B - WIN_A)];
        } else
            memcpy(to, to + (WIN_B - WIN_A), all);
        to += y - first;
        from = flag_column(n, x);
        if (x < CLOTH_W) {
            if (h)
                memcpy(to, from, h < CLOTH_H ? h : CLOTH_H);
            continue;
        }
        for (k = h; k; --k, ++from, ++to)
            if (*from != PIC_TRANSPARENT)
                *to = *from;
    }
}

static void score_put(uint8_t n, uint8_t on)
{
    entry_t *e = entry + n;
    char s[6];
    uint8_t k = digits(e->score, s), i, row = (e->y >> 3) - 1;

    if (!on) {
        box_restore(FIELD_X + e->x, FIELD_Y + (row << 3), 48, 8);
        return;
    }
    for (i = 5; i--; )
        s[i] = k ? s[--k] : '0';
    s[5] = '0';
    text_put(row, e->x >> 3, 0x0F, s, 6);
}

static void pole(uint8_t n)
{
    static const uint8_t shade[5] = { 4, 6, 7, 5, 3 };
    entry_t *e = entry + n;
    uint8_t k;

    box_fill(FIELD_X + e->x, FIELD_Y + e->y, 11, 1, BRASS + 3);
    box_fill(FIELD_X + e->x, FIELD_Y + e->y + 1, 11, 1, BRASS + 1);
    for (k = 0; k != 5; ++k)
        box_fill(FIELD_X + e->x + 3 + k, FIELD_Y + e->y + 2, 1, FIELD_H - 2 - e->y, HUE(HUE_GREY) + shade[k]);
}

void *fame_show(void)
{
    uint8_t n;

    scene_draw(SCENE(SCENE_FRAME, LIGHT_BLUE));
    for (n = 0; n != 3; ++n) {
        pole(n);
        flag_make(n);
        entry[n].at = entry[n].y + 1;
        flag_put(n);
        score_put(n, 1);
    }
    return 0;
}

/* ---- a name ---- */

BANK_ARRAY(char, name, NAME);
static uint8_t at_col, at_row, wait;

static void cell_char(uint8_t x, uint8_t y, char c)
{
    text_put_at(FIELD_X + x + 4, FIELD_Y + y, 0x30, &c, 1);
}

static void name_put(void)
{
    uint8_t n;

    for (n = 0; n != NAME; ++n) {
        if (name[n] == '_') {
            box_restore(FIELD_X + 0x4C + (n << 4), (uint8_t)(FIELD_Y + 0xB0), 8, 8);
            box_fill(FIELD_X + 0x4C + (n << 4), (uint8_t)(FIELD_Y + 0xB7), 8, 1, HUE(HUE_DARK));
        } else
            cell_char(0x48 + (n << 4), 0xB0, name[n]);
    }
}

static void lines_put(uint16_t at, uint8_t x)
{
    uint8_t dx;

    while ((dx = orig8(at)) != 0xFF) {
        box_fill(FIELD_X + x + dx, FIELD_Y + 0x90 + orig8(at + 1), orig8(at + 2), 1, HUE(HUE_DARK));
        at += 3;
    }
}

/* A bracket above and one below the character. */
static void bracket(uint8_t on)
{
    uint8_t w = at_row == 2 && at_col >= 10 ? 28 : 12, y = FIELD_Y + (at_row << 4) + 0x6D, k;
    uint16_t x = FIELD_X + (at_col << 4) + 0x12;

    for (k = 0; k != 2; ++k, y += 11) {
        if (!on) {
            box_restore(x, y, w, 3);
            continue;
        }
        box_fill(x, k ? y + 2 : y, w, 1, HUE(HUE_RED) + 6);
        box_fill(x, y, 1, 3, HUE(HUE_RED) + 6);
        box_fill(x + w - 1, y, 1, 3, HUE(HUE_RED) + 6);
    }
}

static void bracket_move(uint8_t forward)
{
    bracket(0);
    if (forward) {
        if (at_row == 2 && at_col == LAST)
            at_row = at_col = 0;
        else if (at_row == 2 && at_col == 10)
            at_col = LAST;
        else if (++at_col == 14) {
            at_col = 0;
            ++at_row;
        }
    } else if (at_row == 2 && at_col == LAST)
        at_col = 10;
    else if (at_col)
        --at_col;
    else if (at_row) {
        --at_row;
        at_col = 13;
    } else {
        at_row = 2;
        at_col = LAST;
    }
    bracket(1);
}

/* The name goes to the middle of its seven places. */
static void name_centre(void)
{
    uint8_t left = 0, right = 0, n, by;

    for (n = 0; n != NAME; ++n)
        if (name[n] == '_')
            name[n] = ' ';
    while (left != NAME && name[left] == ' ')
        ++left;
    while (right != NAME && name[NAME - 1 - right] == ' ')
        ++right;
    if (left > right) {
        by = (left - right + 1) >> 1;
        for (n = 0; n != NAME; ++n)
            name[n] = n + by < NAME ? name[n + by] : ' ';
    } else {
        by = (right - left) >> 1;
        for (n = NAME; n--; )
            name[n] = n >= by ? name[n - by] : ' ';
    }
}

static void name_enter(uint16_t heading)
{
    uint8_t n, k, c, at = 0;
    uint16_t list = TEXTS_HELP, record;

    scene_draw(SCENE(SCENE_FRAME, LIGHT_AMBER));
    text(heading);
    while ((record = orig16(list))) {
        text(record);
        list += 2;
    }
    for (n = 0; n != 42; ++n) {
        c = orig8(GRID + n);
        if (c >= ' ')
            cell_char(0x10 + ((n % 14) << 4), 0x70 + ((n / 14) << 4), c);
    }
    lines_put(WORD_RUB, 0xB7);
    lines_put(WORD_END, 0xD7);
    memset(name, '_', NAME);
    name_put();
    at_col = at_row = 0;
    bracket(1);
    wait = 0x70;
    for (;;) {
        tick();
        k = controls_read();
        if (!k) {
            wait = 0x70;
            continue;
        }
        if (k & (KEY_RIGHT | KEY_LEFT | KEY_UP | KEY_DOWN)) {
            --wait;                             /* each wait is a tick shorter */
            if ((wait & 15) != 15)
                continue;
            wait &= 0xF0;
            if (wait < 0x10)
                wait = 0x10;
            wait += wait >> 4;
            BEEP_KEY();
            bracket_move(k & (KEY_RIGHT | KEY_DOWN) ? 1 : 0);
            continue;
        }
        if (!(k & KEY_FIRE))
            continue;
        sound_beep_wait(1200, 22);
        c = orig8(GRID + at_row * 14 + at_col);
        if (c == END)
            break;
        if (c == RUB) {
            if (at)
                --at;
            name[at] = '_';
        } else {
            if (at == NAME)
                --at;
            name[at++] = c;
        }
        name_put();
        while (controls_read())
            tick();
    }
    name_centre();
}

/* ---- after a game ---- */

/* How many of the three it is better than. Their flags have to go. */
static uint8_t rank(uint16_t score)
{
    uint8_t n, r = 0;

    for (n = 3; n--; ) {
        if (score <= entry[n].score)
            break;
        ++r;
        entry[n].goes = 1;
    }
    return r;
}

static void put_in(uint16_t score, const char *who_name)
{
    uint8_t r, n;

    if (!score)
        return;
    r = rank(score);
    for (n = 2; n > 3 - r; --n) {
        entry[n].score = entry[n - 1].score;
        memcpy(entry[n].name, entry[n - 1].name, NAME);
    }
    n = 3 - r;
    entry[n].score = score;
    memcpy(entry[n].name, who_name, NAME);
}

static void flags_down(void)
{
    uint8_t n, go;

    fame_show();
    ticks_wait(50);
    for (n = 0; n != 3; ++n)
        if (entry[n].goes)
            score_put(n, 0);
    do {
        tick();
        go = 0;
        for (n = 0; n != 3; ++n)
            if (entry[n].goes) {
                if (entry[n].at >= FIELD_H) {
                    entry[n].goes = 0;
                    continue;
                }
                ++entry[n].at;
                flag_put(n);
                go = 1;
            }
    } while (go);
}

static void flags_up(void)
{
    uint8_t n, go;

    for (n = 0; n != 3; ++n)
        if (entry[n].goes)
            flag_make(n);
    ticks_wait(50);
    do {
        tick();
        go = 0;
        for (n = 0; n != 3; ++n)
            if (entry[n].goes) {
                if (entry[n].at == entry[n].y + 1) {
                    entry[n].goes = 0;
                    score_put(n, 1);
                    continue;
                }
                --entry[n].at;
                flag_put(n);
                go = 1;
            }
    } while (go);
}

void *fame_enter(void)
{
    static char one[NAME], two[NAME];
    uint8_t n, a, b = 0;
    uint16_t first = player.score, second = 0;

    for (n = 0; n != 3; ++n)
        entry[n].goes = 0;
    a = rank(first);
    if (two_players) {
        second = other.score;
        b = rank(second);
        if (a && b) {                   /* two players cannot both take the last place */
            if (a == 1 && b == 1) {
                if (first < second)
                    a = 0;
                else
                    b = 0;
            } else if (a == 1)
                a = 0;
            else if (b == 1)
                b = 0;
        }
    }
    if (!a && !b)
        return 0;
    if (a) {
        name_enter(two_players ? TEXT_WELL_ONE : TEXT_WELL_DONE);
        memcpy(one, name, NAME);
    } else
        first = 0;
    if (b) {
        name_enter(TEXT_WELL_TWO);
        memcpy(two, name, NAME);
    } else
        second = 0;
    flags_down();
    put_in(first, one);
    put_in(second, two);
    flags_up();
    return 0;
}
