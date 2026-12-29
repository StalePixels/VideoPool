/* The interrupt, the time, bytes of the player's file, and texts. */
#include <stdint.h>
#include <string.h>
#include <arch/zxn.h>
#include <intrinsic.h>

#include "file/file.h"
#include "irq/irq.h"
#include "game.h"

volatile uint8_t ticks;
uint8_t hz60;
uint16_t ticks_late;
uint8_t sprite_bytes[SPRITES * 5];
volatile uint8_t picture_ready;
pic_t picture_at;
uint8_t scenes_bad;

uint8_t show_balls, show_aim, show_cues, show_pen, message_on, two_players, who;
uint16_t best;
uint8_t pen_x, pen_y;

uint16_t text_x;
uint8_t text_y, text_attr, text_n;
char text_line[33];

uint16_t box_x;
uint8_t box_y, box_w, box_h, box_index;

#define BEST          0x9F49        /* in the original: the best score at the start */

static uint8_t vectors[64];
static uint8_t last_tick, sixth;
static uint8_t card[512];

/* ---- the player's file ---- */

void original_take(uint16_t address, void *to, uint16_t n)
{
    uint16_t part;
    uint8_t *p = to;

    address -= 0x8000;
    while (n) {
        part = 0x2000 - (address & 0x1FFF);
        if (part > n)
            part = n;
        ZXN_WRITE_MMU3(PAGE_GAME + (uint8_t)(address >> 13));
        memcpy(p, SP_PTR(WIN_B + (address & 0x1FFF)), part);
        p += part;
        address += part;
        n -= part;
    }
}

uint8_t orig8(uint16_t address)
{
    ZXN_WRITE_MMU3(PAGE_GAME - 4 + (uint8_t)(address >> 13));
    return *SP_PTR(WIN_B + (address & 0x1FFF));
}

uint16_t orig16(uint16_t address)
{
    uint8_t low = orig8(address);

    return low | (uint16_t)orig8(address + 1) << 8;
}

/* ---- the interrupt ---- */

static void sprites_send(void) __naked __preserves_regs(iyl,iyh)
{
__asm
    ld bc,0x303B
    xor a,a
    out (c),a
    ld hl,_sprite_bytes
    ld bc,0xC857                ; 200 bytes
    otir
    ret
__endasm;
}
/* The same in C:
static void sprites_send(void)
{
    uint8_t n;

    IO_SPRITE_SLOT = 0;
    for (n = 0; n != SPRITES * 5; ++n)
        IO_SPRITE_ATTRIBUTE = sprite_bytes[n];
}
 */

static void frame(void)
{
    if (picture_ready) {
        sprites_send();
        picture_ready = 0;
    }
    sound_frame();
    if (hz60 && ++sixth == 6) {         /* 5 ticks in 6 frames */
        sixth = 0;
        return;
    }
    ++ticks;
}

/* When the work took too long, the next tick does not wait, so the game stays on time. */
void tick(void)
{
    sound_fill();
    if (last_tick == ticks) {
        while (picture_ready)
            intrinsic_halt();
        sp_far16(view_sprites, VIEW);
        picture_ready = 1;
        while (last_tick == ticks)
            intrinsic_halt();
    } else
        ++ticks_late;
    ++last_tick;
    if ((uint8_t)(ticks - last_tick) > 5)
        last_tick = ticks;
}

void ticks_wait(uint16_t n)
{
    for (; n; --n)
        tick();
}

uint8_t random8(void) __naked __preserves_regs(b,c,d,e,iyl,iyh)
{
__asm
    ld a,r
    ld l,a
    ret
__endasm;
}
/* C has no way to read R. */

/* ---- the scenes ---- */

/* The file is before the data of SPO/OGE in the NEX. */
void scenes_load(void)
{
    uint32_t left = SCENES_SIZE;
    uint16_t n;
    uint8_t page = PAGE_SCENES, *to = SP_PTR(WIN_B);

    scenes_bad = sp_nex_data_seek(0 - left);
    while (left && !scenes_bad) {
        n = left > sizeof card ? sizeof card : (uint16_t)left;
        scenes_bad = sp_nex_data_read(card, n) != n;
        ZXN_WRITE_MMU3(page);
        memcpy(to, card, n);
        ZXN_WRITE_MMU3(11);
        to += n;
        if (to == SP_PTR(WIN_B + 0x2000)) {
            to = SP_PTR(WIN_B);
            ++page;
        }
        left -= n;
    }
}

/* ---- texts ---- */

static void text_draw(uint8_t row, uint8_t col)
{
    text_x = FIELD_X + ((uint16_t)col << 3);
    text_y = FIELD_Y + (row << 3);
    sp_far16(draw_text, VIEW);
}

void text(uint16_t record)
{
    text_as(record, orig8(record), orig8(record + 1));
}

void text_as(uint16_t record, uint8_t row, uint8_t col)
{
    text_attr = orig8(record + 2);
    text_n = orig8(record + 3);
    if (text_n > 32)
        text_n = 32;
    original_take(record + 4, text_line, text_n);
    text_draw(row, col);
}

void text_put(uint8_t row, uint8_t col, uint8_t attr, const char *s, uint8_t n)
{
    text_attr = attr;
    text_n = n;
    memcpy(text_line, s, n);
    text_draw(row, col);
}

void text_put_at(uint16_t x, uint8_t y, uint8_t attr, const char *s, uint8_t n)
{
    text_x = x;
    text_y = y;
    text_attr = attr;
    text_n = n;
    memcpy(text_line, s, n);
    sp_far16(draw_text, VIEW);
}

uint8_t digits(uint16_t n, char *to)
{
    char d[5];
    uint8_t k = 0, i;

    do {
        d[k++] = '0' + n % 10;
        n /= 10;
    } while (n);
    for (i = k; i; )
        *to++ = d[--i];
    return k;
}

void text_number(uint8_t row, uint8_t col, uint8_t attr, uint16_t n)
{
    char d[5];

    text_put(row, col, attr, d, digits(n, d));
}

/* ---- boxes ---- */

void box_restore(uint16_t x, uint8_t y, uint8_t w, uint8_t h)
{
    box_x = x;
    box_y = y;
    box_w = w;
    box_h = h;
    sp_far16(draw_restore, VIEW);
}

void scene_draw(uint8_t scene)
{
    tick();
    sp_far16_u8((sp_far16_u8_fn_t)draw_scene, scene, VIEW);
}

void box_fill(uint16_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t index)
{
    box_x = x;
    box_y = y;
    box_w = w;
    box_h = h;
    box_index = index;
    sp_far16(draw_box, VIEW);
}

void sys_start(void)
{
    uint8_t *table = vectors + (0x20 - ((uint8_t)(uint16_t)vectors & 0x1F));

    best = orig16(BEST);
    keys_start();
    hz60 = sp_video_is_60hz();
    sound_start();
    sp_irq_im2_on(table, frame);
}
