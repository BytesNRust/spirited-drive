#include "game/viewer/dash_box.h"

enum { LAYER_W = 640, LAYER_H = 480 };

int dash_box_start_parts(DashBox mode)
{
    return mode == DASH_BOX_MAP || mode == DASH_BOX_CLEAR;
}

int dash_box_gate_always(DashBox mode)
{
    return mode == DASH_BOX_LEVER;
}

int dash_box_shown(DashBox mode, int use_parts, int32_t gate_state, int in_car)
{
    return use_parts != 0 || (in_car && (dash_box_gate_always(mode) || gate_state != 0));
}

int32_t dash_box_gate_state_after_redraw(DashBox mode, int32_t gate_state)
{
    return dash_box_gate_always(mode) ? 0 : gate_state;
}

int dash_box_gate_rect(const uint8_t *g, const uint8_t *art, const LayerRect *map, LayerRect *rect)
{
    const int gw = g[4] | g[5] << 8, gh = g[6] | g[7] << 8, gx = (int16_t)(g[0xc] | g[0xd] << 8),
              gy = (int16_t)(g[0xe] | g[0xf] << 8);
    *rect = *map;
    if (gw <= 0 || gh <= 0 || gx < 0 || gy < 0 || gx + gw > LAYER_W || gy + gh > LAYER_H) return 1;
    LayerRect box = { gx + gw, gy + gh, gx, gy };
    for (int y = 0; y < gh; y++)
        for (int x = 0; x < gw; x++) {
            if (g[0x10 + y * gw + x] == art[(gy + y) * LAYER_W + gx + x]) continue;
            if (gx + x < box.left) box.left = gx + x;
            if (gx + x + 1 > box.right) box.right = gx + x + 1;
            if (gy + y < box.top) box.top = gy + y;
            if (gy + y + 1 > box.bottom) box.bottom = gy + y + 1;
        }
    if (box.left >= box.right || box.top >= box.bottom) return 0;
    *rect = box;
    return 1;
}
