/* port: a car's dashboard drawn past the original's 640 columns (Discussion #1067). The art is the player's own file,
 * <user folder>/dash_wide/<car>.png: 1344 x 576 RGBA, the original's 640 x 480 at (352, 96); transparent where the
 * original (or the view through the glass) shows, soft alpha where the art fades into it. */
#ifndef TNFS_DASH_WIDE_H
#define TNFS_DASH_WIDE_H

#include <stddef.h>
#include <stdint.h>

enum { DASH_WIDE_W = 1344, DASH_WIDE_H = 576, DASH_WIDE_X = 352, DASH_WIDE_Y = 96 };

typedef struct {
    uint8_t *rgba;                  /* DASH_WIDE_W x DASH_WIDE_H x 4, the file's */
    uint8_t *index;                 /* each pixel's colour of the palette in use */
    uint8_t palette[768];           /* the palette `index` and `cube` were made for */
    uint8_t cube[32 * 32 * 32];     /* RGB, 5 bits a channel, to the palette's nearest usable colour */
    int made;                       /* 1: `index`, `cube` and `palette` are filled */
    uint8_t *mask;                  /* DASH_WIDE_W x DASH_WIDE_H of the dash mask's classes (dash_mask.h), NULL: none */
} DashWide;

/* The body the art shows, towards the paint `rgb` (car_paint.h's shading): the pixels `mask` (1344 x 576 RGBA) covers with half its alpha or more; a grey below white
 * in the mask (its red) is the lightness that pixel is painted as, not its own. */
void dash_wide_paint(uint8_t *rgba, const uint8_t *mask, const uint8_t rgb[3]);
/* `over` (1344 x 576 RGBA) laid on the art `rgba`, blended by its alpha; on a clear pixel its own colour and alpha. */
void dash_wide_over(uint8_t *rgba, const uint8_t *over);
/* Takes a copy of a 1344 x 576 RGBA picture; 0 when out of memory. */
int dash_wide_take(DashWide *d, const uint8_t *rgba);
void dash_wide_free(DashWide *d);
/* The art's pixel under the frame's (x, y), -1 none. */
int dash_wide_art_at(int x, int y, int width, int drop);
/* Takes a copy of DASH_WIDE_W x DASH_WIDE_H mask classes for the art taken before; 0 when out of memory. */
int dash_wide_take_mask(DashWide *d, const uint8_t *classes);
/* The art in the colours of `palette` (8 bits a channel), remade only when it changed; `usable` marks the entries it may use. */
void dash_wide_colours(DashWide *d, const uint8_t palette[768], const uint8_t usable[256]);
/* The same in the race's own colours: not the entries given to the cars (palette_world_usable). */
void dash_wide_fit(DashWide *d, const uint8_t palette[768]);
/* The art over the rows [top, bottom) of a wide frame `width` (at most DASH_WIDE_W) x 480 whose dash is `drop` lines low.
 * A see-through pixel of the frame (`key`) is not blended: the art covers it from half its alpha up. Thread safe for
 * disjoint rows. */
void dash_wide_rows(const DashWide *d, uint8_t *canvas, int width, int drop, uint8_t key, int top, int bottom);
/* The same places of a plane of classes: `cls` where the art covers half a pixel or more. With `lit` >= 0 (the gauges are lit: night) a mask's pixel takes it when marked LIT, or DIAL
 * with a colour `bright` says is a lit mark. */
void dash_wide_class_rows(const DashWide *d, uint8_t *classes, int width, int drop, uint8_t cls, int lit, int (*bright)(uint8_t entry), int top, int bottom);
/* The art over a copy of a box of that frame: `out` is `w` x `h`, its first pixel the frame's (x, y). */
void dash_wide_grab(const DashWide *d, uint8_t *out, int x, int y, int w, int h, int width, int drop);
/* The car's rear view mirror on its art, <user folder>/dash_wide/<car>.txt: a line "mirror=X Y [W]", the mirror's centre x and
 * top y in the art's pixels, and its picture's width there (the height follows; none: the game's size, *w 0). 0 when the text
 * holds no such line. */
int dash_wide_mirror_read(const char *text, size_t size, int *x, int *top, int *w);
/* That place on a frame `width` wide as the top left corner of a mirror `mirror_w` wide, kept on the frame. */
void dash_wide_mirror_at(int x, int top, int width, int drop, int mirror_w, int *out_x, int *out_y);

/* The art's wiper blade: pictures of the blade alone, 1344 x 576 RGBA, the first parked as the original draws it and the rest
 * keys of its sweep, turned on a pivot that the car's .txt names (a line "wiper=X Y", art pixels). Angles are radians, 0 to
 * the right, counter-clockwise (up on the screen). */
enum { DASH_WIDE_BLADES = 5 };
/* a picture's blade from the pivot: its direction and reach, and its angle on the glass, which the sweep goes by */
typedef struct { float angle, len, plane; } DashBladeShape;
typedef struct { float x, y, turn, scale; } DashBladePose;  /* how a picture is drawn: turned and scaled about (x, y) */
/* a polygon of the art's pixels */
enum { DASH_WIDE_HIDES = 8, DASH_WIDE_CORNERS = 8 };
typedef struct { int count, x[DASH_WIDE_CORNERS], y[DASH_WIDE_CORNERS]; } DashWidePoly;
/* the `hide=X Y X Y X Y ...` lines (3 to DASH_WIDE_CORNERS corners, held inside the art) of the art's text file: polygons of the CD's picture not to show,
 * up to `room`; their count */
int dash_wide_hide_read(const char *text, size_t size, DashWidePoly *box, int room);
int dash_wide_inside(const DashWidePoly *shape, int x, int y);   /* whether the pixel's middle is in it (even-odd) */
int dash_wide_pivot_read(const char *text, size_t size, int *x, int *y);
/* 0 when the picture holds no pixel of half alpha or more. */
int dash_wide_blade_measure(const uint8_t *rgba, int x, int y, DashBladeShape *out);
/* The car's .txt line "wiper_angles=A B C ..": the pictures' angles on the glass in degrees, parked first; how many it read. */
int dash_wide_angles_read(const char *text, size_t size, float *radians, int most);
/* The picture of `n` (the parked first) to draw at `fraction` of the sweep (0 parked .. 1 at the last key), and its turn and
 * scale: the key nearest the angle on the glass there, turned and sized to what lies between the pictures either side. */
int dash_wide_blade_pick(const DashBladeShape *shapes, int n, float fraction, float *turn, float *scale);
/* The picture, posed, over the rows [top, bottom) of the frame: only where the frame holds `only` (-1: anywhere), in the
 * art's colours (value -1) or as `value` (a plane of classes). */
void dash_wide_blade_rows(const DashWide *d, uint8_t *canvas, int width, int drop, const DashBladePose *pose, int only, int value,
                          int top, int bottom);

#endif
