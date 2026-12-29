/* The keyboard and the joysticks, as the original and the ROM read them. */
#include <stdint.h>
#include <z80.h>

#include "game.h"

uint8_t control = CONTROL_KEYS;
uint8_t key_left, key_right, key_fire;
uint8_t endless;

/* The code of each key, five for each half row, from CAPS SHIFT to SPACE. */
#define CODES         0x8254        /* in the original */
static uint8_t codes[40];

void keys_start(void)
{
    original_take(CODES, codes, 40);
    key_left = orig8(0xB8BE);
    key_right = orig8(0xB8BF);
    key_fire = orig8(0xB8C0);
}

#define ROW_CAPS      0xFE
#define ROW_1         0xF7
#define ROW_0         0xEF
#define ROW_SPACE     0x7F

static uint8_t row_read(uint8_t high) { return (uint8_t)~z80_inp((uint16_t)high << 8 | 0xFE) & 0x1F; }

static uint8_t down(uint8_t code)
{
    uint8_t n, high = ROW_CAPS;

    for (n = 0; n != 40; ++n) {
        if (codes[n] == code)
            return row_read(high) >> (n % 5) & 1;
        if (n % 5 == 4)
            high = high << 1 | 1;
    }
    return 0;
}

uint8_t any_key(void) { return (uint8_t)~z80_inp(0x00FE) & 0x1F; }

/* Two keys count only when one is a SHIFT, and then the other one is the key. */
uint8_t key_code(void)
{
    uint8_t n, bit, high = ROW_CAPS, r, found = KEY_NONE, shift = KEY_NONE;

    for (n = 0; n != 40; high = high << 1 | 1) {
        r = row_read(high);
        for (bit = 1; bit != 32; bit <<= 1, ++n) {
            if (!(r & bit))
                continue;
            if (n == 0 || n == 36) {
                shift = codes[n];
                continue;
            }
            if (found != KEY_NONE)
                return KEY_NONE;
            found = codes[n];
        }
    }
    return found != KEY_NONE ? found : shift;
}

uint8_t controls_read(void)
{
    uint8_t k = 0, r;

    switch (control) {
    case CONTROL_KEYS:
        if (down(key_left))
            k = KEY_LEFT;
        if (down(key_right))
            k |= KEY_RIGHT;
        if (down(key_fire))
            k |= KEY_FIRE;
        break;
    case CONTROL_INTERFACE:
        r = row_read(ROW_0);            /* 0, 9, 8, 7, 6 */
        if (r & 1)
            k = KEY_FIRE;
        if (r & 2)
            k |= KEY_UP;
        if (r & 4)
            k |= KEY_DOWN;
        if (r & 8)
            k |= KEY_RIGHT;
        if (r & 16)
            k |= KEY_LEFT;
        r = row_read(ROW_1);            /* 1, 2, 3, 4, 5 */
        if (r & 1)
            k |= KEY_LEFT;
        if (r & 2)
            k |= KEY_RIGHT;
        if (r & 4)
            k |= KEY_DOWN;
        if (r & 8)
            k |= KEY_UP;
        if (r & 16)
            k |= KEY_FIRE;
        break;
    case CONTROL_KEMPSTON:
        r = z80_inp(0x1F);              /* right, left, down, up, fire */
        k = r & (KEY_RIGHT | KEY_LEFT | KEY_FIRE);
        if (r & 4)
            k |= KEY_DOWN;
        if (r & 8)
            k |= KEY_UP;
        break;
    default:
        r = row_read(ROW_0);
        if (r & 4)
            k = KEY_RIGHT;              /* 8 */
        if (row_read(ROW_1) & 16)
            k |= KEY_LEFT;              /* 5 */
        if (r & 16)
            k |= KEY_DOWN;              /* 6 */
        if (r & 8)
            k |= KEY_UP;                /* 7 */
        if (!k && any_key())
            k = KEY_FIRE;               /* any other key */
    }
    if (row_read(ROW_CAPS) & 1 && row_read(ROW_SPACE) & 1)
        k |= KEY_BREAK;
    return k;
}

void keys_up(void)
{
    uint8_t held = 0;

    do {
        tick();
        if (!held && row_read(ROW_CAPS) & row_read(ROW_SPACE) & row_read(ROW_1) & row_read(ROW_0) & 1) {
            endless = !endless;
            held = 1;
        }
    } while (any_key());
}
