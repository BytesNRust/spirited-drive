/* port (replay_vhs): a video tape's look and sound over a replay, from a small model of the signal. Picture: each row split into brightness and colour
 * (YIQ); the brightness low-passed and its edges ringing, the colour smeared far more, later and a line down; colour noise in streaks, rare white
 * dropouts, each line a pixel aside, the head switching's torn lines at the foot, a tracking band now and then. It is a PlatformOverlay over the whole
 * frame, chained over the one the frame already has. Sound: a low-pass, hiss and a wavering pitch (wow and flutter), over the mix. The level is
 * Customize's VHS replay (VHS_*, port_extras.h). */
#ifndef TNFS_GAME_VIEWER_REPLAY_VHS_H
#define TNFS_GAME_VIEWER_REPLAY_VHS_H

#include "game/platform/overlay.h"
#include "game/sys/port_extras.h"

#include <stddef.h>
#include <stdint.h>

/* 1 when the recording is what is on screen: the race's `replay` word (a replay file) or its `phase` (the in-race replay) */
int vhs_replay_shown(int replay, int phase);

/* what the deck is doing: the label, and the tracking band that stays on while it is not just playing. CATCHING is the replay running up to
 * where it was asked to go, labelled PLAY. */
enum { VHS_PLAYING, VHS_CATCHING, VHS_PAUSED, VHS_REWINDING, VHS_FORWARDING };

/* from the race's `phase`, the replay control held down (REPLAY_*, 0 none) and whether the tick count is held (the pause button) */
int vhs_deck(int phase, int button, int held);

/* the top row of the tracking band in a picture `height` rows high, or -1: now and then, and always while `searching` */
int vhs_band(uint32_t step, int searching, int height);

enum { VHS_NOISE_SHIFTS = 256, VHS_NOISE_SCALE = 8 };   /* where a line starts in the grain's strip, and the largest render scale's taps */

/* the deck's counter at race step `step`: the race's clock (the HUD's and the replay controls'), 0 at the green light and negative before it */
void vhs_counter(uint32_t step, char *out, size_t size);

/* the deck's on-screen display (label and time), Customize's VHS replay display */
typedef struct {
    uint32_t step, since;   /* the last step seen; the one the display came up at */
    int watching;           /* a replay was on the tape at the last step */
} VhsDisplay;

/* told of every step: 1 the display is on screen. Without `fades` it always is over a tape; with it, five seconds into playing it goes, and it is back while the deck does
 * anything else, when the recording starts again and on the next replay. */
int vhs_display(VhsDisplay *d, int fades, int level, uint32_t step, int deck);

typedef struct {
    int level, width, height, clear_from;
    int no_letters;                 /* the display is off (vhs_display), the tape stays */
    uint32_t step;                  /* the race's step: the noise and the time come from it */
    uint32_t moved;                 /* the noise's own count: the step, running on while a held tape's step stands */
    uint32_t held, step_before;
    int deck, searching;            /* VHS_PLAYING..; searching: any of them but playing */
    int band;                       /* the tracking band's top row, -1 none */
    const PlatformOverlay *under;   /* applied first; NULL none */
    PlatformOverlay overlay;
    int16_t noise[PLATFORM_OVERLAY_ROW + VHS_NOISE_SHIFTS * VHS_NOISE_SCALE];   /* this step's grain */
} VhsPicture;

/* the first row of the replay's controls strip in a picture `height` rows high; `height` when the controls are hidden (a double click) */
int vhs_clear_from(int height, int hidden);

/* the overlay to present with: `under` itself when `level` is VHS_OFF. The rows from `clear_from` down are left to `under`. */
const PlatformOverlay *vhs_picture(VhsPicture *v, int level, uint32_t step, int width, int height, int clear_from, int deck,
                                   const PlatformOverlay *under);

enum { VHS_DELAY = 1024 };   /* the delay line the wavering pitch reads from, in frames (a power of two) */

typedef struct {
    int32_t low[2];    /* the low-pass's last value, per side, x 256 */
    uint32_t noise;    /* the hiss's generator */
    int16_t ring[VHS_DELAY][2];
    uint32_t at;       /* frames written */
    uint32_t wow, flutter;   /* the two waves' phases */
    int playing;       /* the line holds this tape's sound */
} VhsSound;

/* `n` frames of 16-bit stereo, at the mixer's rate (MIX_RATE), put on the tape in place; nothing at VHS_OFF */
void vhs_sound(VhsSound *s, int level, int16_t *frames, uint32_t n);

#endif
