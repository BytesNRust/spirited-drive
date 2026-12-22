/* New car (dep102): a car of the workspace made from one of the eight cars you drive, as a kit in the current layout (formats/car_kit_paths.h). It is `car new` (the
 * template's CFM, PDN and PBS under a new stem, a card with sound_from and dash_from the template's word, the port's masks) followed by `car kit`, so the kit is what
 * `tnfs-studio car new` then `car kit` make by hand. Needs tnfs_tools. */
#ifndef TNFS_TRACK_EDITOR_CAR_NEW_KIT_H
#define TNFS_TRACK_EDITOR_CAR_NEW_KIT_H

#include <stddef.h>

#define CAR_NEW_EMPTY "empty"   /* the template word of the empty car: editor/art/empty_car (tools/gen_empty_car.py), shipped with Studio, no CD needed */

/* The stem for car `id`: its letters and digits in upper case (up to 8), an X in front when that is a car of the game's or empty, and two digits when another kit in
 * `cars_dir` (the workspace's cars/) already has it. 1, or 0 when no stem is free. */
int car_new_stem(const char *cars_dir, const char *id, char *stem, size_t cap);

/* the paints= line a clone of the game's car `model` is born with: that car's colors, as its tweak in the workspace of `cars_dir` retouched them when there is one */
int car_new_donor_paints(const char *cars_dir, int model, char *paints, size_t paints_cap, char *why, size_t why_cap);

/* Makes <cars_dir>/<id> from `template_word` (viper, 911 ... or a stem on the CD): `cd` is the game's files (SIMDATA/ under it), `port` the data folder with car_masks/
 * and dash_masks/. `name` is the card's name ("" for the id). The folder must not be there yet: the kit is made beside as "<id>.making" and renamed when whole.
 * CAR_NEW_EMPTY copies <port>/empty_car instead and takes no `cd`.
 * 1 when made, `kit` the folder; 0 with `why` in words, nothing left behind. */
int car_new_kit(const char *cd, const char *port, const char *cars_dir, const char *template_word, const char *name, const char *id, char *kit, size_t kit_cap, char *why, size_t why_cap);

/* What a High Stakes car's import does with its cabin (tnfs-studio nfs3 import: --interior, --glass, --glass-png). All zero: left out, an open car's
 * kept, the glass in the default colour. */
enum { CAR_GLASS_COLOUR, CAR_GLASS_TEXTURE, CAR_GLASS_PICTURE };

typedef struct {
    int keep;
    int glass;                /* CAR_GLASS_* */
    unsigned char colour[3];  /* for CAR_GLASS_COLOUR; all zero: the importer's default */
    const char *png;          /* for CAR_GLASS_PICTURE */
} CarInterior;

/* Makes <cars_dir>/<id> from the car `code` of a Need for Speed III disc (`tnfs-studio nfs3 import` into a piece, then `car kit`), over the
 * car of `template_word`; the wheels at `wheel_size` percent. Otherwise as car_new_kit: the folder must not be there, nothing is left behind. */
int car_nfs3_kit(const char *disc, const char *code, const char *cd, const char *port, const char *cars_dir, const char *template_word, const char *id,
                 int wheel_size, const CarInterior *interior, char *why, size_t why_cap);
/* The same from a car of a Need for Speed II SE disc (`tnfs-studio nfs2 import`). */
int car_nfs2_kit(const char *disc, const char *code, const char *cd, const char *port, const char *cars_dir, const char *template_word, const char *id,
                 int wheel_size, char *why, size_t why_cap);
/* The same from a car of an Over Drivin' Skyline Memorial disc (`tnfs-studio od1 import`). */
/* the same from a Gran Turismo 2 disc (tnfs-studio gt2 import) */
int car_gt2_kit(const char *disc, const char *code, const char *cd, const char *port, const char *cars_dir, const char *template_word, const char *id,
                int wheel_size, char *why, size_t why_cap);
int car_od1_kit(const char *disc, const char *code, const char *cd, const char *port, const char *cars_dir, const char *template_word, const char *id,
                char *why, size_t why_cap);

#endif
