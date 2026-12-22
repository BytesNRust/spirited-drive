/* SPDX-License-Identifier: GPL-3.0-or-later */
/* catalogue.installed in the player folder: a line "id version sha256" per mod the Manager installed from the catalogue (the game reads it too) */
#ifndef TNFS_CATALOGUE_RECORD_H
#define TNFS_CATALOGUE_RECORD_H

#include "formats/mod_ini.h"

#include <stdint.h>

typedef struct {
    char version[MOD_INI_VERSION_MAX + 1];
    uint8_t sha256[32];
} CatalogueRecord;

/* 1 and `out` when the file's text `text` has a well formed line for `id` */
int catalogue_record_find(const char *text, const char *id, CatalogueRecord *out);

#endif
