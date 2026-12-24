#include "game/viewer/view_helicopter.h"

#include "game/race/helicopter_sound.h"
#include "game/viewer/drive_audio.h"
#include "game/viewer/drive_bumper.h"
#include "game/viewer/helicopter_draw.h"
#include "viewer/drive_light.h"
#include "viewer/view_shared.h"

enum { LOOK_NODES = 80 };   /* it is looked for this far ahead of the eye */

static int32_t row = -1;    /* the road row it is drawn with this frame, -1 none */

/* the row nearest to it, from the eye's own on */
static int32_t row_under(const RaceState *race, const Helicopter *h, int32_t from)
{
    int32_t best = from;
    double best_far = -1;
    for (int32_t i = 1; i <= LOOK_NODES; i++) {
        const TriNode at = race_node(race, from + i);
        const double x = (double)at.position.x - h->place[0], z = (double)at.position.z - h->place[2], far = x * x + z * z;
        if (best_far < 0 || far < best_far) best = from + i, best_far = far;
    }
    return best;
}

static int32_t same_row(int32_t node)
{
    return node & (int32_t)(shadow_race->tri->ring_nodes - 1u);
}

/* its rotor, from where it is before the eye; silent when it is not there */
static void sound(const Helicopter *h)
{
    int32_t camera[3] = { 0, 0, 0 }, screen[2];
    if (h != NULL) (void)world_screen(h->place, camera, screen);
    drive_audio_helicopter(h != NULL ? helicopter_sound_volume(camera, shadow_race->chase.kind == DRIVE_DASH_KIND) : 0, helicopter_sound_pan(camera));
}

void view_helicopter_frame(void)
{
    row = -1;
    const int there = shadow_race != NULL && shadow_race->cops > 1 && shadow_race->pursuit.helicopter.flying;
    sound(there ? &shadow_race->pursuit.helicopter : NULL);
    if (!there) return;
    row = same_row(row_under(shadow_race, &shadow_race->pursuit.helicopter, view_eye()->node));
}

void view_helicopter_row(int32_t node)
{
    if (row < 0 || same_row(node) != row) return;
    const HelicopterHost host = { object_pixels.target, object_pixels.palette, world_screen, drive_light_night() };
    helicopter_draw(&host, &shadow_race->pursuit.helicopter, (uint32_t)shadow_race->tick);
}
