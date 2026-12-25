/* The pictures of a track kit (formats/track_kit_paths.h): the PNGs of one art bank of one stage, which of them differ from the track the
 * kit was made from (base/<n>/), and putting one back. A picture is named by its path below the bank's folder. Reads and writes the kit
 * only. */
#ifndef TNFS_EDITOR_KIT_ART_H
#define TNFS_EDITOR_KIT_ART_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { KIT_ART_NAME = 96, KIT_ART_BANKS = 8, KIT_ART_SIDE = 256, KIT_ART_TEXTURES = 64 };
/* SIDE: the longest a resized or added picture gets (some of the CD's are wider and keep their size); TEXTURES: the scenery textures the race holds */

typedef struct {
    char name[KIT_ART_NAME];
    int changed;   /* its file is not the one the kit was made with (or is gone) */
    int added;     /* kit_art_add's: the kit was not made with it */
} KitPicture;

typedef struct {
    KitPicture *item;   /* by name */
    int count, changed;
} KitArt;

/* The kit's stages: 1.. of them have a road. */
int kit_art_stages(const char *kit);
/* What the panels call the kit's road `stage`: "Stage 2"; a circuit's two are "Road" and "Rally road" (Rusty Springs' second). */
void kit_art_stage_name(int circuit, int stage, char *out, size_t cap);

/* The banks stage `stage` (from 1) has, as indices of TRACK_KIT_PARTS, into `parts`; returns how many. */
int kit_art_banks(const char *kit, int stage, int *parts, int cap);

/* "Day (English)" and so on; "" for a part that is no art bank. */
const char *kit_art_bank_name(int part);

/* The pictures of bank `part` of stage `stage`. 0 with `why` filled, and `out` empty, on failure. */
int kit_art_scan(const char *kit, int stage, int part, KitArt *out, char *why, size_t why_cap);

/* The file of the picture `name`. 0 when it does not fit or `name` leaves the bank's folder. */
int kit_art_path(const char *kit, int stage, int part, const char *name, char *out, size_t cap);

/* Writes the picture `name` as the kit was made. 0 with `why` filled on failure. */
int kit_art_revert(const char *kit, int stage, int part, const char *name, char *why, size_t why_cap);

/* Puts a picture in (`png`: a PNG file of any size and colours, or NULL to scale the picture that is there) at `w` x `h`, or at the size
 * it has when both are 0. The colours are the nearest of the picture's palette; a changed size is written into the bank's entries.tsv,
 * and kit_art_revert puts both back. The horizon keeps its size (the race wraps it around the view once). 0 with `why` filled, and nothing written, on a refusal. */
int kit_art_set(const char *kit, int stage, int part, const char *name, const char *png, int w, int h, char *why, size_t why_cap);

/* kit_art_set on the picture `name` of every bank of the stage that has it (the day, dusk, mirror and rally banks hold the same road, so a picture
 * is usually wanted in all of them), each in its own colours; `banks` is how many took it. All or none: a bank that refuses puts every bank back as
 * it was, with `why` naming it. */
int kit_art_set_all(const char *kit, int stage, const char *name, const char *png, int w, int h, int *banks, char *why, size_t why_cap);

/* A new scenery texture of the stage, in every one of its banks (the PNG `png` at `w` x `h`, or its own size when both are 0, in each
 * bank's colours), and a descriptor no object uses made a flat board of it: `id` is the texture's, `kind` the descriptor's. Where the
 * stage has one scenery bank (a circuit) it takes one more entry; otherwise each texture is a bank of its own. kit_art_revert takes an
 * added picture out again, the last one first, when no object is of its kind. 0 with `why` filled, and nothing written, on a refusal. */
int kit_art_add(const char *kit, int stage, const char *png, int w, int h, int *id, int *kind, char *why, size_t why_cap);

/* The road textures of the bank that the kit was not made with: how many, and the first one's number in `first` */
int kit_art_road_added(const char *kit, int stage, int part, int *first);
/* A new road texture of the stage, in every one of its banks: the pictures of the group `like` is one of (a terrain picture, "c0/c<id>/..."), at
 * their sizes, from the PNG `png` in each bank's colours. `id` is the new group's: the road's texture fields name it. kit_art_revert takes it
 * out again, the last one first, when no segment of the road shows it. A circuit of one terrain bank takes none, and a bank takes one only while the game's file stays under its 1.4 MB (the refusal says what it needs and what is left). 0 with `why` filled, and
 * nothing written, on a refusal. */
int kit_art_add_road(const char *kit, int stage, const char *like, const char *png, int *id, char *why, size_t why_cap);

/* A picture the author gave different sizes in different banks of a stage (day, dusk, mirror, rally show the same picture: the race wants one size).
 * Only pictures whose sizes are not as the kit was made are listed: a difference the track came with is not the author's. */
enum { KIT_ART_SIZE_NOTES = 64 };   /* the most listed: Problems says how many more */

typedef struct {
    int stage;                  /* from 1 */
    char name[KIT_ART_NAME];
    int count;                  /* the banks it is in */
    int part[KIT_ART_BANKS];    /* each as an index of TRACK_KIT_PARTS */
    int w[KIT_ART_BANKS], h[KIT_ART_BANKS];
} KitSizeNote;

/* The pictures of the kit whose sizes differ between banks, up to `cap`; returns how many (0 for a kit that cannot be read). */
int kit_art_size_notes(const char *kit, KitSizeNote *out, int cap);
/* The Problems line for a note: "Stage 1: c0/c1/x.png is 64 x 48 in Day (English), 32 x 32 in Dawn and dusk". */
void kit_art_size_text(const KitSizeNote *note, char *out, size_t cap);

void kit_art_free(KitArt *art);

#ifdef __cplusplus
}
#endif

#endif
