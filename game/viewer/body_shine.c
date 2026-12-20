/* port (body shine): see body_shine.h. */
#include "viewer/body_shine.h"

#include "game/race/car_envmap.h"
#include "game/race/car_shine.h"
#include "game/sys/palette.h"
#include "game/sys/port_extras.h"
#include "raster/shine_pass.h"
#include "viewer/modern_road.h"
#include "viewer/object_sink.h"

#include <string.h>

enum { CACHED = 2 };

static int enabled;
static float paint_cut;   /* Body shine: 0 Full, 1 Off (paint and glass) */

typedef struct {
    uint8_t palette[768], usable[256], emissive[256];
    int valid;
    ShineTables tables;
    EnvShine env;
} Made;

static Made made[CACHED];
static int next_made;
static const EnvShine *current_env;
static float up_in_camera[3] = { 0, 1, 0 };

void body_shine_enable(int level)
{
    enabled = level > 0;
    if (enabled) car_envmap_image();   /* the image is made at start-up, from port-made values */
}

int body_shine_enabled(void) { return enabled; }

void body_shine_paint(int position) { paint_cut = position == PAINT_SHINE_OFF ? 1.0f : position == PAINT_SHINE_SOFT ? 0.5f : 0.0f; }

/* the envmap for the palette in use, made or found: a palette met again keeps the tables it was made with */
static Made *made_for(const uint8_t palette[768])
{
    for (int i = 0; i < CACHED; i++)
        if (made[i].valid && memcmp(made[i].palette, palette, 768) == 0) return &made[i];
    Made *m = &made[next_made];
    const uint8_t *usable = palette_usable(), *emissive = palette_emissive();   /* the screen palette's usable and glowing entries */
    uint8_t rows[256];
    const Made *from = NULL;   /* the last one made: the brake lamp's flip moves unusable entries only, so its tables change in those entries' rows */
    for (int i = 0; i < CACHED; i++)
        if (made[i].valid && &made[i] != m && memcmp(made[i].emissive, emissive, 256) == 0 && modern_tables_patchable(made[i].palette, palette, made[i].usable, usable, rows)) from = &made[i];
    next_made = (next_made + 1) % CACHED;
    if (from != NULL) {
        memcpy(&m->tables, &from->tables, sizeof m->tables);
        shine_tables_patch(palette, usable, emissive, rows, &m->tables);
    } else shine_tables_make(palette, usable, emissive, &m->tables);
    memcpy(m->palette, palette, 768), memcpy(m->usable, usable, 256), memcpy(m->emissive, emissive, 256);
    m->env = shine_tables_env(&m->tables, car_envmap_image());
    m->valid = 1;
    return m;
}

void body_shine_begin(const uint8_t palette[768], const int32_t camera_matrix[9])
{
    current_env = NULL;
    if (!enabled || palette == NULL || camera_matrix == NULL) {
        object_sink_set_shine_up(NULL);
        object_sink_set_envmap(NULL);
        return;
    }
    Made *m = made_for(palette);
    m->env.paint_cut = paint_cut;
    shine_world_up(camera_matrix, up_in_camera);
    object_sink_set_shine_up(up_in_camera);   /* the envmap's sphere map is looked up against the same up */
    current_env = &m->env;
    object_sink_set_envmap(current_env);
}

void body_shine_end(void)
{
    current_env = NULL;
    object_sink_set_shine_up(NULL);
    object_sink_set_envmap(NULL);
}

const EnvShine *body_shine_env(void) { return current_env; }

const float *body_shine_up(void) { return up_in_camera; }
