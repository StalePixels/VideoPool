/* Start-up, then the intro, the menu and the games. */
#include <stdint.h>
#include <arch/zxn.h>
#include <intrinsic.h>

#include "game.h"

uint8_t program_runs;                   /* for the tests: 0xA5 when the memory is set up */

int main(void)
{
    intrinsic_di();
    ZXN_NEXTREG(REG_TURBO_MODE, 0x03);      /* 28 MHz */
    sp_far8(boot_run, SPO_PAGE_BOOT);
    load_group(GROUP_GAME);
    scenes_load();
    CALL(VIEW, draw_start);
    CALL(VIEW, view_start);
    CALL(RULES, (sp_far16_fn_t)tables_take);
    CALL(FRONT, fame_start);
    sys_start();
    program_runs = 0xA5;
    CALL(FRONT, front_intro);
    for (;;) {
        CALL(FRONT, front_menu);
        play();
    }
}
