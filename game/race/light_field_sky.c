#include "game/race/light_field_sky.h"

/* port: the zone's slot on the node (as the track runs), when it is a mouth's step inside the tunnel */
static const TrackNodeLightTone *mouth_step(const TrackNodeLight *light, uint32_t node)
{
    if (light->tone_id == NULL || light->nodes == 0) return NULL;
    const int id = light->tone_id[track_node_light_old_node(light, node) % light->nodes];
    return id > 0 && id <= light->tone_count && light->tone[id - 1].look == 2 ? &light->tone[id - 1] : NULL;
}

float light_field_sky_share(const TrackNodeLight *light, uint32_t node)
{
    if (light == NULL || !track_node_light_tunnel(light, node)) return 1.0f;
    const TrackNodeLightTone *const step = mouth_step(light, node);
    return step != NULL ? 1.0f - (float)step->blend / 100.0f : 0.0f;
}

float light_field_sky(const TrackNodeLight *light, uint32_t node, int point)
{
    const float old = (float)track_node_light_at(light, node, point) / (float)TRACK_NODE_LIGHT_FULL;
    if (light == NULL || !light->open_tunnel || !light->look_set) return old;   /* a made light (no light file): as it is, in this phase */
    if (!track_node_light_tunnel(light, node)) return old * track_node_light_time_mean();
    double percent = light->look_light;
    float cast[3];
    track_node_light_zone_look_at(light, track_node_light_old_node(light, node), &percent, cast);
    const float share = light_field_sky_share(light, node);
    uint8_t sky = track_node_light_byte(light, node, point), fill = sky;   /* the row itself: the old light holds a tunnel's down by its walls */
    /* a 0 beyond a lit wall foot is no data, not black (track_node_light.h): the wall takes the sky its foot takes, and the whole fill */
    const int foot = point >= 3 && point <= 5 ? 2 : point >= 8 ? 7 : -1;
    if (sky == 0 && foot >= 0 && track_node_light_byte(light, node, foot) >= TRACK_NODE_LIGHT_WALL_FOOT) {
        sky = track_node_light_byte(light, node, foot);
        fill = TRACK_NODE_LIGHT_FULL;
    }
    /* with headlights at night the open road beyond their beams is drawn at the night's floor: what comes in by the mouth is that same dark sky's (the beam is added by light_field.c) */
    const float night = (float)track_node_light_open_gain_floor(light, 0, 0) / 256.0f;
    const float seen = (share * (float)sky * night * track_node_light_time_mean() + (1.0f - share) * (float)fill * (float)(percent / 100.0)) / (float)TRACK_NODE_LIGHT_FULL;
    return seen > 1.0f ? 1.0f : seen;
}
