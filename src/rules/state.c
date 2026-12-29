/* The state of the game that main memory and the banks share. */
#include "rules.h"

player_t player, other;
uint8_t large_pockets = 1, variation;
uint8_t aim_x, aim_y, power;
int8_t aim_speed;
uint8_t touched, struck, foul, shots;

uint8_t pocket_value(uint8_t pocket)
{
    uint8_t v = player.turn + pocket;

    return v > 6 ? v - 6 : v;
}
