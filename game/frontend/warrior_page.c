/* port (dep120): see warrior_page.h. */
#include "game/frontend/warrior_page.h"
#include "game/race/car_paint.h"
#include "game/sys/port_extras.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const int SLIDE[2][WARRIOR_PHOTOS] = { { 1, 2, 0 }, { 0, 2, 1 } };   /* English, German */

static const char DESCRIPTION[] =
    "The Warrior PTO E/2 is the secret car of The Need for Speed. It stays out of sight until you win a tournament or know the right code. "
    "No maker, no road test, no film: just a purple wedge with four-wheel drive, six gears and more power than any of the eight famous names. "
    "What PTO E/2 means, the game never says.";

static const char DESCRIPTION_GERMAN[] =
    "Der Warrior PTO E/2 ist das geheime Auto aus The Need for Speed. Er zeigt sich erst nach einem Turniersieg oder mit dem richtigen Code. "
    "Kein Hersteller, kein Testbericht, kein Film: nur ein violetter Keil mit Allradantrieb, Sechsganggetriebe und mehr Leistung als jeder "
    "der acht anderen. Was PTO E/2 bedeutet, sagt das Spiel nicht.";

int warrior_page_slide(int n, int german)
{
    return SLIDE[german != 0][n >= 0 && n < WARRIOR_PHOTOS ? n : 0];
}

uint8_t *warrior_page_crop(const uint8_t *pixels, int w, int h, const uint8_t rgb[768], int *cw, int *ch)
{
    if (w < WARRIOR_CROP_X + WARRIOR_CROP_W || h < WARRIOR_CROP_Y + WARRIOR_CROP_H) return NULL;
    uint8_t *out = malloc((size_t)WARRIOR_CROP_W * WARRIOR_CROP_H * 3);
    if (out == NULL) return NULL;
    for (int y = 0; y < WARRIOR_CROP_H; y++)
        for (int x = 0; x < WARRIOR_CROP_W; x++)
            memcpy(out + 3 * ((size_t)y * WARRIOR_CROP_W + x), rgb + 3 * pixels[(size_t)(WARRIOR_CROP_Y + y) * w + WARRIOR_CROP_X + x], 3);
    *cw = WARRIOR_CROP_W, *ch = WARRIOR_CROP_H;
    return out;
}

const char *warrior_page_description(int german)
{
    return german ? DESCRIPTION_GERMAN : DESCRIPTION;
}

void warrior_page_colours(CarPieceCard *c, GalleryState *s, const CarPaint *paints, int count, int choice)
{
    static const uint8_t PURPLE[3] = { 0x58, 0x1c, 0x54 };   /* sampled from its Control Central card (CONTROL/WAR1.QFS: the mean of the body's purple) */
    const int offered = count > 0 && paints != NULL;
    c->info.paint_count = offered ? count : 1;
    for (int k = 0; k < c->info.paint_count; k++) {
        snprintf(c->info.paints[k].name, sizeof c->info.paints[k].name, "%.*s", (int)sizeof c->info.paints[k].name - 1, offered ? paints[k].name : car_paint_default_name(CAR_PAINT_WARRIOR));
        memcpy(c->info.paints[k].rgb, offered ? paints[k].rgb : PURPLE, 3);
    }
    s->fixed = !offered;
    s->paint = !offered ? 1 : choice >= PAINT_CATALOGUE && choice - PAINT_CATALOGUE < count ? choice - PAINT_CATALOGUE + 1 : 0;
    c->skin_masked[0] = (uint8_t)offered;   /* Color applies to a skin with masks */
}

int warrior_page_choice(int paint)
{
    return paint > 0 ? PAINT_CATALOGUE + paint - 1 : PAINT_OWN;
}
