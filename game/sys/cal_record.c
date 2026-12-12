#include "game/sys/cal_record.h"

#include <string.h>

/* the raw axes the three measured values are read from (control_map.c's calibrated() remaps these) */
static const int AXIS_OF[3] = { 0, 2, 3 };

void cal_record_start(CalRecord *r) { memset(r, 0, sizeof *r); }

void cal_record_sample(CalRecord *r, const RawPad *raw)
{
    if (raw->gamepad) return;
    r->axes = raw->axes;
    for (int k = 0; k < 3; k++) {
        if (raw->axes <= AXIS_OF[k]) continue;
        const int v = raw->axis[AXIS_OF[k]] + 32768;
        if (r->samples == 0) r->low[k] = r->high[k] = r->rest[k] = v;
        if (v < r->low[k]) r->low[k] = v;
        if (v > r->high[k]) r->high[k] = v;
        r->now[k] = v;
    }
    r->samples++;
}

int cal_record_steer(const CalRecord *r, int out[3])
{
    if (r->samples == 0 || r->axes <= AXIS_OF[0]) return 0;
    const int low = r->low[0], high = r->high[0], mid = r->now[0];
    if (high - low < CAL_MIN_LOCK || mid <= low || mid >= high) return 0;   /* not turned lock to lock, or not centred: the middle must be inside */
    out[0] = low, out[1] = mid, out[2] = high;
    return 1;
}

int cal_record_pedal(const CalRecord *r, int pedal, int out[2])
{
    const int k = pedal == PEDAL_GAS ? 1 : 2;
    if (r->samples == 0 || r->axes <= AXIS_OF[k]) return 0;
    const int up = r->high[k] - r->rest[k], down = r->rest[k] - r->low[k];   /* the floor is the end it went farther toward */
    const int floor = up >= down ? r->high[k] : r->low[k];
    if ((up >= down ? up : down) < CAL_MIN_TRAVEL) return 0;
    out[0] = r->rest[k], out[1] = floor;
    return 1;
}

int cal_record_apply(const CalRecord *r, PortControls *c)
{
    int steer[3], gas[2], brake[2], put = 0;
    const int has_steer = cal_record_steer(r, steer), has_gas = cal_record_pedal(r, PEDAL_GAS, gas), has_brake = cal_record_pedal(r, PEDAL_BRAKE, brake);
    if (!has_steer && !has_gas && !has_brake) return 0;
    if (strcmp(c->cal_guid, c->pad_guid) != 0) c->cal_set = 0;   /* another device's earlier measure is not kept beside this one's */
    memcpy(c->cal_guid, c->pad_guid, sizeof c->cal_guid);
    if (has_steer) memcpy(c->cal_steer, steer, sizeof steer), c->cal_set |= CAL_STEER, put++;
    if (has_gas) memcpy(c->cal_gas, gas, sizeof gas), c->cal_set |= CAL_GAS, put++;
    if (has_brake) memcpy(c->cal_brake, brake, sizeof brake), c->cal_set |= CAL_BRAKE, put++;
    return put;
}

void cal_record_clear(PortControls *c)
{
    c->cal_set = 0;
    memset(c->cal_steer, 0, sizeof c->cal_steer);
    memset(c->cal_gas, 0, sizeof c->cal_gas);
    memset(c->cal_brake, 0, sizeof c->cal_brake);
    memset(c->cal_guid, 0, sizeof c->cal_guid);
}
