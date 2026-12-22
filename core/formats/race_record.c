/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "formats/race_record.h"

#include <math.h>

enum {
    DRAG = 0x034, WHEEL_RPM = 0x054, GEAR_LIMIT = 0x058, FINAL_DRIVE = 0x05c, WHEEL_FACTOR = 0x064, GEAR_RATIOS = 0x068, TORQUE_POINTS = 0x088,
    REDLINE = 0x0ac, TORQUE_START = 0x0b4, CURVE = 0x0b8, SHIFT_RPM = 0x288, DRIVE_RATIOS = 0x2b8, RPM_STEP = 200, POINT_STRIDE = 8,
    MOST_POINTS = (SHIFT_RPM - CURVE) / POINT_STRIDE, FORWARD = 6
};

int32_t race_record_get(const uint8_t *r, int at)
{
    return (int32_t)((uint32_t)r[at] | (uint32_t)r[at + 1] << 8 | (uint32_t)r[at + 2] << 16 | (uint32_t)r[at + 3] << 24);
}

void race_record_put(uint8_t *r, int at, double v)
{
    const uint32_t u = (uint32_t)(int32_t)v;
    for (int i = 0; i < 4; ++i) r[at + i] = (uint8_t)(u >> (8 * i));
}

double race_record_push_at(const uint8_t *pbs, double speed)
{
    const int32_t gears = race_record_get(pbs, GEAR_LIMIT), points = race_record_get(pbs, TORQUE_POINTS);
    double best = 0;
    for (int g = 0; g < gears - 2 && g < FORWARD && points > 0 && points <= MOST_POINTS; ++g) {
        const double ratio = race_record_get(pbs, GEAR_RATIOS + 4 * (g + 2)) / 65536.0;
        const double rpm = speed * (race_record_get(pbs, WHEEL_RPM) / 65536.0) * ratio;
        if (ratio <= 0 || rpm > race_record_get(pbs, REDLINE) + 1.0) continue;
        int i = (int)((rpm - race_record_get(pbs, TORQUE_START)) / RPM_STEP);
        i = i < 0 ? 0 : i >= points ? points - 1 : i;
        const double push = race_record_get(pbs, CURVE + POINT_STRIDE * i) * ratio * (race_record_get(pbs, DRIVE_RATIOS + 4 * g) / 256.0);
        if (push > best) best = push;
    }
    return best * (race_record_get(pbs, FINAL_DRIVE) / 65536.0) * (race_record_get(pbs, WHEEL_FACTOR) / 65536.0);
}

void race_record_drag(uint8_t *pbs, double speed, double donor_speed, double donor_push)
{
    const double push = race_record_push_at(pbs, speed);
    if (donor_speed > 0 && donor_push > 0 && push > 0)
        race_record_put(pbs, DRAG, round(race_record_get(pbs, DRAG) * (push / donor_push) * (donor_speed / speed) * (donor_speed / speed)));
}
