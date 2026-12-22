/* Deliver > Catalogue (M8 PR6): what the author sends to the mods catalogue. Studio uploads nothing: it writes the licence and description into the mod's
 * card, puts the screenshots beside the zip and opens the catalogue's issue form with its fields filled in. */
#ifndef TNFS_CATALOGUE_SUBMIT_H
#define TNFS_CATALOGUE_SUBMIT_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { CATALOGUE_SHOTS = 3 };

typedef struct {
    const char *id, *name, *type, *version, *licence, *description;   /* as the card says them; "" for none */
} CatalogueSubmit;

/* the new-issue address, with the form's fields filled in, of the repository whose releases address `releases` is (catalogue_address_ok; our API
 * gives it): 0 and "" when it is not one, 0 when `cap` cannot hold it */
int catalogue_submit_url(const CatalogueSubmit *s, const char *releases, char *out, size_t cap);

/* `licence` (one of mod_ini_licence's) and `description` ("" removes it) into the mod.ini at `path`, every other byte kept; 0 with `why`, the card as it was */
int catalogue_card_set(const char *path, const char *licence, const char *description, char *why, size_t why_cap);

/* the same into a track project's project.ini in `dir`, from which its card is made at each build */
int catalogue_project_set(const char *dir, const char *licence, const char *description, char *why, size_t why_cap);

/* the PNGs named ("" for none) as <dir>/catalogue/shot-1.png.., earlier ones cleared; 0 with `why` when one is not a PNG or cannot be copied */
int catalogue_shots(const char *dir, const char *const shot[CATALOGUE_SHOTS], char *why, size_t why_cap);

#ifdef __cplusplus
}
#endif
#endif
