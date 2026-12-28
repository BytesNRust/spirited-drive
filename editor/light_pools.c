#include "light_pools.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "formats/png.h"
#include "game/race/track_mask.h"
#include "game/race/tunnel_lamp_textures.h"

static uint8_t *read_file(const char *path, size_t *size)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL) return NULL;
    long n = -1;
    if (fseek(f, 0, SEEK_END) == 0) n = ftell(f);
    uint8_t *d = n > 0 && fseek(f, 0, SEEK_SET) == 0 ? malloc((size_t)n) : NULL;
    if (d != NULL && fread(d, 1, (size_t)n, f) != (size_t)n) free(d), d = NULL;
    fclose(f);
    if (d != NULL) *size = (size_t)n;
    return d;
}

/* a mask with a yellow texel (a lamp's mark) */
static int mask_has_lamp(const char *path)
{
    size_t size = 0;
    uint8_t *file = read_file(path, &size);
    PngImage img;
    const int ok = file != NULL && png_read(file, size, &img) == PNG_OK;
    free(file);
    if (!ok) return 0;
    int found = 0;
    for (size_t i = 0; i < (size_t)img.width * img.height && !found; ++i) {
        const uint8_t *c = img.indexed ? img.palette + 3 * img.pixels[i] : img.pixels + 4 * i;
        found = (img.indexed || c[3] != 0) && track_mask_yellow(c);
    }
    png_free(img.pixels);
    return found;
}

void light_pools_read(LightPools *out, const char *tri_path, const char *look, const char *const *mask_dirs, int dirs)
{
    memset(out, 0, sizeof *out);
    size_t size = 0;
    uint8_t *data = read_file(tri_path, &size);
    Tri tri;
    if (data == NULL || tri_open(&tri, data, size) != TRI_OK || tri.segment_count > LIGHT_POOL_SEGMENTS) {
        free(data);
        return;
    }
    uint8_t lamp_slot[256] = { 0 }, used[256] = { 0 };
    const TunnelLampTexture *own = NULL;
    const int owned = tunnel_lamp_textures_for(look, &own);
    for (int i = 0; i < owned; ++i) lamp_slot[(uint8_t)own[i].slot] = 1;
    TriSegment segment;
    for (unsigned s = 0; s < tri.segment_count; ++s)
        if (tri_segment(&tri, s, &segment) == TRI_OK)
            for (int k = 0; k < 10; ++k) used[segment.texture[k]] = 1;
    for (int slot = 0; slot < 256; ++slot)
        for (int d = 0; d < dirs && used[slot] && !lamp_slot[slot]; ++d) {
            if (mask_dirs[d][0] == '\0') continue;
            char path[2048];
            snprintf(path, sizeof path, "%s/slot_%02d.png", mask_dirs[d], slot);
            lamp_slot[slot] = (uint8_t)mask_has_lamp(path);
        }
    for (unsigned s = 0; s < tri.segment_count; ++s)
        if (tri_segment(&tri, s, &segment) == TRI_OK)
            for (int k = 0; k < 10; ++k) out->lamp[s] |= lamp_slot[segment.texture[k]];
    out->segments = tri.segment_count;
    out->known = 1;
    free(data);
}

int light_pools_in(const LightPools *pools, unsigned from, unsigned to)
{
    if (!pools->known) return 1;
    for (unsigned s = from / TRI_NODES_PER_SEGMENT; s <= to / TRI_NODES_PER_SEGMENT && s < pools->segments; ++s)
        if (pools->lamp[s]) return 1;
    return 0;
}
