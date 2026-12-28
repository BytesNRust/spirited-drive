/* A HUD colour picked at the race's start (hud_colours.h) whose entry the lamps then set aside and recoloured keeps its colour: the track map's
 * dark grey frame came out position-light red with the Diablo and the Viper. */
#include "game/race/hud_colours.h"
#include "game/sys/palette.h"
#include "test.h"

#include <stdint.h>
#include <string.h>

enum { TAKEN = 188, OTHER_GREY = 40, FAR_GREY = 41, PLAIN = 12 };

static void colour(RacePalette *p, int entry, uint8_t r, uint8_t g, uint8_t b)
{
    p->screen_rgbx[4 * entry] = r, p->screen_rgbx[4 * entry + 1] = g, p->screen_rgbx[4 * entry + 2] = b;
}

int main(void)
{
    static RacePalette p;
    static uint8_t at_start[sizeof p.screen_rgbx];
    for (int i = 0; i < RACE_PALETTE_COLOURS; i++) p.enabled[i] = 1, colour(&p, i, 0, 250, 0);
    colour(&p, TAKEN, 105, 105, 105);
    colour(&p, OTHER_GREY, 101, 101, 101);
    colour(&p, FAR_GREY, 160, 160, 160);
    colour(&p, PLAIN, 0, 0, 200);
    memcpy(at_start, p.screen_rgbx, sizeof at_start);

    palette_emissive_set(NULL);
    CHECK_EQ_INT(hud_colour_keep(&p, at_start, TAKEN), TAKEN);   /* nothing set aside: the exe's entry */

    uint8_t aside[RACE_PALETTE_COLOURS] = { 0 };
    aside[TAKEN] = 1;
    p.enabled[TAKEN] = 0;
    colour(&p, TAKEN, 146, 12, 12);   /* the position light's red */
    palette_emissive_set(aside);
    CHECK_EQ_INT(hud_colour_keep(&p, at_start, TAKEN), OTHER_GREY);   /* the nearest usable to the colour it had, not to the red */
    CHECK_EQ_INT(hud_colour_keep(&p, at_start, PLAIN), PLAIN);

    /* and the art the HUD draws from its bank: the dial's dither shade on a taken entry came out as the lamp's colour, speckles over the face */
    static uint8_t bank[] = {
        'S', 'H', 'P', 'I', 0, 0, 0, 0, 2, 0, 0, 0, 0, 0, 0, 0,   /* two entries */
        '!', 'p', 'a', 'l', 32, 0, 0, 0,                          /* the palette, never remapped */
        't', 'a', 'c', 'h', 52, 0, 0, 0,
        0x22, 0, 0, 0, 4, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0,  TAKEN, PLAIN, TAKEN, 0xff,   /* 32 */
        0x7b, 0, 0, 0, 4, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0,  TAKEN, PLAIN, TAKEN, 0xff,   /* 52 */
    };
    hud_bank_keep(&p, at_start, bank);
    const uint8_t *const art = bank + 52 + 16;
    CHECK_EQ_INT(art[0], OTHER_GREY);
    CHECK_EQ_INT(art[1], PLAIN);
    CHECK_EQ_INT(art[2], OTHER_GREY);
    CHECK_EQ_INT(art[3], 0xff);             /* see-through stays */
    CHECK_EQ_INT(bank[32 + 16], TAKEN);     /* the '!' shapes are not pixels of the screen's */
    palette_emissive_set(NULL);
    return TEST_REPORT();
}
