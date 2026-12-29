/* The reflective masks of an original track's folder (dep103 phase B): art-source/masks/<name>.psd (ours, Photoshop) generate art-generated/track_masks/<name>.png (what the game
 * reads), never the other way. <name> is "slot_NN" or "scenery_NN" (track_tex.h). The PNGs under art-generated are read-only, with a note beside them saying where to paint; one that
 * was painted all the same (it is writable and newer than its PSD) is carried into the PSD before it is made again, the PSD as it was kept as <name>.before-masks.psd.
 *
 * States of a texture's mask:
 *   TM_OK          the PNG is what the PSD makes
 *   TM_NEW         a PSD with painted marks and no PNG yet: generate makes it
 *   TM_STALE       the PNG is Studio's and no longer what the PSD makes: generate makes it again, or removes it when the mask layer was emptied
 *   TM_CARRY       the PNG was painted by hand: generate paints the PSD's mask layer with it, then makes it again
 *   TM_PNG_SOURCE  a PNG with no PSD: the PNG is the source until track_masks_carry gives it a PSD (it needs the texture's pixels)
 *   TM_EMPTY       a PSD with nothing painted in its mask layer: not a source; a PNG made before the PNGs were read-only is kept
 *   TM_BAD         the PSD does not read (the reason is in `note`)
 *   TM_NONE        a texture of the track (known from `tex`) with no PSD and no PNG: it has no mask (the panel offers to make its PSD)
 * The rule that makes the PNG is tools/track_mask_from_psd.py's, in C (formats/psd_mask.h: psd_track_mask): white reflective, yellow a lamp's mark, green a lit area; the PNG is grey without lamps or lit areas, RGBA with.
 * Pure C, POSIX files, no window. */
#ifndef TNFS_EDITOR_TRACK_MASKS_H
#define TNFS_EDITOR_TRACK_MASKS_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#include "formats/track_kit_paths.h"
#include "original_track.h"
#include "track_tex.h"

enum { TM_MAX = TRACK_TEX_MAX, TM_NOTE = 160 };

typedef enum { TM_OK = 0, TM_NEW, TM_STALE, TM_CARRY, TM_PNG_SOURCE, TM_EMPTY, TM_BAD, TM_NONE } TrackMaskState;

typedef struct {
    char name[TRACK_TEX_NAME];
    TrackMaskState state;
    int has_psd, has_png;
    int width, height;           /* the texture's (from `tex` when given), else the PSD's or the PNG's */
    int reflective, lamps, lit;  /* texels the source marks (the PSD's, else the PNG's) */
    char note[TM_NOTE];
} TrackMaskRow;

typedef struct {
    TrackMaskRow row[TM_MAX];
    int count;
    int to_make;                 /* NEW + STALE + CARRY: what generate writes */
    int lit_colours;             /* the different flat colours ("color" layer) of the lit areas over all the masks; the game keeps LIT_AREA_ENTRIES (lit_areas.h) */
} TrackMasks;

/* Where the masks of `dir` live: its PSDs and the PNGs made from them. An original track's folder has art-source/masks and art-generated/track_masks; a stage of a whole track's kit
 * (KIT/stage<n>, core/formats/track_kit_paths.h: named stage<n>, inside a folder that says what it was made from) has art-source/textures and masks. Every function below takes either folder.
 * Inline: the PSD writer (track_mask_make_psd.h) is linked on its own by the tools. */
static inline void track_masks_folders(const char *dir, char *psd, char *png, size_t cap)
{
    const char *base = strrchr(dir, '/');
    int kit = base != NULL && strncmp(base + 1, "stage", 5) == 0 && base[6] >= '1' && base[6] <= '9' && base[7] == '\0';
    if (kit) {
        char origin[1024];
        struct stat st;
        snprintf(origin, sizeof origin, "%.*s/studio/origin.ini", (int)(base - dir), dir);
        kit = stat(origin, &st) == 0;
    }
    snprintf(psd, cap, "%s/%s", dir, kit ? TRACK_KIT_MASKS_PSD : "art-source/masks");
    snprintf(png, cap, "%s/%s", dir, kit ? TRACK_KIT_MASKS : "art-generated/track_masks");
}

/* The rows of `dir` (an original track's folder): a row for every mask PSD (a backup, a name with a second dot, is not one) and every mask PNG, by name, and, when `tex` (NULL for none)
 * lists the track's textures, a TM_NONE row for each of them that has neither (the table lists every texture, masked or not). `tex` also gives the texture sizes. 1; 0 with `why` when the folder has neither art-source/masks nor art-generated/track_masks. */
