/* The Handling step's values (editor/car_handling.c): one number of one row of a kit's specs TSVs read and written with every other byte of the file kept, and the CD cars'
 * range of a number, over made-up PBS files of the eight cars (no game data). */
#include "car_handling.h"

#include "formats/car_piece.h"
#include "formats/pbs.h"
#include "formats/slots.h"
#include "studio/fsio.h"
#include "test.h"
#include "test_tmp.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static char root[512];

static const char SPECS[] = "# PBS\r\n"
                            "0x03c\tpower\ti32\t500\r\n"
                            "0x068\tgear_ratio\ti32\t-10\t0\t30\t20\t15\t12\t10\t8\r\n"
                            "0x374\tgrip_front\tbytes\t0102\r\n";

static void put(const char *rel, const char *text)
{
    char path[900];
    ExchangeError err = { { 0 } };
    snprintf(path, sizeof path, "%s/%s", root, rel);
    CHECK(fsio_write_file(path, (const uint8_t *)text, strlen(text), 1, &err));
}

static int file_is(const char *rel, const char *text)
{
    char path[900];
    ExchangeError err = { { 0 } };
    size_t n = 0;
    snprintf(path, sizeof path, "%s/%s", root, rel);
    uint8_t *got = fsio_read_file(path, &n, &err);
    const int same = got != NULL && n == strlen(text) && memcmp(got, text, n) == 0;
    free(got);
    return same;
}

static void get_and_set(void)
{
    char kit[600], why[300];
    long long v = 0;
    snprintf(kit, sizeof kit, "%s/kit", root);
    put("kit/specs/specs.tsv", SPECS);
    CHECK(car_handling_get(kit, 0, "power", 0, &v) && v == 500);
    CHECK(car_handling_get(kit, 0, "gear_ratio", 0, &v) && v == -10);
    CHECK(car_handling_get(kit, 0, "gear_ratio", 7, &v) && v == 8);
    CHECK(!car_handling_get(kit, 0, "gear_ratio", 8, &v) && !car_handling_get(kit, 0, "no_such", 0, &v) && !car_handling_get(kit, 0, "grip_front", 0, &v));
    CHECK(!car_handling_get(kit, 1, "power", 0, &v));   /* no pdn.tsv */

    CHECK(car_handling_set(kit, 0, "gear_ratio", 2, 31, why, sizeof why));
    CHECK(file_is("kit/specs/specs.tsv", "# PBS\r\n"
                                         "0x03c\tpower\ti32\t500\r\n"
                                         "0x068\tgear_ratio\ti32\t-10\t0\t31\t20\t15\t12\t10\t8\r\n"
                                         "0x374\tgrip_front\tbytes\t0102\r\n"));
    CHECK(car_handling_set(kit, 0, "power", 0, -7, why, sizeof why) && car_handling_get(kit, 0, "power", 0, &v) && v == -7);

    put("kit/specs/specs.tsv", SPECS);
    CHECK(!car_handling_set(kit, 0, "power", 0, 2147483648LL, why, sizeof why) && strstr(why, "i32") != NULL);
    CHECK(!car_handling_set(kit, 0, "gear_ratio", 8, 1, why, sizeof why) && !car_handling_set(kit, 0, "no_such", 0, 1, why, sizeof why));
    CHECK(!car_handling_set(kit, 0, "grip_front", 0, 1, why, sizeof why));
    CHECK(!car_handling_set(kit, 1, "mass", 0, 1, why, sizeof why) && why[0] != '\0');
    CHECK(file_is("kit/specs/specs.tsv", SPECS));   /* a refusal changed nothing */
}

/* a CD of the eight cars whose `power` is 100 x (1 + its place) */
static void range(void)
{
    char cd[600];
    long long lo = 0, hi = 0;
    snprintf(cd, sizeof cd, "%s/cd", root);
    CHECK(!car_handling_range(cd, 0, "power", 0, &lo, &hi));
    for (int m = 0; m < 8; ++m) {
        static uint8_t record[PBS_SIZE], file[4096];
        size_t len = 0;
        memset(record, 0, sizeof record);
        record[0x3c] = (uint8_t)(100 * (m + 1)), record[0x3d] = (uint8_t)((100 * (m + 1)) >> 8);
        CHECK_EQ_INT(pbs_pack(record, file, sizeof file, &len), QFS_OK);
        char paths[CAR_PIECE_FILES][CAR_PIECE_PATH], path[900];
        ExchangeError err = { { 0 } };
        car_piece_paths(slot_stems(SLOT_CAR)[m], paths);
        snprintf(path, sizeof path, "%s/%s", cd, paths[2]);
        CHECK(fsio_write_file(path, file, len, 1, &err));
    }
    CHECK(car_handling_range(cd, 0, "power", 0, &lo, &hi) && lo == 100 && hi == 800);
    CHECK(!car_handling_range(cd, 0, "no_such", 0, &lo, &hi));
}

int main(void)
{
    char made[256];
    test_tmp_template(made, sizeof made, "tnfs_handling_XXXXXX");
    if (mkdtemp(made) == NULL) return perror("mkdtemp"), 1;
    snprintf(root, sizeof root, "%s", made);
    get_and_set();
    range();
    return TEST_REPORT();
}
