/* The tones of src/sound.c on this computer: each sample is a video line of 224
 * T-states, from 64 with the speaker off to 176 with it on. Prints them. */
#include <stdio.h>
#include <stdlib.h>
#include "../../src/sound.c"
uint8_t hz60;
void tick(void) {}
void sp_copper_load(uint16_t at, const uint16_t *list, uint16_t n) {}
void sp_copper_mode(uint8_t mode) {}
int main(int n, char **a)       /* touch KIND, or beep PITCH CYCLES */
{
    if (a[1][0] == 't') sound_touch(atoi(a[2])); else sound_beep(atoi(a[2]), atoi(a[3]));
    while (sound_busy()) {
        sound_fill();
        while (wave_in != wave_out) {
            printf("%d ", wave[wave_out]);
            wave_out = (wave_out + 1) & (WAVE - 1);
        }
    }
}
