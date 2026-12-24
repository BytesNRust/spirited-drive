/* port (pursuit): how loud the police helicopter is and from which side, by where it is before the camera (to the right, up, ahead; 32 a metre). Pure functions. */
#ifndef TNFS_HELICOPTER_SOUND_H
#define TNFS_HELICOPTER_SOUND_H

#include <stdint.h>

/* Percent: whole within 40 m, half at 80, none from 400 on; 6 dB less in the cockpit. */
int helicopter_sound_volume(const int32_t camera[3], int cockpit);
/* The driver's pans: 0 the left alone, 0x40 the middle, 0x7f the right alone; never wholly on one side. */
int helicopter_sound_pan(const int32_t camera[3]);

#endif
