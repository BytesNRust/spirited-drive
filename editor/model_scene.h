/* The car of the Model window, drawn by the core's rasterizer. A C face of raster/car_scene.h for the C++ panel: that header brings the game's View, which the
 * editor's own View (view.h) would clash with in one file. */
#ifndef TNFS_TRACK_EDITOR_MODEL_SCENE_H
#define TNFS_TRACK_EDITOR_MODEL_SCENE_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#include "formats/car_night.h"
#include "formats/car_popup.h"
#include "raster/orbit.h"
#include "car_preview.h"
#include "race_colours.h"

typedef struct ModelScene ModelScene;

/* The CFM at `path` read and opened; NULL with `why` when it cannot be. */
ModelScene *model_scene_open(const char *path, char *why, size_t why_cap);
/* The car file as the race has it after the game's own black and paint (car_preview_painted_cfm), with the Preview window's own textures, masks and palette
 * (car_preview_make) for the night view; NULL with `why` when it cannot be made. */
ModelScene *model_scene_open_painted(const PreviewIn *in, char *why, size_t why_cap);
void model_scene_close(ModelScene *m);
int32_t model_scene_radius(const ModelScene *m);
/* Puts the car at the distance where, turned as `o` has it, the box it is drawn in is `percent` of a w x h picture (its larger side's share) and is not cut by the picture's
 * edge (the car need not be centred), within the zoom's limits (dist_min..dist_max); Home returns to it (dist_home). Renders a dozen pictures of that size to find it. 0 for a size or
 * percent that is no use. */
int model_scene_frame(ModelScene *m, Orbit *o, int w, int h, int percent);
int model_scene_max_rows(void);
/* The car as `o` sees it, w x h RGBA (a clear background has alpha 0), in the light and lamps of `night` (formats/car_night.h, as the Preview window shows
 * its textures; NULL: by day, as the file has it): the palette tinted and lit, the lamp texels the masks name in their fixed colours, the police lights'
 * flash. The colours are the race's (6 bits a channel). 0 when the size is not one the rasterizer takes. */
int model_scene_render(ModelScene *m, const Orbit *o, int w, int h, const CarNightState *night, uint8_t *rgba);
/* the Preview's textures the scene was made with (NULL for a scene of the file as it is) */
const CarPreview *model_scene_preview(const ModelScene *m);
/* the texels of the high bank's texture `name` (4 letters) as the scene draws them (with the shine on, near colours merged: raster/car_tones.h), w x h; NULL
 * when it has none */
const uint8_t *model_scene_texels(const ModelScene *m, const char *name, int *w, int *h);
/* The wheels as the race frame `frame` has them: 0 still, 1 and 2 the slow pair, 3 the fast blur (car_scene_wheels); a scene made again starts at 0. 1 when set. */
int model_scene_wheels(ModelScene *m, int frame);
/* The car with the pop-up headlights `popup` draws (formats/car_popup.h), NULL: the car's own mesh. night->raised raises them. 1 when the car changed; 0 when they are the ones last
 * asked for (nothing to do); -1 with the reason in `why`, and the car as it was, when they cannot be drawn. */
int model_scene_popup(ModelScene *m, const CarPopup *popup, char *why, size_t why_cap);
/* the face of the car's own mesh shown at (x, y) of the last picture, -1 none */
int model_scene_pick(const ModelScene *m, int x, int y);
/* `face`'s corners in the last picture (x, y each) and their count; 0 when it faces away or is no face of the car's own */
int model_scene_face(const ModelScene *m, uint32_t face, int32_t xy[8]);
/* how many pixels of the last picture show a lit lamp: 0 by day or without masks */
int model_scene_lamp_pixels(const ModelScene *m);
/* The body shine as the race draws it (raster/shine_pass.h): on or off, its envmap the PNG at `envmap` (a kit's car_envmap.png, as a mod's replaces the
 * game's) or the game's procedural one when it is NULL or cannot be read. The tables are the race's (car_shine_tables) on the palette the picture is
 * shown in (Day / Night): the car's own, where the race has the screen's. While it is on that palette has a few lighter tones of the paint
 * (raster/car_tones.h), and the textures are drawn with their near colours merged to make room. The masks' draft is read the first time it is on, from `in` (the one the
 * scene was opened with): a car looked at with the shine off never reads it. Returns 1 when the car shines (a painted scene whose masks mark body texels). */
int model_scene_shine(ModelScene *m, int on, const PreviewIn *in, const char *envmap);
/* The game's Body shine (port_extras.h paint_shine) while the shine is on: `full` 1 Full (the default), 0 Soft (the paint and glass move half the way from neutral). */
void model_scene_paint_shine(ModelScene *m, int full);
/* the car file's bytes as the scene draws them (painted) */
const uint8_t *model_scene_file(const ModelScene *m, size_t *size);
/* The car in the colours of a race (race_colours.h) from the next picture on; NULL: its own again. `colours` is copied. */
void model_scene_race_colours(ModelScene *m, const RaceColours *colours);
/* the high bank's textures the shine knows (a class map each), 0 for none (or none drafted yet) */
int model_scene_shine_textures(const ModelScene *m);

#ifdef __cplusplus
}
#endif

#endif
