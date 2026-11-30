/* port: the pointer of the replay's controls on a wide screen (drive_session.h). The original draws it on the 640 frame; that frame is cut
 * into the HUD's pieces and put where each goes on the wide one, so a pointer drawn there moved with the gauge or the map and could not
 * be on the sides at all. It is put on the finished wide frame instead, where the mouse is. */
#include "viewer/drive_light.h"
#include "viewer/drive_session.h"

#include "game/gfx/blit.h"
#include "game/viewer/screen_layout.h"
#include "viewer/layer_compose.h"
#include "viewer/track_viewer.h"

#include <string.h>

enum { MOST = 64 };   /* mouse.fsh's pointers are smaller: a larger shape is cut */

static uint8_t sprite[MOST * MOST];   /* LAYER_KEY where the shape draws nothing */
static int kept, at_x, at_y;          /* on the wide frame, before the render scale */

void drive_wide_pointer(const uint8_t *shape, int x, int y)
{
    if (shape == NULL) return;
    memset(sprite, LAYER_KEY, sizeof sprite);
    const QuadTarget t = { sprite, MOST, 0, 0, MOST, MOST };
    blit_shape_at_transparent(&t, shape, 0, 0);
    at_x = x + screen_menu_left(drive_screen_width()), at_y = y;
    kept = 1;
}

/* the sprite's drawn pixels, each a block of `s` x `s` in `into` (width * s x 480 * s) */
static void stamp(uint8_t *into, int width, int s, int value)
{
    for (int row = 0; row < MOST * s; row++) {
        const int y = at_y * s + row;
        if (y < 0 || y >= SCREEN_H * s) continue;
        for (int col = 0; col < MOST * s; col++) {
            const int x = at_x * s + col;
            const uint8_t p = sprite[(row / s) * MOST + col / s];
            if (p != LAYER_KEY && x >= 0 && x < width * s) into[(size_t)y * width * s + x] = value < 0 ? p : (uint8_t)value;
        }
    }
}

void drive_wide_pointer_class(uint8_t *classes)
{
    if (kept) stamp(classes, drive_wide.width, 1, LIGHT_CLASS_HUD);
}

void drive_wide_pointer_draw(void)
{
    if (kept && drive_wide.pixels != NULL) stamp(drive_wide.pixels, drive_wide.width, drive_wide.scale > 1 ? drive_wide.scale : 1, -1);
    kept = 0;
}
