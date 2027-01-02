/* port: see drive_shade.h. */
#include "viewer/drive_shade.h"

#include "race/track_geometry.h"
#include "race/track_mask.h"
#include "race/track_shade.h"

#include <stdlib.h>
#include <string.h>

static TrackLightArt kept;
static const TrackArt *shade_art;
static const Tri *shade_tri;
enum { SEGMENT_TEXTURES = 10 };
static uint8_t *swapped;   /* the texture bytes not in the track now: the painted ones, or the copies' while suspended */
static uint32_t swapped_segments;
static const uint8_t *swapped_of;   /* the track's bytes they were taken from: another track at the same address (the live view's edited one) has its own painted textures */
static int suspended;

void drive_shade_set_lines(const TrackLightArt *lines)
{
    static const TrackLightArt none;
    kept = lines != NULL ? *lines : none;
}

static uint8_t *segment_textures(void *ctx, uint32_t segment)
{
    return tri_segment_textures(ctx, segment);
}

void drive_shade_apply(TrackArt *art, const Tri *tri, const TrackNodeLight *made, const uint8_t keep[256], const char *track)
{
    if (shade_art == art) {   /* made again (the live view's time or light text): from the painted textures */
        if (!suspended) drive_shade_suspend(1);
        track_shade_free(art);
    }
    shade_art = NULL;
    free(swapped);
    swapped = NULL, swapped_segments = 0, suspended = 0;
    if (made == NULL || made->data == NULL) return;
    uint8_t *const tunnel = malloc(tri->node_count);
    if (tunnel == NULL) return;
    for (uint32_t n = 0; n < tri->node_count; n++) tunnel[n] = track_node_light_tunnel(made, n) != 0;
    swapped_segments = tri->segment_count, swapped_of = tri->data;
    swapped = calloc(swapped_segments, SEGMENT_TEXTURES);
    for (uint32_t s = 0; swapped != NULL && s < swapped_segments; s++) memcpy(swapped + (size_t)s * SEGMENT_TEXTURES, tri_segment_textures(tri, s), SEGMENT_TEXTURES);
    const TunnelLampTexture *lamps = NULL;
    const int lamp_count = track_lamps_for(track, &lamps);
    if (swapped != NULL) (void)track_shade_apply(art, &kept, tunnel, tri->node_count, keep, lamps, lamp_count, segment_textures, (void *)tri);
    free(tunnel);
    shade_art = art, shade_tri = tri;
}

void drive_shade_suspend(int suspend)
{
    if (shade_art == NULL || swapped == NULL || shade_tri->data != swapped_of || suspend == suspended) return;
    for (uint32_t s = 0; s < swapped_segments; s++) {
        uint8_t now[SEGMENT_TEXTURES], *const in_track = tri_segment_textures(shade_tri, s), *const other = swapped + (size_t)s * SEGMENT_TEXTURES;
        memcpy(now, in_track, sizeof now);
        memcpy(in_track, other, sizeof now);
        memcpy(other, now, sizeof now);
    }
    suspended = suspend;
}

void drive_shade_forget(void)
{
    free(swapped);
    swapped = NULL, shade_art = NULL, suspended = 0;
}

float drive_shade_gain(uint32_t node)
{
    return shade_art != NULL ? track_shade_node_gain(shade_art, node % shade_tri->node_count, segment_textures, (void *)shade_tri) : 1.0f;
}
