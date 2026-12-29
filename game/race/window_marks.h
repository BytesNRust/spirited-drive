/* port (lit areas): a developer's one-off, to carry the windows and matrix signs the code lights (window_lights.h) into the masks of those boards, so that they are
 * added and cleared in the PSD rather than in tables. With TNFS_WINDOW_MARKS=<dir> a night race writes, for each board the tables paint, the lit texels green
 * (0, 255, 0) in <dir>/<TRACK>/scenery_<NN>.png and their warm colour in scenery_<NN>_color.png. A texel already painted there is left as it is. The marks hold no
 * pixel of the game. */
#ifndef TNFS_WINDOW_MARKS_H
#define TNFS_WINDOW_MARKS_H

#include <stdint.h>

/* The texels where `before` and `after` (width x height, the board's indices) differ are the lit ones. Returns 0 on a write failure. */
int window_marks_write(const char *dir, const char *track, int scenery, const uint8_t *before, const uint8_t *after, int width, int height);

#endif
