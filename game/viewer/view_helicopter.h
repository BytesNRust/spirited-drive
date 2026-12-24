/* port (pursuit): the police helicopter in the race's view, drawn with the road row under it, so the hills nearer than it hide it. */
#ifndef TNFS_VIEW_HELICOPTER_H
#define TNFS_VIEW_HELICOPTER_H

#include <stdint.h>

void view_helicopter_frame(void);
void view_helicopter_row(int32_t node);

#endif
