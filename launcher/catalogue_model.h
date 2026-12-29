/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Manager's Catalogue page without its window: which entries it lists, why one cannot be installed, and Install (download, check, install,
 * remember). What was installed from the catalogue is kept in <player>/catalogue.installed, a line "id version sha256" per mod. */
#ifndef TNFS_MANAGER_CATALOGUE_MODEL_H
#define TNFS_MANAGER_CATALOGUE_MODEL_H

#include "catalogue/catalogue_record.h"
#include "catalogue_get.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    int type;                                  /* MOD_TYPE_*; -1: any */
    int requires_cd;                           /* 1 or 0: only those; -1: any */
    char licence[CATALOGUE_LICENCE_MAX + 1];   /* "": any */
    char search[64];                           /* in the name, id, author or description, case ignored; "": any */
} CatalogueFilter;

/* the entries of `c` that `f` lets through, by name: their positions in c->entry, at most `cap`; how many */
int catalogue_model_list(const Catalogue *c, const CatalogueFilter *f, int *out, int cap);
/* the licences the entries have, each once, sorted (the filter's choices); at most `cap`; how many. The strings are the catalogue's. */
int catalogue_model_licences(const Catalogue *c, const char **out, int cap);

enum { CATALOGUE_OLD_DAYS = 60 };
/* 1 when an index dated `date` (YYYY-MM-DD, as the index reader keeps it; "": none) is more than CATALOGUE_OLD_DAYS old at `now` (seconds
 * since 1970, UTC): the page says it may be out of date */
int catalogue_model_old(const char *date, long long now);
/* the same against the computer's clock; 0 when it cannot be read */
int catalogue_model_old_today(const char *date);

typedef enum { CATALOGUE_CAN_INSTALL, CATALOGUE_NEEDS_NEWER_GAME, CATALOGUE_NEEDS_CD } CatalogueBlock;
/* why the entry cannot be installed here, said before any download */
CatalogueBlock catalogue_model_block(const CatalogueEntry *e, int cd_set);

/* 1 and `out` when `id` was installed from the catalogue */
int catalogue_model_record(const char *player, const char *id, CatalogueRecord *out);

enum { CATALOGUE_HAS_UPDATE = 1, CATALOGUE_IS_WITHDRAWN = 2 };
/* what the catalogue says of an installed mod it installed (`r`, its version still the installed one): an entry of that id with another zip,
 * and/or that very zip withdrawn, with the reason in `reason` (the catalogue's string; untouched otherwise) */
int catalogue_model_status(const Catalogue *c, const char *id, const char *version, const CatalogueRecord *r, const char **reason);

typedef enum {
    CATALOGUE_INSTALLED,
    CATALOGUE_ASKS,     /* a mod of that id is there that the catalogue did not install: call again with `replace` */
    CATALOGUE_REFUSED   /* `why` says */
} CatalogueInstall;

/* Downloads the entry's zip, checks it is the mod listed (id, version), installs it (mod_store) and records it. The player folder of `s` must
 * be the one mod_store works in (platform_set_user_dir), and the CD set (mod_store_set_cd) when cd_set. */
/* An Edition or tournament mod also brings the mods it needs that are not installed, from `c` (NULL: none to bring them from): when one is not
 * to be had there, nothing is installed and `why` names it. */
CatalogueInstall catalogue_model_install(const CatalogueSource *s, const Catalogue *c, const CatalogueEntry *e, int cd_set, int replace, char *why, size_t why_cap);

#ifdef __cplusplus
}
#endif

#endif
