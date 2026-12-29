/* port (live view): `tnfs --live`: a view of a track with no race, driven by Studio through stdin (live/live_wire.h), its frames written into shared
 * memory (live/live_frame.h) and its answers to stdout as lines that start "live:" */
#ifndef TNFS_LIVE_RUN_H
#define TNFS_LIVE_RUN_H

#include "viewer/track_load.h"

#include <stdint.h>

/* the shared memory's name for the next drive, which becomes a live view; NULL: none */
void live_run_wanted(const char *shm_name);
const char *live_run_name(void);
int live_run_car_hidden(void);   /* a live view whose frames draw no car */
int live_run_headlights_off(void);   /* a live view with no car, or with its headlights turned off (LIVE_LOOK) */
/* runs until QUIT or stdin's end; 0 when it could not start or the channel broke */
int live_run(Track *t, uint8_t *pixels);

#endif
