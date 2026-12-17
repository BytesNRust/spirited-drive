/* What a clone changed against its base (editor/car_base_diff.c): nothing for an untouched one, one row per card field and handling value changed, over made-up
 * specs (no game data). */
#include "car_base_diff.h"

#include "studio/fsio.h"
#include "test.h"
#include "test_tmp.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static const char SPECS[] = "0x03c\tpower\ti32\t40000\n0x0b0\tidle_rpm\ti32\t800\n0x058\tgear_limit\ti32\t7\n0x288\tshift_rpm\ti32\t0\t0\t0\t7000\t7100\t7200\t7300\t7400\n"
                            "0x088\ttorque_points\ti32\t2\n0x0b8\ttorque_curve\ti32\t100\t1200\t120\t1400\n";

int main(void)
{
    char root[256], kit[300], path[360], why[300];
    test_tmp_template(root, sizeof root, "tnfs_basediff_XXXXXX");
    if (mkdtemp(root) == NULL) return perror("mkdtemp"), 1;
    snprintf(kit, sizeof kit, "%s/kit", root);
    snprintf(path, sizeof path, "%s/specs/specs.tsv", kit);
    ExchangeError err = { { 0 } };
    CHECK(fsio_write_file(path, (const uint8_t *)SPECS, strlen(SPECS), 1, &err));

    static CarEditState now;
    static CarBorn born;
    static CarBaseRow rows[CAR_BASE_ROWS];
    snprintf(born.value[CE_SOUND_FROM], sizeof born.value[0], "supra");
    snprintf(born.value[CE_ABS], sizeof born.value[0], "yes");
    snprintf(born.paints, sizeof born.paints, "White:f4f4f2,Black:141414");
    snprintf(now.value[CE_SOUND_FROM], sizeof now.value[0], "supra");
    snprintf(now.value[CE_VERSION], sizeof now.value[0], "0.3");   /* the version and the showcase's photos are not differences */
    now.paint_count = 2;
    snprintf(now.paints[0].name, sizeof now.paints[0].name, "White"), memcpy(now.paints[0].rgb, "\xf4\xf4\xf2", 3);
    snprintf(now.paints[1].name, sizeof now.paints[1].name, "Black"), memcpy(now.paints[1].rgb, "\x14\x14\x14", 3);

    CarHandling *h = car_handling_open(kit, why, sizeof why);
    CHECK(h != NULL);
    if (h == NULL) return TEST_REPORT();
    CHECK_EQ_INT(car_base_diff(&now, &born, h, rows, CAR_BASE_ROWS), 0);   /* no base loaded: no handling rows; abs "" is the car's own file's */
    CHECK(car_handling_set_base(h, "supra", SPECS, strlen(SPECS)));
    CHECK_EQ_INT(car_base_diff(&now, &born, h, rows, CAR_BASE_ROWS), 0);

    snprintf(now.value[CE_YEAR], sizeof now.value[0], "1995");
    CHECK(car_handling_set(h, CH_IDLE_RPM, 900, why, sizeof why));
    CHECK_EQ_INT(car_base_diff(&now, &born, h, rows, CAR_BASE_ROWS), 2);
    CHECK(rows[0].field == CE_YEAR && rows[0].setting == -1 && strcmp(rows[0].text, "Year (none) -> 1995") == 0);
    CHECK(rows[1].field == -1 && rows[1].setting == CH_IDLE_RPM && strcmp(rows[1].text, "Idle rpm 800 -> 900") == 0);

    CHECK(car_handling_undo(h));
    now.value[CE_YEAR][0] = '\0';
    CHECK(car_handling_set(h, CH_POWER, 150, why, sizeof why));
    CHECK(car_handling_set(h, CH_SHIFT_2, 6000, why, sizeof why));
    const int torque[2] = { 100, 300 };
    CHECK(car_handling_set_curve(h, torque, 2, why, sizeof why));
    now.paints[1].rgb[0] = 200;
    snprintf(now.value[CE_ABS], sizeof now.value[0], "no");
    CHECK_EQ_INT(car_base_diff(&now, &born, h, rows, CAR_BASE_ROWS), 5);
    CHECK(rows[0].field == CE_ABS && strcmp(rows[0].text, "ABS yes -> no") == 0);
    CHECK(rows[1].field == CE_PAINTS && strcmp(rows[1].text, "Colors changed") == 0);
    CHECK(rows[2].setting == CH_POWER && strcmp(rows[2].text, "Power 150 % of the base's") == 0);
    CHECK(rows[3].setting == CH_SHIFT_2 && strcmp(rows[3].text, "Up from 2nd 7100 -> 6000") == 0);
    CHECK(rows[4].setting == CH_COUNT && strcmp(rows[4].text, "Torque curve redrawn") == 0);
    CHECK_EQ_INT(car_base_diff(&now, &born, h, rows, 2), 2);
    car_handling_free(h);
    return TEST_REPORT();
}
