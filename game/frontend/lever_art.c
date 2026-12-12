/* port: the CD's gear lever picture; see lever_art.h */
#include "game/frontend/lever_art.h"

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "formats/fsh.h"

/* the entry of `palette` below `count` nearest to the colour */
static uint8_t nearest(const uint8_t palette[768], const uint8_t *c, int count)
{
    int best = 0, best_d = -1;
    for (int i = 0; i < count; i++) {
        int d = 0;
        for (int k = 0; k < 3; k++) d += (palette[3 * i + k] - c[k]) * (palette[3 * i + k] - c[k]);
        if (best_d < 0 || d < best_d) best = i, best_d = d;
    }
    return (uint8_t)best;
}

/* the w x h bitmap `tag` names, each index through `map`; 0 when it is not there or of another size */
static int take(const Fsh *f, const char tag[4], int w, int h, const uint8_t map[256], uint8_t *out)
{
    FshEntry e;
    uint32_t j;
    if (fsh_find(f, tag, &j) != FSH_OK || fsh_entry(f, j, &e) != FSH_OK || e.type != FSH_TYPE_BITMAP || e.width != w || e.height != h ||
        e.payload_size < (size_t)w * h)
        return 0;
    for (size_t i = 0; i < (size_t)w * h; i++) out[i] = map[e.payload[i]];
    return 1;
}

int lever_art_load(ConfigBgndRead read, const uint8_t palette[768], uint8_t gate[LEVER_W * LEVER_H], uint8_t knob[LEVER_KNOB * LEVER_KNOB])
{
    static const char GATE[4] = { 'b', 'g', 'n', 'd' }, KNOB[4] = { 'k', 'n', 'o', 'b' }, PAL[4] = { '!', 'p', 'a', 'l' };
    size_t size;
    uint8_t *data = read("joycal.qfs", &size);
    if (data == NULL) return 0;
    Fsh f;
    FshEntry pal;
    uint32_t k;
    uint8_t own[768], map[256];
    int ok = fsh_open(&f, data, size) == FSH_OK && fsh_find(&f, PAL, &k) == FSH_OK && fsh_entry(&f, k, &pal) == FSH_OK &&
             fsh_palette_rgb(&pal, own) == FSH_OK;
    if (ok) {
        for (int i = 0; i < 256; i++) map[i] = nearest(palette, own + 3 * i, 256);
        ok = take(&f, GATE, LEVER_W, LEVER_H, map, gate);
        /* the knob's colours keep off the clear one */
        for (int i = 0; i < 256; i++) map[i] = i == LEVER_CLEAR ? LEVER_CLEAR : nearest(palette, own + 3 * i, LEVER_CLEAR);
        ok = ok && take(&f, KNOB, LEVER_KNOB, LEVER_KNOB, map, knob);
    }
    free(data);
    return ok;
}

void lever_art_frame(const uint8_t gate[LEVER_W * LEVER_H], const uint8_t knob[LEVER_KNOB * LEVER_KNOB], int x, int y, uint8_t frame[LEVER_W * LEVER_H])
{
    memcpy(frame, gate, (size_t)LEVER_W * LEVER_H);
    for (int v = 0; v < LEVER_KNOB; v++) {
        if (y + v < 0 || y + v >= LEVER_H) continue;
        for (int u = 0; u < LEVER_KNOB; u++)
            if (x + u >= 0 && x + u < LEVER_W && knob[v * LEVER_KNOB + u] != LEVER_CLEAR) frame[(y + v) * LEVER_W + x + u] = knob[v * LEVER_KNOB + u];
    }
}
