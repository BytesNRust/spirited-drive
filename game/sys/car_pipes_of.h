/* port: the exhaust pipes of the car of a race (formats/car_pipes.h): an added car's from its mod.ini, another's from car_pipes/<STEM>.txt (a mod's first,
 * data_path.h); read once for a car and again when the mods change. Never NULL. */
#ifndef TNFS_CAR_PIPES_OF_H
#define TNFS_CAR_PIPES_OF_H

#include "formats/car_pipes.h"

const CarPipes *car_pipes_of(int car);

#endif
