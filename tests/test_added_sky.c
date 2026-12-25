/* P10: an added track's own SIMDATA/MISC/<stem>INFO is its sky when it has been edited. A track that looks like a CD one is edited when the
 * values differ from that track's INFO, a track of its own when they differ from the template's; unedited, it shows what it always did. AL1's
 * INFO stands in for the added track's.
 *   test_added_sky SIMDATA_DIR */
#include "formats/path_case.h"
#include "formats/track_template.h"
#include "game/race/track_traits.h"
#include "game/platform/platform.h"
#include "game/viewer/track_sky.h"
#include "tests/test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#define ROOT "added_sky_root"

enum { MIDDAY = 1, INFO_MAX = 4096, EDITED_HEIGHT = 90 };

static uint8_t *al1_info;
static size_t al1_info_size;

static uint8_t *read_file(const char *simdata, const char *rel, size_t *size)
{
    char path[512];
    FILE *fp = path_find_case(simdata, rel, path, sizeof path) ? fopen(path, "rb") : NULL;
    if (fp == NULL) return NULL;
    uint8_t *data = NULL;
    const long length = fseek(fp, 0, SEEK_END) == 0 ? ftell(fp) : -1;
    if (length > 0 && fseek(fp, 0, SEEK_SET) == 0 && (data = malloc((size_t)length)) != NULL &&
        fread(data, 1, (size_t)length, fp) != (size_t)length) {
        free(data);
        data = NULL;
    }
    fclose(fp);
    *size = data != NULL ? (size_t)length : 0;
    return data;
}

/* the platform's reader on the test's own folder */
uint8_t *platform_read_file(const char *path, size_t *size)
{
    FILE *fp = fopen(path, "rb");
    if (fp == NULL) return NULL;
    uint8_t *data = malloc(INFO_MAX);
    *size = data != NULL ? fread(data, 1, INFO_MAX, fp) : 0;
    fclose(fp);
    return data;
}

void platform_free_file(uint8_t *data) { free(data); }

static int write_file(const char *rel, const void *data, size_t size)
{
    char path[256];
    snprintf(path, sizeof path, ROOT "/SIMDATA/%s", rel);
    FILE *fp = fopen(path, "wb");
    if (fp == NULL) return 0;
    const int ok = fwrite(data, 1, size, fp) == size;
    return fclose(fp) == 0 && ok;
}

/* `text` with the value line under the "#<key>" comment replaced by `value` */
static size_t with_value(const char *text, size_t size, const char *key, const char *value, char out[INFO_MAX])
{
    char copy[INFO_MAX];
    if (size >= sizeof copy) return 0;
    memcpy(copy, text, size);
    copy[size] = '\0';
    char *p = strstr(copy, key);
    if (p == NULL) return 0;
    do p = strchr(p, '\n') + 1;
    while (*p == '#' || *p == '\r' || *p == '\n');
    const size_t head = (size_t)(p - copy);
    const char *rest = p + strcspn(p, "\r\n");
    return (size_t)snprintf(out, INFO_MAX, "%.*s%s%s", (int)head, copy, value, rest);
}

/* the sky the race gets for `stem` at midday; `look` NULL: a CD track, else the added track's looks_like ("" for none) */
static TrackInfo sky_of(const char *stem, const char *look)
{
    if (look != NULL) {
        TrackPieceFields fields = { .kind = TRACK_KIND_STAGE };
        snprintf(fields.looks_like, sizeof fields.looks_like, "%s", look);
        track_traits_race_set(stem, TRACK_PICK_ADDED_FIRST, &fields);
    } else {
        track_traits_race_set(NULL, 0, NULL);
    }
    TrackInfo info;
    RacePaletteTint tint;
    track_sky_load(&info, &tint, ROOT, stem, MIDDAY);
    return info;
}

static int same_sky(const TrackInfo *a, const TrackInfo *b) { return memcmp(a, b, sizeof *a) == 0; }

