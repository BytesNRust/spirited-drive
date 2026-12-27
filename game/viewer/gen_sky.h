/* port (generated sky): Restomod's sky for the CD's tracks, painted by the game and not by a picture: a gradient by the hour, clouds of the hour's own, the
 * sun or the moon with a soft edge. Pure: colours and coverage, no screen. */
#ifndef GAME_VIEWER_GEN_SKY_H
#define GAME_VIEWER_GEN_SKY_H

#include <stdint.h>

typedef enum { GEN_SKY_DAWN, GEN_SKY_DAY, GEN_SKY_DUSK, GEN_SKY_NIGHT, GEN_SKY_HOURS } GenSkyHour;

enum { GEN_SKY_CLOUD_SIDE = 512 };

/* the sky's colour `t` of the way up, 0 at the horizon and 1 at the top */
void gen_sky_colour(GenSkyHour hour, float t, uint8_t rgb[3]);
void gen_sky_cloud_colour(GenSkyHour hour, uint8_t rgb[3]);
/* the hour's cloud cover (GEN_SKY_CLOUD_SIDE squared, it tiles): 0 clear sky, 255 cloud */
void gen_sky_clouds(GenSkyHour hour, uint8_t *cover);
/* how much of the pixel at (dx, dy) from its middle a disc of radius r covers: 0..255 */
int gen_sky_disc(int dx, int dy, int r);

#endif
