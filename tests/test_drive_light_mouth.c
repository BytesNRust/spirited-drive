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
    {
        /* a mouth's asphalt: where the next segment's road is another texture, a piece near their boundary takes that texture by a weight, half at the boundary and none two nodes away */
        const FshEntry *const mine = &art.slots[0x11][0].bitmap;
        MouthMix mix;
        CHECK(mouth_mix(mine, 0, 4, 4, 5, &mix));
        CHECK(mix.texture == &art.slots[0x10][0].bitmap);
        CHECK(mix.edge == 4);
        CHECK(fabsf(mix.weight[0] - 0.5f) < 0.001f && fabsf(mix.weight[1] - 0.25f) < 0.001f);
        CHECK(fabsf(mix.light - 0.5f) < 0.01f);   /* 100 over 200: the other texture is drawn at half the light to be seen as bright */
        CHECK(mouth_mix(mine, 5, 4, 7, 8, &mix));   /* the other end */
        CHECK(mix.texture == &art.slots[0x12][0].bitmap && mix.edge == 8);
        CHECK(fabsf(mix.weight[0] - 0.25f) < 0.001f && fabsf(mix.weight[1] - 0.5f) < 0.001f);
        CHECK(fabsf(mix.light - 2.0f) < 0.01f);
        CHECK(mouth_mix(mine, 0, 4, 8, 7, &mix));   /* drawn from the far node: each weight is its own node's */
        CHECK(fabsf(mix.weight[0] - 0.5f) < 0.001f && fabsf(mix.weight[1] - 0.25f) < 0.001f);
        CHECK(mouth_mix(mine, 1, 4, 4, 5, &mix));   /* the strip beside the road's first, each side: a wide road's outer lanes */
        CHECK(mix.texture == &art.slots[0x10][0].bitmap);
        CHECK(mouth_mix(mine, 6, 4, 4, 5, &mix));
        CHECK(!mouth_mix(mine, 2, 4, 4, 5, &mix));   /* not the walls */
        CHECK(!mouth_mix(mine, 7, 4, 4, 5, &mix));
        CHECK(!mouth_mix(&art.slots[0x12][0].bitmap, 0, 4, 4, 5, &mix));   /* a texture that is not that segment's */
        CHECK(!mouth_mix(mine, 0, 4, 8, 9, &mix));   /* a piece past the segment */
        /* the same texture on both sides: nothing to mix; the lap's first segment follows its last */
        const TrackTexture kept = art.slots[0x10][0];
        art.slots[0x10][0] = art.slots[0x11][0];
        CHECK(!mouth_mix(mine, 0, 4, 4, 5, &mix));
        art.slots[0x10][0] = kept;
        CHECK(mouth_mix(&art.slots[0x10][0].bitmap, 0, 0, 0, 1, &mix));
        CHECK(mix.texture == &art.slots[0x12][0].bitmap);
    }
    {
        /* painted lines: only the asphalt is mixed. Palette 3 and 4 two asphalts, 5 the paint; this side's line is column 1, the other's column 6 and twice the size */
        enum { W = 8, H = 4 };
        static uint8_t mine[W * H], over[4 * W * H];
        for (int i = 3; i < 6; i++) art.palette[3 * i] = art.palette[3 * i + 1] = art.palette[3 * i + 2] = (uint8_t)(i == 3 ? 80 : i == 4 ? 60 : 200);
        for (int i = 0; i < W * H; i++) mine[i] = i % W == 1 ? 5 : 3;
        for (int i = 0; i < 4 * W * H; i++) over[i] = i % (2 * W) / 2 == 6 ? 5 : 4;
        art.slots[0x11][0].bitmap = (FshEntry){ .width = W, .height = H, .payload = mine };
        art.slots[0x10][0].bitmap = (FshEntry){ .width = 2 * W, .height = 2 * H, .payload = over };
        mouth_ratio_set_art(&art);
        MouthMix mix;
        CHECK(mouth_mix(&art.slots[0x11][0].bitmap, 0, 4, 4, 5, &mix));
        CHECK(mix.texture == &art.slots[0x10][0].bitmap);
        CHECK(mix.asphalt != NULL && mix.asphalt->width == 2 * W && mix.asphalt->height == 2 * H);
        int bad = 0;
        for (int i = 0; mix.asphalt != NULL && i < 4 * W * H; i++) {
            const int column = i % (2 * W) / 2;
            bad += mix.asphalt->payload[i] != (column == 1 || column == 6 ? 0xff : 4);   /* neither side's line is drawn over, nor drawn: 0xff leaves the pixel */
        }
        CHECK_EQ_INT(bad, 0);
        const FshEntry *const made = mix.asphalt;
        CHECK(mouth_mix(&art.slots[0x11][0].bitmap, 0, 4, 5, 6, &mix));
        CHECK(mix.asphalt == made);   /* made once, not for every piece of every frame */
    }
    {
        /* where a boundary's two sides are lit alike (a tunnel's far end) the two asphalts are brought to one brightness at the boundary, each its own again two nodes away: a dither of a light and a dark one is a chequer */
        float own, other, back, forth;
        mouth_mix_gains(0.5f, 0.0f, &own, &other);   /* the other texture is twice as bright */
        CHECK(fabsf(own - 1.0f) < 0.001f && fabsf(other - 0.5f) < 0.001f);
        mouth_mix_gains(0.5f, 0.5f, &own, &other);   /* the brighter one comes down to the darker: there may be no light left to bring that one up */
        CHECK(fabsf(own - 1.0f) < 0.001f && fabsf(other - 0.5f) < 0.001f);
        mouth_mix_gains(2.0f, 0.5f, &back, &forth);   /* the same boundary from its other side */
        CHECK(fabsf(back - other) < 0.001f && fabsf(forth - own) < 0.001f);
        mouth_mix_gains(2.0f, 0.25f, &own, &other);   /* half way there, and the two still alike */
        CHECK(fabsf(own - 0.75f) < 0.001f && fabsf(other - 1.5f) < 0.001f);
        mouth_mix_gains(2.0f, 0.0f, &own, &other);
        CHECK(fabsf(own - 1.0f) < 0.001f);
    }
    return TEST_REPORT();
}
