/* port (generated sky): gen_sky.h in the race. For a CD track with a mask of its horizon picture's land, in Restomod, the picture is drawn with its sky cut out
 * (a marker texel), the sky is painted behind it and laid under the frame at the present. */
#ifndef GAME_VIEWER_GEN_SKY_RACE_H
#define GAME_VIEWER_GEN_SKY_RACE_H

#include <stdint.h>

#include "formats/fsh.h"
#include "platform/overlay.h"

/* the race's track and time of day (LIGHT_TIME_*); NULL: none. The sky is taken where the track's mask sky.png (track_mask.h) is black */
void gen_sky_race_start(const char *track, int time, int mirrored);
/* the light on the world that goes with the race's sky (gen_sky_tint), into `tint`; 0 when the race has no mask or its hour keeps the track's light */
int gen_sky_race_tint(float tint[3]);
/* the track's horizon picture with its sky cut out and the marker in *marker; NULL when this race has no generated sky */
const FshEntry *gen_sky_race_art(const FshEntry *horz, const uint8_t palette[768], int *marker);
/* dawn and dusk: the CD's sky is another picture, the hour's own (in the track's palette): the rain's sky takes its hue from that one */
void gen_sky_race_hour_art(const FshEntry *art);
/* the way to the frame's sun or moon (gen_sky_sun_way), where the shadows are cast from; 0 when the sky has none (rain, snow) */
/* gen_sky_edge_cover of the picture gen_sky_race_art gave, `rows` of its width, and a number that changes with each cut; NULL none */
const uint8_t *gen_sky_race_edge(int *rows, unsigned *serial);

int gen_sky_race_sun(int32_t way[3]);
/* paints the frame's sky (width x height, the horizon on `line`, the view's `yaw` and its lens's `focal`, in pixels);
 * `body` (NULL: none in view) the sun's place on it, `rear_body` its place for a camera turned half round. `tilt` (sky_tilt_offsets', `most` its largest) turns
 * it with a banked road, NULL: level; the picture ends `foot` rows under the horizon, and the ground fades from its colour */
void gen_sky_race_paint(int width, int height, int line, float focal, int32_t yaw, const int32_t body[2], const int32_t rear_body[2],
                        const int *tilt, int most, int foot);
/* the two mirrors, each with a marker of its own: the inside one and the left door's */
enum { GEN_SKY_MIRROR_INSIDE, GEN_SKY_MIRROR_DOOR, GEN_SKY_MIRRORS };
/* a mirror's horizon picture, cut with its marker, for a mirror picture width x height; NULL when this race has no generated sky.
 * gen_sky_race_overlay finds that marker on the screen and lays the sky behind there, turned over as a mirror shows it */
const FshEntry *gen_sky_race_mirror(int mirror, const FshEntry *horz, const uint8_t palette[768], int width, int height, int covered);   /* `covered`: the mirror will paint the weather's sky */
/* where the picture's level row lands on the screen, 0 top .. 1 bottom, for a mirror whose frame hides part of the picture (the door's, whose sky
 * does not show the picture's width or top): after gen_sky_race_mirror */
void gen_sky_race_mirror_at(int mirror, float at);
/* the covered sky into the mirror picture's marker pixels of `box` (the picture's own, at the scale of a screen `screen_width` wide); the marker the
 * mirror's weather tables must keep is gen_sky_race_mirror_marker's, -1 when no sky was cut */
int gen_sky_race_mirror_marker(int mirror);
void gen_sky_race_mirror_overcast(int mirror, uint8_t *pixels, int pitch, const int32_t box[4], int screen_width, const uint8_t fog[3], const uint8_t rain[256],
                                  uint32_t tick, const uint8_t *flash);
/* the frame's lightning: weather_strike_age at `tick`, `level` as seen. Drawn in the covered sky painted after, and in the mirror's */
void gen_sky_race_lightning(uint32_t tick, int level);
/* rain and snow (`fog`: the weather's colour, `rain`: its table for the CD's sky): the frame's sky is the covered one, painted now; returns the marker the
 * weather's tables must keep, -1 when the frame has no generated sky. `tick` moves the clouds. At dawn and dusk the rain's sky takes the CD's hue */
int gen_sky_race_overcast(const uint8_t fog[3], const uint8_t rain[256], uint32_t tick);
/* that sky into the frame's marker pixels of `box`, in the palette's own colours, so the rain and the snow fall in front of it;
 * `flash` is the lightning's table of this frame, or NULL */
void gen_sky_race_bake(uint8_t *pixels, int pitch, const int32_t box[4], const uint8_t *flash);
/* the sun's flare (sun_flare.h) over the frame's 3D in `box`, as strong as the sun is seen on the generated sky; none at night, under a covered sky or
 * with «Particle effects» off. Clear weather only */
void gen_sky_race_flare(uint8_t *pixels, int pitch, const int32_t box[4]);
/* port (BYTES-815): and no more of it than the cockpit leaves: the 3D rows the sun's disc is on (0 with no flare to draw), and the 2D layer drawn over that
 * frame (sun_flare_open: `width` x `height`, `key` where the 3D shows), looked at after each frame for the next one's flare; NULL: nothing over the sun */
int gen_sky_race_sun_rows(int *top, int *bottom);
void gen_sky_race_sun_cover(const uint8_t *layer, int width, int height, uint8_t key);
/* the overlay to present `pixels` with: the sky under it and `next` over it; `next` itself when the frame has no generated sky */
const PlatformOverlay *gen_sky_race_overlay(const uint8_t *pixels, int width, int height, const PlatformOverlay *next);

#endif
