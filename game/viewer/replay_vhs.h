/* port (replay_vhs): a video tape's look and sound over a replay. The picture is a PlatformOverlay over the whole frame, chained over the one the frame
 * already has; the sound a low-pass and a hiss made here (no samples), over the mix. The level is Customize's VHS replay (VHS_*, port_extras.h). */
#ifndef TNFS_GAME_VIEWER_REPLAY_VHS_H
#define TNFS_GAME_VIEWER_REPLAY_VHS_H

#include "game/platform/overlay.h"
#include "game/sys/port_extras.h"

#include <stdint.h>

/* 1 when the recording is what is on screen: the race's `replay` word (a replay file) or its `phase` (the in-race replay) */
int vhs_replay_shown(int replay, int phase);

typedef struct {
    int level, width, height, clear_from;
    uint32_t step;                  /* the race's step: the noise and the time come from it */
    const PlatformOverlay *under;   /* applied first; NULL none */
    PlatformOverlay overlay;
} VhsPicture;

/* the first row of the replay's controls strip in a picture `height` rows high; `height` when the controls are hidden (a double click) */
int vhs_clear_from(int height, int hidden);

/* the overlay to present with: `under` itself when `level` is VHS_OFF. The rows from `clear_from` down are left to `under`. */
const PlatformOverlay *vhs_picture(VhsPicture *v, int level, uint32_t step, int width, int height, int clear_from, const PlatformOverlay *under);

typedef struct {
    int32_t low[2];    /* the low-pass's last value, per side, x 256 */
    uint32_t noise;    /* the hiss's generator */
} VhsSound;

/* `n` frames of 16-bit stereo muffled and hissed in place; nothing at VHS_OFF */
void vhs_sound(VhsSound *s, int level, int16_t *frames, uint32_t n);

#endif
