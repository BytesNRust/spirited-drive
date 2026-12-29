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
    const float row = (float)track_node_light_byte(light, node, point) / (float)TRACK_NODE_LIGHT_FULL;   /* the row itself: the old light holds a tunnel's down by its walls */
    const float seen = row * (share * track_node_light_time_mean() + (1.0f - share) * (float)(percent / 100.0));
    return seen > 1.0f ? 1.0f : seen;
}
