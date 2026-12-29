/* The picture on Layer 2: scenes, texts and boxes.
 *
 * Layer 2 has 320 x 256 pixels in columns: pixel x, y is at y of the 256 bytes x.
 * PAGE_CLEAN has the same scene with nothing on it, so a text can go away. */
#include <stdint.h>
#include <string.h>
#include <arch/zxn.h>

#include "layer2/layer2.h"
#include "game.h"

#define LETTERS       0xDEF4        /* a to z in the original, then 0 to 9 */
#define ROM_FONT      0x3D00        /* the others, from the space on */

/* data/scenes.bin: offsets of 4 bytes, then the parts */
#define PART_LIGHTS   3

BANK_ARRAY(uint8_t, letters, 36 * 8);
BANK_ARRAY(uint8_t, rom_font, 64 * 8);
BANK_ARRAY(uint8_t, colours, 512);

static uint8_t *column(uint16_t x)
{
    ZXN_WRITE_MMU2(PAGE_L2 + (uint8_t)(x >> 5));
    return SP_PTR(WIN_A | (uint16_t)((uint8_t)x & 31) << 8);
}

static const uint8_t *clean(uint16_t x)
{
    ZXN_WRITE_MMU3(PAGE_CLEAN + (uint8_t)(x >> 5));
    return SP_PTR(WIN_B | (uint16_t)((uint8_t)x & 31) << 8);
}

/* ---- the packed file ---- */

static uint8_t from_page;
static const uint8_t *from;

static void from_start(uint8_t part)
{
    uint32_t at;

    ZXN_WRITE_MMU3(PAGE_SCENES);
    at = *(const uint32_t *)SP_PTR(WIN_B + ((uint16_t)part << 2));
    from_page = PAGE_SCENES + (uint8_t)(at >> 13);
    from = SP_PTR(WIN_B + ((uint16_t)at & 0x1FFF));
    ZXN_WRITE_MMU3(from_page);
}

static uint8_t from_next(void)
{
    uint8_t v = *from++;

    if (from == SP_PTR(WIN_B + 0x2000)) {
        from = SP_PTR(WIN_B);
        ZXN_WRITE_MMU3(++from_page);
    }
    return v;
}

static void from_take(uint8_t *to, uint16_t n)
{
    for (; n; --n)
        *to++ = from_next();
}

static void lights_out(void)
{
    uint8_t n = 0;

    ZXN_NEXTREG(REG_PALETTE_CONTROL, RPC_SELECT_LAYER_2_PALETTE_0);
    ZXN_NEXTREG(REG_PALETTE_INDEX, 0);
    do {
        ZXN_NEXTREG(REG_PALETTE_VALUE_16, 0);
        ZXN_NEXTREG(REG_PALETTE_VALUE_16, 0);
    } while (++n);
}

static void lights_on(void)
{
    uint8_t n = 0;
    const uint8_t *p = colours;

    ZXN_NEXTREG(REG_PALETTE_CONTROL, RPC_SELECT_LAYER_2_PALETTE_0);
    ZXN_NEXTREG(REG_PALETTE_INDEX, 0);
    do {
        ZXN_NEXTREGA(REG_PALETTE_VALUE_16, *p++);
        ZXN_NEXTREGA(REG_PALETTE_VALUE_16, *p++);
    } while (++n);
}

void *draw_blank(void)
{
    uint8_t page;

    for (page = 0; page != 10; ++page) {
        ZXN_WRITE_MMU2(PAGE_L2 + page);
        ZXN_WRITE_MMU3(PAGE_CLEAN + page);
        memcpy(SP_PTR(WIN_A), SP_PTR(WIN_B), 0x2000);
        sound_fill();
    }
    return 0;
}

static uint8_t light_cloth;         /* its texts are dark */