int track_masks_scan(const char *dir, const TrackTexInfo *tex, int tex_count, TrackMasks *out, char *why, size_t why_cap);

/* Writes the PNG of every NEW, STALE and CARRY row into art-generated/track_masks (made when missing); `written` gets how many. A CARRY row whose PSD has no texture layer (either name, track_mask_make_psd.h) is left
 * as it is, as are PNG_SOURCE and EMPTY rows. Then locks (track_masks_lock). 1, or 0 with `why` (the files before the failing one are written). The rows are scanned again by the caller. */
int track_masks_generate(const char *dir, const TrackMasks *rows, int *written, char *why, size_t why_cap);

/* The newest modification time (seconds, fractions kept) of a mask PSD of `dir`; 0 when there is none. Stat only: what the Masks panel polls to find a PSD that was saved again. */
double track_masks_newest_psd(const char *dir);

/* The marks a mask made before the texture's PSD leaves for it: `old_psd`'s, or `png`'s when it was painted after the PSD (or there is no PSD with marks). NULL when there are none; `*w` x `*h`
 * classes (formats/psd_mask.h), malloc'd. */
uint8_t *track_mask_old_marks(const char *old_psd, const char *png, uint32_t *w, uint32_t *h);

/* A PSD of `rgba` (w x h) as its texture layer, named `layer` (track_mask_make_psd.h), with `marks` (mw x mh, NULL for none) painted in its "mask" layer and `colour` (mw x mh x 4,
 * NULL for none) as its "color" layer, scaled by nearest neighbour as the game does. NULL on no memory. */
uint8_t *track_mask_psd_marked(const uint8_t *rgba, int w, int h, const uint8_t *marks, const uint8_t *colour, uint32_t mw, uint32_t mh, const char *layer, size_t *len);

/* Paints the mask layer of `name`'s PSD with the marks of its PNG, over the PSD's own texture layer (which keeps its name) or, when there is none, `tex_rgba` (w x h x 4; NULL: none), keeps the PSD as it was
 * as <name>.before-masks.psd and makes the PNG from the new one. 1, or 0 with `why` and the files as they were. */
int track_masks_carry(const char *dir, const char *name, const uint8_t *tex_rgba, int w, int h, int reference, char *why, size_t why_cap);

/* The PNGs of art-generated/track_masks that are in step with their PSDs are made read-only, with art-generated/README.txt saying where to paint. Nothing in a whole track's kit. */
void track_masks_lock(const char *dir, const TrackMasks *rows);

/* Regenerate from PSD: the PNG of that one name made from its PSD (not from an empty mask layer: refused, 0 with `why`). */
int track_masks_regenerate(const char *dir, const char *name, char *why, size_t why_cap);

/* The marks of a mask PNG as the game reads it (red 128 or more and opaque: reflective; red and green 128 or more with blue under 128: a lamp): `*marks` is w x h bytes of
 * TRACK_MASK_* (formats/psd_mask.h), malloc'd. 1, or 0 when the file does not read. */
int track_masks_load(const char *dir, const char *name, unsigned char **marks, unsigned *w, unsigned *h);

/* Publishing the masks (the light files are original_track.h's): appends to `plan` an item for each PNG of art-generated/track_masks, "track_masks/<STEM>/<name>.png" relative to
 * data/: same (the game's PNG marks the same texels), changed (with the texels gained and lost) or new. Compared as marks, so a PNG another encoder wrote is the same. 1, or 0 with `why`. */
int track_masks_publish_plan(const char *dir, const char *data_dir, const char *stem, OriginalPublish *plan, char *why, size_t why_cap);
/* Copies the changed and new mask items of `plan` into data/ (the folder made when missing); `written` is added to. 1, or 0 with `why`. */
int track_masks_publish(const char *dir, const char *data_dir, const OriginalPublish *plan, int *written, char *why, size_t why_cap);

/* The same two with the folder of PNGs given (the tweak folder's track_masks/<STEM>): the ones above are these with art-generated/track_masks */
int track_masks_plan_from(const char *gen, const char *data_dir, const char *stem, OriginalPublish *plan, char *why, size_t why_cap);
int track_masks_publish_from(const char *gen, const char *data_dir, const OriginalPublish *plan, int *written, char *why, size_t why_cap);

/* a word for the state, for the panel and the tests: "ok", "new", "stale", "painted in the PNG", "PNG is the source", "no mask painted in the PSD", "unreadable PSD" */
const char *track_mask_state_text(TrackMaskState s);

#endif