static void test_a_clone(void)
{
    char edited[INFO_MAX];
    CHECK(write_file("MISC/TURINI1INFO", al1_info, al1_info_size));
    const TrackInfo stock = sky_of("AL1", NULL);
    const TrackInfo unedited = sky_of("TURINI1", "AL");
    CHECK(same_sky(&unedited, &stock));

    /* a comment is not an edit */
    char commented[INFO_MAX];
    const int n = snprintf(commented, sizeof commented, "# mine\r\n%.*s", (int)al1_info_size, (const char *)al1_info);
    CHECK(write_file("MISC/TURINI1INFO", commented, (size_t)n));
    const TrackInfo same = sky_of("TURINI1", "AL");
    CHECK(same_sky(&same, &stock));

    const size_t size = with_value((const char *)al1_info, al1_info_size, "#height far", "90", edited);
    CHECK(size > 0 && write_file("MISC/TURINI1INFO", edited, size));
    const TrackInfo own = sky_of("TURINI1", "AL");
    CHECK(own.height_far == EDITED_HEIGHT << 16);
    CHECK(stock.height_far != EDITED_HEIGHT << 16);

    /* only the edited value changes: the CD files do not hold what the game shows at midday, so the rest stays the track's own */
    TrackInfo expected = stock;
    expected.height_far = EDITED_HEIGHT << 16;
    CHECK(same_sky(&own, &expected));

    /* a tint edit reaches the colours the race is shown with, and no other value */
    char tinted[INFO_MAX];
    const size_t n2 = with_value((const char *)al1_info, al1_info_size, "#RGB TIME OF DAY VALUES", "100", tinted);
    CHECK(n2 > 0 && write_file("MISC/TURINI1INFO", tinted, n2));
    const TrackInfo changed = sky_of("TURINI1", "AL");
    int differing = 0;
    for (int g = 0; g < 3; g++)
        for (int k = 0; k < 5; k++) differing += changed.time_of_day[k][g] != stock.time_of_day[k][g];
    CHECK(differing <= 1);
    CHECK(changed.ring_y_offset == stock.ring_y_offset && changed.colour_top == stock.colour_top);
    CHECK(write_file("MISC/TURINI1INFO", edited, size));

    /* the last value (it turns the ring on): a stage's sky stays off at midday, as the exe has it */
    char ringed[INFO_MAX];
    memcpy(ringed, al1_info, al1_info_size);
    size_t last = al1_info_size;
    while (last > 0 && ringed[last - 1] != '0' && ringed[last - 1] != '1') last--;
    CHECK(last > 0);
    ringed[last - 1] = '1';
    CHECK(write_file("MISC/TURINI1INFO", ringed, al1_info_size));
    const TrackInfo on = sky_of("TURINI1", "AL");
    CHECK(on.ring == 1 && on.final_flag == 1 && on.sky_flag == stock.sky_flag);
    CHECK(write_file("MISC/TURINI1INFO", edited, size));

    /* ring type 2, a track's own panorama: the file's ring as it is, its second half mirrored, at midday too */
    char panorama[INFO_MAX];
    size_t n3 = with_value((const char *)al1_info, al1_info_size, "#ring type", "2", panorama);
    n3 = with_value(panorama, n3, "#ring y offset", "-16", panorama);
    n3 = with_value(panorama, n3, "#ring height", "112", panorama);
    CHECK(n3 > 0 && write_file("MISC/TURINI1INFO", panorama, n3));
    const TrackInfo whole = sky_of("TURINI1", "AL");
    CHECK(whole.ring == 2 && whole.sky_flag == 1 && whole.ring_y_offset == -16 && whole.ring_height == 112);
    CHECK(write_file("MISC/TURINI1INFO", edited, size));

    /* the CD's own track still takes its built-in row at midday, whatever its file says */
    CHECK(write_file("MISC/AL1INFO", edited, size));
    const TrackInfo cd = sky_of("AL1", NULL);
    CHECK(same_sky(&cd, &stock));
    CHECK(write_file("MISC/AL1INFO", al1_info, al1_info_size));
}

static void test_a_track_of_its_own(void)
{
    size_t template_size = 0;
    const char *const template_info = track_template_info(&template_size);
    remove(ROOT "/SIMDATA/MISC/TURINI1INFO");
    const TrackInfo none = sky_of("TURINI1", "");

    CHECK(write_file("MISC/TURINI1INFO", template_info, template_size));
    const TrackInfo unedited = sky_of("TURINI1", "");
    CHECK(same_sky(&unedited, &none));

    char edited[INFO_MAX];
    const size_t size = with_value(template_info, template_size, "#height far", "90", edited);
    CHECK(size > 0 && write_file("MISC/TURINI1INFO", edited, size));
    const TrackInfo own = sky_of("TURINI1", "");
    CHECK(own.height_far == EDITED_HEIGHT << 16);
}

int main(int argc, char **argv)
{
    if (argc != 2) return 2;
    mkdir(ROOT, 0777);
    mkdir(ROOT "/SIMDATA", 0777);
    mkdir(ROOT "/SIMDATA/MISC", 0777);
    al1_info = read_file(argv[1], "MISC/AL1INFO", &al1_info_size);
    CHECK(al1_info != NULL && write_file("MISC/AL1INFO", al1_info, al1_info_size));
    if (al1_info != NULL) {
        test_a_clone();
        test_a_track_of_its_own();
    }
    free(al1_info);
    track_traits_race_set(NULL, 0, NULL);
    return TEST_REPORT();
}
