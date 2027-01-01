/* test (mouth_ratio): a mouth's tunnel/open road texture ratio reads each node's own segment, on a reversed run too (the TRI and the light are both in the run's direction: no (nodes - n) remap, so
 * node 2 is segment 0 and node 5 segment 1; the remap read them as 10 (segment 2) and 7). Three segments of 4 nodes, road textures of luminance 200, 100 and 50. */
#include "viewer/mouth_ratio.h"
#include "fake_tri.h"
#include "test.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint8_t PIXELS[3];

static void texture(TrackArt *art, int slot, uint8_t index)
{
    TrackTexture *const t = &art->slots[slot][0];
    t->present = 1;
    t->bitmap.width = t->bitmap.height = 1;
    t->bitmap.payload = &PIXELS[index];
}

int main(void)
{
    static TrackArt art;
    static uint8_t file[1 << 20];
    const uint8_t slots[3] = { 0x10, 0x11, 0x12 };
    const char *const path = "test_drive_light_mouth.tri";
    CHECK(fake_tri_write_slots(path, 3, slots));
    FILE *const f = fopen(path, "rb");
    const size_t len = f != NULL ? fread(file, 1, sizeof file, f) : 0;
    if (f != NULL) fclose(f);
    remove(path);
    Tri tri;
    CHECK_EQ_INT(tri_open(&tri, file, len), TRI_OK);
    art.has_palette = 1;
    const uint8_t lum[3] = { 200, 100, 50 };
    for (int i = 0; i < 3; i++) {
        PIXELS[i] = (uint8_t)i;
        art.palette[3 * i] = art.palette[3 * i + 1] = art.palette[3 * i + 2] = lum[i];
        texture(&art, 0x10 + i, (uint8_t)i);
    }
    mouth_ratio_set_art(&art);
    mouth_ratio_set_tri(&tri);
    {
        CHECK(fabsf(mouth_ratio(NULL, 5, 2) - 0.5f) < 0.01f);   /* node 5 (segment 1) over node 2 (segment 0) */
        CHECK(fabsf(mouth_ratio(NULL, 9, 5) - 0.5f) < 0.01f);   /* segment 2 over segment 1 */
        CHECK(mouth_ratio(NULL, 5, 5) == 1.0f);
    }
    {
        /* a file's `texture_gain` draws the tunnel's road lighter: the ratio is of what is drawn, on the open road only with `open` */
        static TrackLightArt lines;
        lines.texture_gain[0x11] = 2.0f;
        mouth_ratio_set_lines(&lines);
        CHECK(fabsf(mouth_ratio(NULL, 5, 2) - 1.0f) < 0.01f);               /* 100 drawn at 200 over 200 */
        CHECK(fabsf(mouth_ratio(NULL, 9, 5) - 0.25f / 0.5f) < 0.01f);       /* node 5 is the open side: no gain there */
        CHECK(fabsf(mouth_ratio_between(9, 5, 1) - 0.25f) < 0.01f);         /* node 5 a tunnel's own: its gain */
        lines.texture_open[0x11] = 1;
        mouth_ratio_set_lines(&lines);
        CHECK(fabsf(mouth_ratio(NULL, 9, 5) - 0.25f) < 0.01f);
        mouth_ratio_set_lines(NULL);
        CHECK(fabsf(mouth_ratio(NULL, 5, 2) - 0.5f) < 0.01f);
    }
    return TEST_REPORT();
}
