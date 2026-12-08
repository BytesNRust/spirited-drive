/* A link race's cars, machine by machine (tier B of the lockstep's checks): each node's car sim fed the words its race took (link_sim_race_word),
 * every player's, as drive_run.c's drive_tick feeds them, on a field set up as track_viewer.c sets up a link race. The nodes run one after another,
 * not interleaved: the lockstep holds when every node's cars stand where the others' stand, frame by frame. Needs the CD's SIMDATA. */
#ifndef TNFS_TESTS_LINK_CAR_H
#define TNFS_TESTS_LINK_CAR_H

#include <stdint.h>

/* the track and the cars from SIMDATA_DIR; 0 when they are not there (the test skips) */
int link_car_load(const char *simdata);
void link_car_free(void);

/* node n's race (link_sim's, its frames run) driven again with its cars: a hash of every car's state after each frame, `frames` of them at most;
 * the frames run, 0 when the node raced none */
int link_car_run(int n, uint32_t *hashes, int frames);

#endif
