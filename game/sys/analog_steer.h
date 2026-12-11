/* The car's analog steering steps (004baff0): the lock a wheel or stick's position asks for, by its distance from the centre. */
#ifndef TNFS_ANALOG_STEER_H
#define TNFS_ANALOG_STEER_H

#include <stdint.h>

enum { ANALOG_STEER_STEPS = 33, ANALOG_STEER_FULL = 0x1c8000 };

/* The lock of position pos (-32..32; car_control.c's centred of the input word), negative to the left; outside the steps, the full lock. */
int32_t analog_steer_target(int32_t pos);

#endif
