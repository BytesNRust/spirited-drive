/* port: see drive_shade.h. */
#include "viewer/drive_shade.h"

#include "race/track_geometry.h"
#include "race/track_shade.h"

#include <stdlib.h>

static TrackLightArt kept;
static const TrackArt *shade_art;
static const Tri *shade_tri;

void drive_shade_set_lines(const TrackLightArt *lines)
{
    static const TrackLightArt none;
    kept = lines != NULL ? *lines : none;
    shade_art = NULL;
}

static uint8_t *segment_textures(void *ctx, uint32_t segment)
{
    return tri_segment_textures(ctx, segment);
}

void drive_shade_apply(TrackArt *art, const Tri *tri, const TrackNodeLight *made, const uint8_t keep[256])
{
    shade_art = NULL;
    if (made == NULL || made->data == NULL) return;
    uint8_t *const tunnel = malloc(tri->node_count);
    if (tunnel == NULL) return;
    for (uint32_t n = 0; n < tri->node_count; n++) tunnel[n] = track_node_light_tunnel(made, n) != 0;
    (void)track_shade_apply(art, &kept, tunnel, tri->node_count, keep, segment_textures, (void *)tri);
    free(tunnel);
    shade_art = art, shade_tri = tri;
}

float drive_shade_gain(uint32_t node)
{
    return shade_art != NULL ? track_shade_node_gain(shade_art, node % shade_tri->node_count, segment_textures, (void *)shade_tri) : 1.0f;
}
