#ifndef TNFS_TRACK_EDITOR_STEPS_AT_ONCE_H
#define TNFS_TRACK_EDITOR_STEPS_AT_ONCE_H

#include "app.h"

/* A step that needs no frame, `arg` its numbers: 1 when it did what it says, 0 when it could not, -1 when `name` is not one (it takes frames). */
int steps_at_once(App *a, const char *name, const double *arg);

#endif
