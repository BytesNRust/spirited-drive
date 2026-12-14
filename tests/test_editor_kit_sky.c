/* A whole track's sky values (editor/kit_sky.h) on a kit of one info.txt, the template's.
 *   test_editor_kit_sky DIR (an empty folder to write in) */
#include "formats/track_template.h"
#include "game/race/track_info.h"
#include "kit_sky.h"
#include "test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static char kit[512];

static void write_info(const char *text, size_t size)
{
    char path[600];
    snprintf(path, sizeof path, "%s/stage1/info.txt", kit);
    FILE *fp = fopen(path, "wb");
    CHECK(fp != NULL);
    if (fp == NULL) return;
    CHECK(fwrite(text, 1, size, fp) == size);
    fclose(fp);
}

static size_t read_info(char *out, size_t cap)
{
    char path[600];
    snprintf(path, sizeof path, "%s/stage1/info.txt", kit);
    FILE *fp = fopen(path, "rb");
    if (fp == NULL) return 0;
    const size_t n = fread(out, 1, cap - 1, fp);
    out[n] = '\0';
    fclose(fp);
    return n;
}

static void test_read_and_change(void)
{
    size_t size = 0;
    const char *const info = track_template_info(&size);
    write_info(info, size);

    KitSky sky;
    char why[200] = "";
    CHECK(kit_sky_read(kit, 1, &sky, why, sizeof why));
    CHECK_EQ_INT(sky.value[KIT_SKY_HORIZON_OFFSET], -52);
    CHECK_EQ_INT(sky.value[KIT_SKY_HORIZON_HEIGHT], 100);
    CHECK_EQ_INT(sky.value[KIT_SKY_RING], 0);
    CHECK_EQ_INT(sky.value[KIT_SKY_HEIGHT], 40);
    CHECK_EQ_INT(sky.value[KIT_SKY_RADIUS], 120);
    CHECK_EQ_INT(sky.value[KIT_SKY_RED], 256);
    CHECK_EQ_INT(sky.value[KIT_SKY_SATURATION], 0);
    CHECK_EQ_INT(sky.value[KIT_SKY_BRIGHTNESS], 256);

    /* one value changes one line, the rest stays byte for byte */
    CHECK(kit_sky_set(kit, 1, KIT_SKY_HORIZON_OFFSET, -20, &sky, why, sizeof why));
    CHECK_EQ_INT(sky.value[KIT_SKY_HORIZON_OFFSET], -20);
    char now[KIT_SKY_TEXT_MAX];
    read_info(now, sizeof now);
    const char *const was = strstr(info, "-52\r\n"), *const is = strstr(now, "-20\r\n");
    CHECK(is != NULL && was != NULL && is - now == was - info);
    CHECK(strlen(now) == size && strcmp(is + 5, was + 5) == 0 && memcmp(now, info, (size_t)(was - info)) == 0);

    /* the game reads what was written */
    TrackInfo parsed = { 0 };
    CHECK(track_info_parse(&parsed, now, strlen(now)));
    CHECK_EQ_INT(parsed.ring_y_offset, -20);

    /* each field reaches its own line */
    const int set[KIT_SKY_FIELDS] = { -10, 90, 1, 130, 30, 5, 6, 200, 210, 220, 3, 230 };
    for (int f = 0; f < KIT_SKY_FIELDS; ++f) CHECK(kit_sky_set(kit, 1, (KitSkyField)f, set[f], &sky, why, sizeof why));
    for (int f = 0; f < KIT_SKY_FIELDS; ++f) CHECK_EQ_INT(sky.value[f], set[f]);
    read_info(now, sizeof now);
    CHECK(track_info_parse(&parsed, now, strlen(now)));
    CHECK_EQ_INT(parsed.ring, 1);
    CHECK_EQ_INT(parsed.ring_height, 90);
    CHECK_EQ_INT(parsed.radius_far, 130 << 16);
    CHECK_EQ_INT(parsed.height_far, 30 << 16);
    CHECK_EQ_INT(parsed.vert_offset_far, 5 << 16);
    CHECK_EQ_INT(parsed.z_offset_far, 6 << 16);
    CHECK_EQ_INT(parsed.time_of_day[0][1], 200);   /* the midday group */
    CHECK_EQ_INT(parsed.time_of_day[4][1], 230 << 8);
    CHECK_EQ_INT(parsed.time_of_day[0][0], 256);   /* the other times as they were */

    /* out of range is clamped */
    int low = 0, high = 0;
    kit_sky_range(KIT_SKY_HORIZON_HEIGHT, &low, &high);
    CHECK(kit_sky_set(kit, 1, KIT_SKY_HORIZON_HEIGHT, high + 1000, &sky, why, sizeof why));
    CHECK_EQ_INT(sky.value[KIT_SKY_HORIZON_HEIGHT], high);
}

static void test_the_ring_off_and_put_back(void)
{
    size_t size = 0;
    const char *const info = track_template_info(&size);
    char flagged[KIT_SKY_TEXT_MAX];
    memcpy(flagged, info, size);
    flagged[size] = '\0';
    char *end = flagged + size - 5;   /* the last value line, "0\r\n\r\n" */
    CHECK(strncmp(end, "0\r\n\r\n", 5) == 0);
    end[0] = '1';
    write_info(flagged, size);

    KitSky sky;
    char why[200] = "";
    CHECK(kit_sky_read(kit, 1, &sky, why, sizeof why));
    CHECK_EQ_INT(sky.value[KIT_SKY_RING], 1);   /* the last flag turns it on */
    const KitSky opened = sky;
    CHECK(kit_sky_set(kit, 1, KIT_SKY_RING, 0, &sky, why, sizeof why));
    CHECK_EQ_INT(sky.value[KIT_SKY_RING], 0);

    CHECK(kit_sky_put_back(kit, 1, opened.text, opened.size, why, sizeof why));
    char now[KIT_SKY_TEXT_MAX];
    CHECK_EQ_INT(read_info(now, sizeof now), size);
    CHECK(memcmp(now, flagged, size) == 0);
}

static void test_a_file_that_will_not_do(void)
{
    KitSky sky;
    char why[200] = "";
    write_info("#vert offset near\r\n0\r\n", 22);
    CHECK(!kit_sky_read(kit, 1, &sky, why, sizeof why));
    CHECK(why[0] != '\0');
    why[0] = '\0';
    CHECK(!kit_sky_read(kit, 2, &sky, why, sizeof why));
    CHECK(why[0] != '\0');
}

int main(int argc, char **argv)
{
    if (argc != 2) return 2;
    snprintf(kit, sizeof kit, "%s/kit", argv[1]);
    char stage[600];
    snprintf(stage, sizeof stage, "%s/stage1", kit);
    mkdir(argv[1], 0777);
    mkdir(kit, 0777);
    mkdir(stage, 0777);
    test_read_and_change();
    test_the_ring_off_and_put_back();
    test_a_file_that_will_not_do();
    return TEST_REPORT();
}
