/* port: the wheel's Calibrate screen's recorder (not in the original). While the screen is open it is given the device as it is now, again and again,
 * and keeps what it needs of the steering (the lowest and highest seen) and of each pedal (where it rests, how far it went); when the player is done
 * it turns that into the controls.cfg's cal_* values, which control_map applies first (port_controls.h). Pure: no device and no screen in it. */
#ifndef TNFS_CAL_RECORD_H
#define TNFS_CAL_RECORD_H

#include "game/sys/control_map.h"
#include "game/sys/port_controls.h"

/* a pedal must have gone this far (raw 0..65535) from where it rests to count as measured: less is a pedal nobody pressed, or noise */
enum { CAL_MIN_TRAVEL = 4096 };
/* the steering must have gone this far from the lowest to the highest, for the same reason */
enum { CAL_MIN_LOCK = 8192 };

typedef struct {
    int samples;             /* how many readings were given */
    int axes;                /* the device's axis count in the last one */
    int low[3], high[3];     /* the lowest and highest of the steering, the throttle and the brake (raw + 32768, 0..65535) */
    int rest[3];             /* the first reading of each: a pedal rests where the screen found it */
    int now[3];              /* the last reading of each: the steering's centre is where the wheel is when the player is done */
} CalRecord;

void cal_record_start(CalRecord *r);
/* one reading of the device (a gamepad's is ignored: its sticks are not measured) */
void cal_record_sample(CalRecord *r, const RawPad *raw);
/* what was measured, 0..65535 as the cal_* keys: 1 when the axis went far enough to count */
int cal_record_steer(const CalRecord *r, int out[3]);
int cal_record_pedal(const CalRecord *r, int pedal, int out[2]);   /* PEDAL_GAS or PEDAL_BRAKE */
/* the measured axes put in `c` for the device `guid` (c->pad_guid): the ones that did not count are left as they were; the number of axes put */
int cal_record_apply(const CalRecord *r, PortControls *c);
/* the calibration taken away (Restore all defaults, a new calibration of nothing) */
void cal_record_clear(PortControls *c);

#endif
