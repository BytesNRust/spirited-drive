/* The wide screen's calculations: widths, views, fields of view and where the HUD's pieces go. Port glue, pure. */
#ifndef TNFS_SCREEN_LAYOUT_H
#define TNFS_SCREEN_LAYOUT_H

#include "game/race/race_view.h"
#include "game/sys/port_settings.h"

#include <stdint.h>

enum { SCREEN_HEIGHT = 480, ORIGINAL_WIDTH = 640, HUD_BAR_HEIGHT = 32 };

int screen_width(ScreenFormat f);                       /* 640, 768, 854, 1120; Auto has no width of its own: port_screen_width */
/* Auto's width for a display of display_w x display_h: 480 rows times its shape, the nearest even number, from 640 (4:3) to SCREEN_AUTO_MOST (2.4 to 1,
 * the real 21:9 screens; wider ones keep bars); 854 when there is no size. */
enum { SCREEN_AUTO_MOST = 1152 };
int screen_auto_width(int display_w, int display_h);
int screen_menu_left(int width);                        /* (width - 640) / 2 */

/* The horizontal field that keeps the horizontal focal length of a 640 wide viewport with fov_x degrees in one of
 * `width` pixels; rounded to the nearest degree. */
int screen_fov_x(int fov_x_640, int width);
/* The same vertically for a viewport that goes from height_orig to height lines, plus fov_adjust degrees. */
int screen_fov_y(int fov_y_orig, int height_orig, int height, int fov_adjust);
/* The near plane's factor (16.16) for a vertical field widened from fov_y_exe to fov_y: the focal lengths' ratio, so
 * the road reaches the view's bottom as it did; 1 (65536) when the field is not wider. */
int32_t screen_near_scale(int fov_y_exe, int fov_y);
/* The flat horizon's rows (0043a028 makes their scale from the viewport's width: 2 screen rows per bitmap row at 640)
 * keep the 640's zoom on a wider screen: the scale to give horizon_tables so that its rows come out as at 640,
 * whatever `width`; `scale` (the viewport's) itself up to 640. */
int32_t screen_horizon_scale(int32_t scale, int width);

/* The 17 rows of the high mode (race_view_layouts[1]) for `width`: row 0 (cockpit) is width x 480, row 3 (outside,
 * 640x384 at y 32) is width wide with its clip box 448 lines (no strip, in 640 too; the projection keeps its 384); the 640-based rows (1, 2, 4..11) move right by
 * screen_menu_left(width); the mirror's row 12 and the unused rows stay as they are. `strip` 1 (Stock): the outside row keeps the exe's clip box too, the black strip under the view (0041e3f4). */
void screen_layouts(int width, int strip, ViewLayout out[VIEW_LAYOUTS]);

/* the outside row's clip box over the whole 480 lines, for a picture with no HUD (the Studio's live view): what was inside the old box is drawn as it was */
void screen_layouts_fill(ViewLayout out[VIEW_LAYOUTS]);

/* The cockpit art's scale (k = width / 640, 16.16) and the lines of the scaled 640x480 art cut at the top. */
typedef struct { int32_t scale; int crop_top; } CockpitScale;
CockpitScale screen_cockpit_scale(int width);
/* The mirror inside the car on the wide frame: the art's scale less some (our choice: the enlarged mirror took
 * too much of the windshield); 640 its own size. */
enum { SCREEN_MIRROR_PERCENT = 85 };
int32_t screen_mirror_scale(int width);

/* Inside the car on a wide screen the 640 dash keeps its size: its middle DASH_MIDDLE columns either side of the
 * centre as they are, the rest stretched to the screen's edges, the whole DASH_DROP lines lower with the roof's first
 * line stretched over the lines above (our choice: the field of the bumper's view, less road covered). */
