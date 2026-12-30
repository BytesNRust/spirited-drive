/* `tnfs --drive`'s cars (track_viewer_cars.c): what track_viewer.c takes from it. */
#ifndef TNFS_TRACK_VIEWER_CARS_H
#define TNFS_TRACK_VIEWER_CARS_H

#include "viewer/drive_session.h"
#include "game/race/race_replay_image.h"
#include "game/sys/car_looks.h"
#include "game/sys/port_extras.h"

#include <stddef.h>
#include <stdint.h>

extern const ReplayRace *replay_of;   /* the replay played back, its file replay_file; NULL a race */

void drive_slide(void *user, int32_t picture, int32_t car);
const CarPdn *drive_load(void *user, Car *car, RaceState *race);
/* port (traffic colours): once a frame, before drawing: repaints the traffic cars that came back onto the road (race->port_comebacks) */
void drive_traffic_recolour(void);
int load_specs(const char *data_root, int model, CarSpecs *specs);
PortExtras race_extras(void);
void race_stand_in(void *user, int32_t player);
void car_stem(int model, char stem[16]);
int32_t le32_at(const uint8_t *p);
void slot_colours(int slot, int car);
/* port (ghost): the paint `slot` wears this race and an added car's skin and paint in `look`; REPLAY_PAINT_NONE with the car colours off */
int slot_worn(int slot, CarLook *look);
/* port (ghost): the colours of the car in `slot`, not one of the race's: `paint` and `look` as a file recorded them, REPLAY_PAINT_NONE the player's choice for that car now. Before drive_load. */
void ghost_colours(int slot, int car, int paint, const CarLook *look);
void rival_liveries(const RaceField *field, int player, const char *track, int replay);
int paint_dash(void *user, uint8_t *bank, size_t size);
/* port: the colour the player's car's body is painted this race, into `rgb`; 0 when it keeps its own */
int drive_cars_dash_paint(uint8_t rgb[3]);

#endif
