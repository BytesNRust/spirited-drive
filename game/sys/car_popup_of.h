/* port: the pop-up headlights drawn on the car of a race (formats/car_popup.h): an added car's from its mod.ini, another's from
 * car_popup/<STEM>.txt (a mod's first, data_path.h); read once for a car and again when the mods change. NULL when it has none.
 * One of the game's own cars has them in Restomod only. */
#ifndef TNFS_CAR_POPUP_OF_H
#define TNFS_CAR_POPUP_OF_H

#include "formats/car_popup.h"

const CarPopup *car_popup_of(int car);

#endif
