/* port: the radar detector's place for the car of a race (formats/radar_box.h): an added car's from its mod.ini; RADAR_DASH for any other, or
 * when it says nothing that can be read. */
#ifndef TNFS_CAR_RADAR_OF_H
#define TNFS_CAR_RADAR_OF_H

#include "formats/radar_box.h"
#include "formats/speed_digits.h"

RadarBox car_radar_of(int car);

/* port (speed_digits.h): where car model `car`'s speed in figures goes; step 0 for the CD's cars and a car that does not say */
SpeedDigits car_speed_digits_of(int car);

/* port (speed_digits.h): car model `car`'s rev bar; off for the CD's cars and a car that does not say */
RpmBar car_rpm_bar_of(int car);

#endif