/* No packed run goes on into the next column. */
void *draw_scene(uint8_t scene)
{
    uint8_t page, n, v, *to;

    light_cloth = scene >> 4 == LIGHT_PAPER;
    from_start(PART_LIGHTS);
    for (n = scene >> 4; n; --n)
        from_take(colours, 512);
    from_take(colours, 512);
    lights_out();
    from_start(scene & 15);
    for (page = 0; page != 10; ++page) {
        ZXN_WRITE_MMU2(PAGE_CLEAN + page);
        to = SP_PTR(WIN_A);
        while (to != SP_PTR(WIN_A + 0x2000)) {
            n = from_next();
            if (n & 128) {
                n -= 125;
                v = from_next();
                do
                    *to++ = v;
                while (--n);
            } else {
                do
                    *to++ = from_next();
                while (n--);
            }
        }
        sound_fill();
    }
    draw_blank();
    lights_on();
    return 0;
}

void *draw_start(void)
{
    original_take(LETTERS, letters, 36 * 8);
    memcpy(rom_font, SP_PTR(ROM_FONT), 64 * 8);
    lights_out();
    sp_l2_mode_set(SP_L2_MODE_320, 0);
    sp_l2_320_clip_set(0, 319, 0, 255);
    sp_l2_show();
    return 0;
}

/* ---- boxes ---- */

void *draw_restore(void)
{
    uint8_t n, *to;
    uint16_t x = box_x;

    for (n = box_w; n; --n, ++x) {
        to = column(x) + box_y;
        memcpy(to, clean(x) + box_y, box_h);
    }
    return 0;
}

void *draw_box(void)
{
    uint8_t n;
    uint16_t x = box_x;

    for (n = box_w; n; --n, ++x)
        memset(column(x) + box_y, box_index, box_h);
    return 0;
}

/* ---- texts ---- */

#define DOUBLE        0x80          /* in an attribute: letters of double width */

/* The ink of the original's colours. */
static uint8_t ink_of(uint8_t attr)
{
    if (light_cloth)
        return HUE_DARK;
    switch (attr & 0x7F) {
    case 0x3A: return HUE_RED;
    case 0x39: return HUE_BLUE;
    case 0x30: return HUE_DARK;
    }
    return attr == (DOUBLE | 0x38) ? HUE_GOLD : HUE_WHITE;
}

static const uint8_t *glyph(char c)
{
    if (c >= 'a' && c <= 'z')
        return letters + ((uint16_t)(uint8_t)(c - 'a') << 3);
    if (c >= '0' && c <= '9')
        return letters + ((uint16_t)(uint8_t)(c - '0' + 26) << 3);
    if (c < ' ' || c >= 'a')
        c = ' ';
    return rom_font + ((uint16_t)(uint8_t)(c - ' ') << 3);
}

BANK_ARRAY(uint8_t, sign, 8);       /* the (c) */

/* A column of a letter: what the scene has, and then the letter with its shadow. */
static void letter_column(uint16_t x, uint8_t y, const uint8_t *g, uint8_t bit, uint8_t before, uint8_t ink)
{
    uint8_t k, *to = column(x) + y;

    memcpy(to, clean(x) + y, 8);
    for (k = 0; k != 8; ++k, ++to) {
        if (g[k] & bit)
            *to = ink + k;
        else if (before && k && g[k - 1] & before)
            *to = HUE(HUE_DARK);
    }
}

void *draw_text(void)
{
    uint16_t x = text_x;
    uint8_t y = text_y, n, bit, before, ink = HUE(ink_of(text_attr));
    uint8_t shade = (text_attr & 0x7F) == 0x60;
    const uint8_t *g;
    char c;

    for (n = 0; n != text_n; ++n) {
        c = text_line[n];
        if ((uint8_t)c == 0x7F)
            original_take(0x9F2E, sign, 8);
        g = (uint8_t)c == 0x7F ? sign : glyph(c);
        before = 0;
        for (bit = 128; bit; bit >>= 1) {
            letter_column(x++, y, g, bit, shade ? before : 0, ink);
            if (text_attr & DOUBLE)
                letter_column(x++, y, g, bit, shade ? bit : 0, ink);
            before = bit;
        }
    }
    return 0;
}
