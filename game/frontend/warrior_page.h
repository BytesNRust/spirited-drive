/* port (dep120): what the Warrior's page shows beside its figures. The CD has no showcase for it: the photos are cut at run time out of its
 * loading pictures ("traffcs<n>.qfs", never shipped), and the description is ours (notes: only what the game itself shows). */
#ifndef TNFS_WARRIOR_PAGE_H
#define TNFS_WARRIOR_PAGE_H

#include <stdint.h>

enum {
    WARRIOR_PHOTOS = 3,
    WARRIOR_SLIDE_CAR = 11,   /* drive_slide_name's car */
    /* the car's part of a 640 x 480 loading picture: under its heading, over "LOADING", inside the frame; 1.8 to 1, the big tile's shape */
    WARRIOR_CROP_X = 36, WARRIOR_CROP_Y = 124, WARRIOR_CROP_W = 568, WARRIOR_CROP_H = 316
};

/* the loading picture number of photo `n` (0 .. WARRIOR_PHOTOS - 1): the front three-quarter, the side, the drawing; the German pictures are
 * numbered otherwise */
int warrior_page_slide(int n, int german);

/* the car cut out of the picture `pixels` (w x h entries of `rgb`) as RGB (malloc'd, *cw x *ch); NULL for a picture too small */
uint8_t *warrior_page_crop(const uint8_t *pixels, int w, int h, const uint8_t rgb[768], int *cw, int *ch);

/* the description, in German or in English; ASCII only (the page's faces) */
const char *warrior_page_description(int german);

#endif
