/* The app's whole-track kit: its plan, road, scenery, sky and pictures. app.h includes this at its end. */
#ifndef TNFS_TRACK_EDITOR_APP_KIT_H
#define TNFS_TRACK_EDITOR_APP_KIT_H

#include "app.h"

/* The pictures of the open whole track. show: scans bank `part` of stage `stage` (once, until another is shown or one is put back); 0 with the reason in the status.
 * pick: decodes picture `i` of it. revert: the picked one as the kit was made. open: asks main.c to open its file (a->open_file). */
/* The open whole track's plan of stage `stage` (1..) into a->kit_plan, the view fitted to it. 0 with why in the status. */
int app_kit_plan_show(App *a, int stage);
/* The picked stretch's `field` set to `value` (kit_road.h), the plan read again, the view as it was. 0 with why in the status. */
/* The plan's handle dragged: the stretch first..last with node `at` moved by (dx, dz) metres (kit_reshape.h), one step for Undo. 1 done, 0 and the status says why. */
int app_kit_reshape_drag(App *a, int first, int at, int last, double dx, double dz);
/* The whole segments the picked stretch touches repeated (repeat > 0) or cut (< 0), or those cuts and repeats taken away (0): kit_reshape.h. */
int app_kit_reshape_splice(App *a, int repeat);
/* The stretch being drawn anew (kit_drawing) written, or (`remove`) the drawn ones the picked stretch touches taken away. 1 done. */
int app_kit_redraw(App *a, int remove);
int app_kit_mirror(App *a, int how);   /* the picked stretch mirrored (ROAD_MIRROR_*), the same way again taken back */
int app_kit_road_set(App *a, KitRoadField field, int value);
/* The picked stretch's road `metres` wide (2 to 30), one step for Undo. 1 done, 0 and the status says why. */
int app_kit_road_width(App *a, double metres);
/* The same for the picked terrain point: raised (negative: lowered) by `metres` over the stretch. */
int app_kit_road_raise(App *a, double metres);
int app_kit_road_smooth(App *a);   /* the picked terrain point evened out over the stretch (kit_road.h) */
/* The Layout step's points (kit_points.h): point `i` moved by (dx, dz) metres; a point put after the picked one; the picked one taken away. Each is one
 * step for Undo. 1 done, 0 and the status says why. */
int app_kit_point_move(App *a, int i, double dx, double dz);
/* the picked point raised, banked and widened by so much (kit_points_shape) */
int app_kit_point_shape(App *a, int i, double dy, double bank, double width);
int app_kit_point_insert(App *a);
int app_kit_point_remove(App *a);
int app_kit_road_step(App *a, int redo);   /* Undo (redo: Redo) of those */
/* The objects of the plan's stage, read again after any change; NULL with why in the status. */
const KitScenery *app_kit_scenery(App *a);
void app_kit_scenery_select(App *a, int i, int centre);   /* centre: the plan goes to it */
/* Each writes the stage's table at once, as a step of Undo. 0 with why in the status. */
int app_kit_scenery_add(App *a, double x, double z);
int app_kit_scenery_take_out(App *a, int kind);   /* an added model that no object is of */
int app_kit_scenery_add_model(App *a);   /* a->kit_obj as a new kind, then the one to place */
int app_kit_scenery_move(App *a, int i, double x, double z);
int app_kit_scenery_copy(App *a, int i);
int app_kit_scenery_remove(App *a, int i);
int app_kit_scenery_set(App *a, int i, int descriptor, int orientation, double height_m);
int app_kit_art_show(App *a, int stage, int part);
int app_kit_sky_show(App *a, int stage);   /* reads stage<stage>/info.txt into a->ksky once; 0 with why in the status */
int app_kit_sky_set(App *a, KitSkyField field, int value);   /* written at once; 0 with why in the status */
int app_kit_sky_back(App *a);              /* the stage's file as it was first read */
void app_kit_sky_reread(App *a);
int app_kit_art_pick(App *a, int i);
/* The pictures whose sizes differ between a stage's banks, in `*count`, read from the files once and again after a picture changed (Problems asks every frame). */
const KitSizeNote *app_kit_size_notes(App *a, int *count);
void app_kit_art_reread(App *a);   /* reads the bank on show again and picks the same picture */
int app_kit_art_revert(App *a);
/* Puts a->tex_png into the picked picture (NULL scales the one there: png 0) at w x h, 0 0 for its own size; kit_art_set. */
int app_kit_art_set(App *a, int png, int w, int h);
/* a->tex_png added to every bank of the stage at its own size, with an object kind that shows it; kit_art_add. */
int app_kit_art_add(App *a);
/* A new road texture in every bank of the stage, like the road picture picked, from a->tex_png; kit_art_add_road. */
int app_kit_art_add_road(App *a);
int app_kit_art_open(App *a);

#endif
