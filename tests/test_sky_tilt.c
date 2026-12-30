/* viewer/sky_tilt.h: the sky turned with a banked road. */
#include "viewer/sky_tilt.h"
#include "game/race/horizon.h"
#include "game/race/track_render.h"
#include "test.h"

#include <stdlib.h>
#include <string.h>

enum { W = 640, H = 400, SHIFT = 11, YAW = 0x00300000, ROLL7 = (7 << 24) / 360 };

static int offsets(int32_t roll, int mirrored, int32_t pitch, View *view, int32_t matrix[9], int *offs)
{
    view_init(view, 0, 0, W, H, 65, 65);
    track_camera_matrix(pitch, YAW, roll, mirrored, 0x10000, matrix);
    return sky_tilt_offsets(view, SHIFT, YAW, roll, matrix, W, offs);
}

static void test_a_level_camera_leaves_the_sky(void)
{
    View view;
    int32_t matrix[9];
    int offs[W];
    CHECK(offsets(0, 0, 0x00040000, &view, matrix, offs) == 0);
    for (int x = 0; x < W; x++) CHECK(offs[x] == 0);
}

/* the sky's line is the ground's: a point far off at eye height, at either side of the view, is on it */
static void test_the_sky_follows_the_far_ground(void)
{
    for (int mirrored = 0; mirrored < 2; mirrored++)
        for (int sign = -1; sign <= 1; sign += 2) {
            View view;
            int32_t matrix[9], centre[2], side[2];
            int offs[W];
            CHECK(offsets(sign * ROLL7, mirrored, 0, &view, matrix, offs) >= 30);
            horizon_point(&view, SHIFT, YAW, matrix, centre);
            for (int way = -1; way <= 1; way += 2) {
                horizon_point(&view, SHIFT, YAW + way * ((20 << 24) / 360), matrix, side);
                CHECK(side[0] >= 0 && side[0] < W && abs(side[0] - centre[0]) > 100);
                CHECK(abs(centre[1] + offs[side[0]] - side[1]) <= 2);
            }
        }
}

static void test_a_roll_over_is_held_at_the_diagonal(void)
{
    View view;
    int32_t matrix[9];
    int offs[W];
    CHECK(offsets((80 << 24) / 360, 0, 0, &view, matrix, offs) <= W);
}

static void test_columns_move_in_the_box(void)
{
    uint8_t pixels[6 * 5];
    for (int y = 0; y < 5; y++)
        for (int x = 0; x < 6; x++) pixels[y * 6 + x] = (uint8_t)(10 * y + x);
    const int offs[6] = { 9, -2, 0, 1, 1, 9 };
    const int32_t box[4] = { 1, 1, 5, 4 };
    sky_tilt_bytes(pixels, 6, box, offs);
    CHECK(pixels[0] == 0 && pixels[5 * 6 - 1] == 45 && pixels[1 * 6 + 0] == 10 && pixels[1 * 6 + 5] == 15);   /* outside the box */
    CHECK(pixels[1 * 6 + 1] == 31 && pixels[2 * 6 + 1] == 31 && pixels[3 * 6 + 1] == 31);   /* up by 2: the bottom row repeats */
    CHECK(pixels[1 * 6 + 2] == 12 && pixels[3 * 6 + 2] == 32);
    CHECK(pixels[1 * 6 + 3] == 13 && pixels[2 * 6 + 3] == 13 && pixels[3 * 6 + 3] == 23);   /* down by 1: the top row repeats */
}

static void test_the_level_plane_is_read_tilted(void)
{
    uint32_t level[3 * 6], out[3 * 2];
    for (int i = 0; i < 3 * 6; i++) level[i] = (uint32_t)i;
    const int offs[3] = { -2, 0, 2 };
    sky_tilt_words(level + 2 * 3, 3, 2, 2, offs, out);
    CHECK(out[0] == 12 && out[1] == 7 && out[2] == 2 && out[3] == 15 && out[4] == 10 && out[5] == 5);
}

int main(void)
{
    test_a_level_camera_leaves_the_sky();
    test_the_sky_follows_the_far_ground();
    test_a_roll_over_is_held_at_the_diagonal();
    test_columns_move_in_the_box();
    test_the_level_plane_is_read_tilted();
    return TEST_REPORT();
}
