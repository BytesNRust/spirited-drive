/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "catalogue_used.h"

#include "catalogue/catalogue_record.h"
#include "formats/mod_ini.h"
#include "game/sys/edition_file.h"
#include "platform/platform.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* 1 when the installed mod `id` is the version `records` (the file's text) says the catalogue installed */
static int from_catalogue(const char *records, const char *id)
{
    CatalogueRecord record;
    if (id == NULL || !mod_ini_id_ok(id) || !catalogue_record_find(records, id, &record)) return 0;
    char rel[MOD_INI_ID_MAX + 16];
    snprintf(rel, sizeof rel, "mods/%s/mod.ini", id);
    size_t size = 0;
    uint8_t *const data = platform_user_read_file_at(rel, &size);
    if (data == NULL) return 0;
    ModInfo info;
    char why[160];
    const int same = mod_ini_parse(data, size, &info, why, sizeof why) && strcmp(info.version, record.version) == 0;
    platform_free_file(data);
    return same;
}

int catalogue_used_in_race(const char *car_id, const char *track_id)
{
    static Edition edition;
    const Edition *const own = edition_in_use(&edition);
    if (own == NULL) return 0;   /* mods are in effect through the edition alone */
    size_t size = 0;
    uint8_t *const file = platform_user_read_file_at("catalogue.installed", &size);
    if (file == NULL) return 0;
    static char records[1 << 16];
    const size_t have = size < sizeof records ? size : sizeof records - 1;
    memcpy(records, file, have);
    records[have] = '\0';
    platform_free_file(file);
    int used = from_catalogue(records, car_id) || from_catalogue(records, track_id);
    for (int i = 0; i < own->tweaks && !used; i++) used = from_catalogue(records, own->tweak[i]);
    return used;
}
