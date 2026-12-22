/* The sparks' picture (viewer/sparks_draw.h). Each streak is a run of small squares from its tail to its head, drawn with
 * the game's own scaled sprite, so a recorded frame replays them in its bands. */
#include "game/viewer/sparks_draw.h"

#include "game/gfx/sprite_scaled.h"

#include <stddef.h>
#include <stdlib.h>

enum { HEATS = 3, PIXEL_AT = 0x10, SHAPE_BYTES = PIXEL_AT + 1, MAX_DOTS = 64, NEAR_Z = 64, LINE_HEIGHT = 240 };

static const uint8_t WARM[HEATS][3] = { { 170, 80, 20 }, { 250, 160, 40 }, { 255, 240, 170 } };   /* by heat */

static uint8_t shapes[HEATS][SHAPE_BYTES];   /* one pixel each; they outlive the frame (the recorder replays them) */
static SparksHost host;
static const Sparks *sparks;
static uint32_t at_tick;

/* the palette's entry closest to a colour; 255 is the sprites' transparent one */
static uint8_t nearest(const uint8_t *palette, const uint8_t rgb[3])
{
    int best = 0;
    long best_d = -1;
    for (int i = 0; i < 255; i++) {
        long d = 0;
        for (int c = 0; c < 3; c++) {
            const long e = (long)palette[i * 3 + c] - rgb[c];
            d += e * e;
        }
        if (best_d < 0 || d < best_d) best = i, best_d = d;
    }
    return (uint8_t)best;
}

void sparks_draw_frame(const SparksHost *h, const Sparks *s, uint32_t tick)
{
    host = *h, sparks = s, at_tick = tick;
    for (int i = 0; i < HEATS; i++) {
        shapes[i][0] = 0x7b;
        shapes[i][4] = 1, shapes[i][6] = 1;
        shapes[i][PIXEL_AT] = nearest(h->palette, WARM[i]);
    }
}

static int on_screen(const float at[3], int32_t screen[2])
{
    const int32_t place[3] = { (int32_t)(at[0] * 65536.0f), (int32_t)(at[1] * 65536.0f), (int32_t)(at[2] * 65536.0f) };
    int32_t camera[3];
    return host.world_screen(place, camera, screen) && camera[2] >= NEAR_Z;
}

static void streak(const SparkLook *look)
{
    int32_t tail[2], head[2];
    if (!on_screen(look->tail, tail) || !on_screen(look->head, head)) return;
    const int32_t size = host.height >= 2 * LINE_HEIGHT ? host.height / LINE_HEIGHT : 1;
    const int32_t dx = head[0] - tail[0], dy = head[1] - tail[1];
    int dots = (abs(dx) > abs(dy) ? abs(dx) : abs(dy)) / size;
    if (dots >= MAX_DOTS) dots = MAX_DOTS - 1;
    int heat = (int)(look->heat * HEATS);
    heat = heat < 0 ? 0 : heat >= HEATS ? HEATS - 1 : heat;
    for (int i = 0; i <= dots; i++) {
        const int32_t x = tail[0] + (dots ? dx * i / dots : 0), y = tail[1] + (dots ? dy * i / dots : 0);
        (void)sprite_scaled(host.target, shapes[heat], size, size, x, y);
    }
}

void sparks_draw_row(int32_t node)
{
    if (sparks == NULL) return;
    for (int i = 0; i < SPARKS_MAX; i++) {
        SparkLook look;
        if (sparks->p[i].node == node && sparks_look(&sparks->p[i], at_tick, &look)) streak(&look);
    }
}