enum { DASH_MIDDLE = 192, DASH_DROP = 25 };
/* port: 1: the dash has art past its sides (dash_wide.h): it keeps its size about the centre, and a column outside its 640 is -1 (left) or 640 (right); 0 the sides stretched. */
void screen_dash_extend(int on);
/* A dash with wide art follows the field of view's setting, zoomed about the frame's bottom middle: wider (+) shrinks it
 * until the whole art shows at +10 on a `width` screen, narrower (-) grows it until -10, past them as at them; 1 at 0 and
 * at 640. screen_dash_zoom sets it (1: none); the dash's columns and lines below follow it. */
double screen_dash_zoom_for(int width, int fov_adjust);
void screen_dash_zoom(double zoom);
double screen_dash_zoom_now(void);
/* A point between the pixels of the zoomed frame and where it is in the frame at no zoom ("rest", the art's and the
 * pieces' own coordinates), and back. */
double screen_dash_rest_x(int width, double x);
double screen_dash_rest_y(double y);
double screen_dash_frame_x(int width, double rest_x);
double screen_dash_frame_y(double rest_y);
/* The pixel at rest that each column (at most SCREEN_DASH_MOST_WIDTH) and line of the frame shows; past the frame's
 * edges where the dash is shrunk. */
const int *screen_dash_rest_columns(int width);
int screen_dash_rest_row(int y);
/* The dash's column (0..639) that column x of a `width` screen shows; x itself at 640. */
int screen_dash_x(int width, int x);
/* The same for a point between the pixels: `x` is a position in the screen's columns (column c's middle is c + 0.5), the answer the dash's position (0..640, column d's middle d + 0.5),
 * unclamped and with no step; screen_dash_x is its floor at a column's middle. A render scale's sub-pixels take their picture's texel from it. x itself at 640. */
double screen_dash_pos(int width, double x);
/* screen_dash_x for every column of a `width` screen (at most SCREEN_DASH_MOST_WIDTH), made once per width: the
 * per-pixel loops read it instead of the doubles */
enum { SCREEN_DASH_MOST_WIDTH = 4096 };
const int *screen_dash_columns(int width);
/* The dash's line that line y shows on a wide screen: the roof's first line under the scoreboard (HUD_BAR_HEIGHT)
 * for the lines down to DASH_DROP past it. */
int screen_dash_y(int y);

/* Row 0 (inside the car) on a wide screen: the projection the screen's width (its field widened by screen_fov_x to
 * keep the 640's focal length) and DASH_DROP lower, as the dash's middle, clipped to the whole width down to the
 * windshield's bottom moved as much; the 640 row as it is at 640. `row` is the race's live row 0 (00405630 moves it
 * for the car's eye and bonnet at the start), not the exe's table. */
ViewLayout screen_cockpit_view(int width, const ViewLayout *row);

typedef struct { int x, y; } ScreenPoint;
typedef struct {
    ScreenPoint bar_start, bar_middle, bar_end;   /* the scoreboard's three groups */
    ScreenPoint mirror, map, radar, gauge;
} HudAnchors;

/* `sizes`: width and height (x, y) of each piece, in HudAnchors order, as drawn (the mirror already scaled by k).
 * `mirror_640`: where the car's dash art puts the mirror in 640 (it differs per car: dash_points[0]). In 640 every
 * anchor is the piece's original position. */
HudAnchors screen_hud_anchors(int width, const ScreenPoint sizes[7], ScreenPoint mirror_640);

/* port (#417): where a wide screen draws the clear map, from the map's anchor: at the right as anchored, at the height 4:3 draws it (00422598's 304),
 * beside the rev counter, which every format has at one height. The opaque map keeps its anchor. */
ScreenPoint screen_clear_map_at(ScreenPoint anchor);

/* The start lights (640: five 120 wide at a 130 step, the strip's whole width): each keeps its width and the five
 * spread over the whole of a wider screen, the first at its left edge and the last at its right. The column of
 * light `i` (0..LIGHT_COUNT - 1); 130 * i at 640. */
enum { LIGHT_COUNT = 5, LIGHT_WIDTH = 120 };
int screen_light_x(int width, int i);

/* The format nearest to a desktop's proportions. */
ScreenFormat screen_format_nearest(int desktop_w, int desktop_h);

#endif
