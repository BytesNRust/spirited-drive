/* The scenery of a whole track's stage (a track kit, formats/track_kit_paths.h): the objects beside its road, as records of the road's own table
 * (stage<n>/road/scenery.tsv), so the build, Drive and the zip take them with no step of their own. The records are kept in node order (the game
 * searches them by node); only the ones touched change. A road as the CD's (999 records) widens to 4095 when it fills; a road that declares fewer keeps its own.
 * The kinds are the road's 64 descriptors; a model of the author's own takes one no object uses. Pure C. */
#ifndef TNFS_EDITOR_KIT_SCENERY_H
#define TNFS_EDITOR_KIT_SCENERY_H

#include "formats/tri.h"
#include "kit_road.h"

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    KIT_SCENERY_MAX = TRI_SCENERY_MAX - 1,   /* the last slot is the list's end (tri_exchange.c) */
    KIT_SCENERY_COPY_NODES = 4               /* a copy stands this far along */
};

typedef struct {
    int node;          /* the road node it stands at */
    int descriptor;    /* its kind: the road's descriptor */
    int orientation;
    double x, z;       /* on the plan, metres, as the road's nodes */
    double height_m;   /* above the node */
} KitSceneryItem;

typedef struct {
    char path[4096];   /* the stage's scenery.tsv */
    uint8_t *file;     /* its bytes as read or last saved: another program's change is not written over */
    size_t file_size;
    uint8_t *tri;      /* the stage's road as built */
    size_t size;
    uint32_t base_objects;   /* the art's own objects: a model added to the kit is numbered from there */
    Tri view;          /* into `tri` */
    int room;          /* the most records it takes */
    int count;
    uint8_t record[KIT_SCENERY_MAX][TRI_SCENERY_SIZE];
} KitScenery;

/* Reads stage `stage`'s objects from the kit. `s` must be zeroed or closed. 0 with `why`. */
int kit_scenery_open(const char *kit, int stage, KitScenery *s, char *why, size_t cap);
void kit_scenery_close(KitScenery *s);
int kit_scenery_item(const KitScenery *s, int i, KitSceneryItem *out);
/* Adding, moving and copying put an object on the terrain under it. One whose height was not the terrain's (typed, or as the CD has it) keeps it. */
/* A new object of kind `descriptor` on the road at (x, z): its place in the list, or -1 with `why`. */
int kit_scenery_add(KitScenery *s, int descriptor, double x, double z, char *why, size_t cap);
/* Object `i` to (x, z): its new place in the list, or -1 with `why`. */
int kit_scenery_move(KitScenery *s, int i, double x, double z, char *why, size_t cap);
int kit_scenery_copy(KitScenery *s, int i, char *why, size_t cap);   /* as add: the copy's place, or -1 */
int kit_scenery_remove(KitScenery *s, int i);
/* Object `i`'s kind, turn (256 to the circle) and height over its node. 0 with `why`. */
int kit_scenery_set(KitScenery *s, int i, int descriptor, int orientation, double height_m, char *why, size_t cap);
/* Writes the stage's scenery.tsv. 0 with `why`, nothing written when the file changed since it was read. */
int kit_scenery_save(KitScenery *s, char *why, size_t cap);
/* Saves, and keeps the table as it was and as it became as a step of `history` (kit_road_step takes it back); none when nothing changed. */
int kit_scenery_commit(KitScenery *s, KitRoadHistory *history, char *why, size_t cap);

/* A model of the author's own (an OBJ and its pictures) as a new kind of stage `stage` (studio/track_kit_object.h), the road's table change kept as
 * a step of `history`: the kind, or -1 with `why`. */
int kit_scenery_add_model(const char *kit, int stage, const char *obj_path, KitRoadHistory *history, char *why, size_t cap);

/* 1 when kind `descriptor` shows a model added to the kit; and how many objects are of the kind */
int kit_scenery_own_model(const KitScenery *s, int descriptor);
int kit_scenery_uses(const KitScenery *s, int descriptor);
/* The added model of kind `descriptor` out of the road (studio/track_kit_object.h), a step of `history`: 1, or 0 with `why`. */
int kit_scenery_take_out(const char *kit, int stage, int descriptor, KitRoadHistory *history, char *why, size_t cap);

#ifdef __cplusplus
}
#endif

#endif
