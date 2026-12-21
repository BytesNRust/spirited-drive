/* port: a car's dashboard drawn past the original's 640 columns (Discussion #1067). The art is the player's own file,
 * <user folder>/dash_wide/<car>.png: 1344 x 576 RGBA, the original's 640 x 480 at (352, 96); transparent where the
 * original (or the view through the glass) shows, soft alpha where the art fades into it. */
#ifndef TNFS_DASH_WIDE_H
#define TNFS_DASH_WIDE_H

#include <stdint.h>

enum { DASH_WIDE_W = 1344, DASH_WIDE_H = 576, DASH_WIDE_X = 352, DASH_WIDE_Y = 96 };

typedef struct {
    uint8_t *rgba;                  /* DASH_WIDE_W x DASH_WIDE_H x 4, the file's */
    uint8_t *index;                 /* each pixel's colour of the palette in use */
    uint8_t palette[768];           /* the palette `index` and `cube` were made for */
    uint8_t cube[32 * 32 * 32];     /* RGB, 5 bits a channel, to the palette's nearest usable colour */
    int made;                       /* 1: `index`, `cube` and `palette` are filled */
} DashWide;

/* Takes a copy of a 1344 x 576 RGBA picture; 0 when out of memory. */
int dash_wide_take(DashWide *d, const uint8_t *rgba);
void dash_wide_free(DashWide *d);
/* The art in the colours of `palette` (8 bits a channel), remade only when it changed; `usable` marks the entries it may use. */
void dash_wide_colours(DashWide *d, const uint8_t palette[768], const uint8_t usable[256]);
/* The art over the rows [top, bottom) of a wide frame `width` (at most DASH_WIDE_W) x 480 whose dash is `drop` lines low.
 * A see-through pixel of the frame (`key`) is not blended: the art covers it from half its alpha up. Thread safe for
 * disjoint rows. */
void dash_wide_rows(const DashWide *d, uint8_t *canvas, int width, int drop, uint8_t key, int top, int bottom);
/* The same places of a plane of classes: `cls` where the art covers half a pixel or more. */
void dash_wide_class_rows(const DashWide *d, uint8_t *classes, int width, int drop, uint8_t cls, int top, int bottom);

#endif
