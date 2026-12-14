// SPDX-License-Identifier: GPL-3.0-or-later
#include "detail.h"

#include "formats/fsh.h"
#include "formats/qfs.h"
#include "formats/stock_content.h"
#include "game/sys/mod_store.h"
#include "manager_window.h"
#include "platform/platform.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Control Central's card art on the CD, by the stock pieces' numbers (8..10 are no car; Lunar Springs shows the moon's card) */
static const char *const CAR_CARDS[STOCK_CAR_WARRIOR + 1] = { "RX71", "NSX1", "SUP1", "9111", "VET1", "VIP1", "5121", "DIA1",
                                                              "WAR1", "WAR1", "WAR1", "WAR1" };
static const char *const TRACK_CARDS[STOCK_TRACK_COUNT] = { "CITY", "COAST", "ALPINE", "SPRINGS", "AVALLEY", "BSIENNA", "VRIDGE",
                                                            "TPOLIS", "LVEGAS", "MOON", "MOON" };

/* the shape `tag` of Control Central's bank `name`, its bytes in `*bank` (free when done): 1, or 0 */
static int cd_shape(const char *cd, const char *name, const char tag[4], uint8_t **bank, FshEntry *e)
{
    char path[1400];
    snprintf(path, sizeof path, "%s/FRONTEND/ART/CONTROL/%s.QFS", cd, name);
    size_t size = 0;
    uint8_t *const file = platform_read_data_file(path, &size);
    *bank = NULL;
    size_t unpacked = size;
    if (file == NULL) return 0;
    if (!qfs_is_compressed(file, size)) {
        if ((*bank = malloc(size)) != NULL) memcpy(*bank, file, size);
    } else if (qfs_decompressed_size(file, size, &unpacked) == QFS_OK && unpacked > 0 && (*bank = malloc(unpacked)) != NULL &&
               qfs_decompress(file, size, *bank, unpacked) != QFS_OK) {
        free(*bank);
        *bank = NULL;
    }
    platform_free_file(file);
    Fsh f;
    uint32_t at;
    return *bank != NULL && fsh_open(&f, *bank, unpacked) == FSH_OK && fsh_find(&f, tag, &at) == FSH_OK && fsh_entry(&f, at, e) == FSH_OK;
}

/* the card `card` of the CD, in Control Central's palette */
static SDL_Texture *cd_card(const char *cd, const char *card, int *w, int *h)
{
    static const char PALETTE[4] = { '!', 'p', 'a', 'l' }, PICTURE[4] = { '0', '0', '0', '0' };
    uint8_t colours[768], *palette_bank = NULL, *bank = NULL, *rgb = NULL;
    FshEntry pal, pic;
    SDL_Texture *t = NULL;
    if (cd[0] == '\0') return NULL;
    if (cd_shape(cd, "CENTRAL", PALETTE, &palette_bank, &pal) && fsh_palette_rgb(&pal, colours) == FSH_OK &&
        cd_shape(cd, card, PICTURE, &bank, &pic) && pic.type == FSH_TYPE_BITMAP && pic.width > 0 && pic.height > 0 &&
        pic.payload_size >= (size_t)pic.width * pic.height && (rgb = malloc((size_t)pic.width * pic.height * 3)) != NULL) {
        for (size_t i = 0; i < (size_t)pic.width * pic.height; i++) memcpy(rgb + 3 * i, colours + 3 * pic.payload[i], 3);
        t = manager_window_rgb(rgb, pic.width, pic.height);
        if (t != NULL) *w = pic.width, *h = pic.height;
    }
    free(rgb);
    free(palette_bank);
    free(bank);
    return t;
}

/* a mod's words and version into the sheet */
static void say_mod(DetailSheet *d, const ModInfo *m)
{
    snprintf(d->name, sizeof d->name, "%s", m->name);
    if (m->version[0] != '\0' && m->author[0] != '\0') snprintf(d->by, sizeof d->by, "v%s - by %s", m->version, m->author);
    else if (m->version[0] != '\0') snprintf(d->by, sizeof d->by, "v%s", m->version);
    else if (m->author[0] != '\0') snprintf(d->by, sizeof d->by, "by %s", m->author);
    snprintf(d->description, sizeof d->description, "%s", m->description);
}

/* 1 when `list` (`n` long) has the mod `id`, the sheet saying it */
static int say_listed(DetailSheet *d, const ModStoreEntry *list, int n, const char *id)
{
    for (int i = 0; i < n; i++)
        if (strcmp(list[i].info.id, id) == 0) {
            say_mod(d, &list[i].info);
            return 1;
        }
    return 0;
}

static void say_game_piece(DetailSheet *d, const char *name, const char *what)
{
    snprintf(d->name, sizeof d->name, "%s", name);
    snprintf(d->by, sizeof d->by, "Original - Electronic Arts");
    snprintf(d->description, sizeof d->description, "Original %s from the 1996 game", what);
}

void detail_clear(DetailSheet *d)
{
    SDL_DestroyTexture(d->card);
    memset(d, 0, sizeof *d);
}

void detail_load(DetailSheet *d, const char *id, const char *player, const char *cd)
{
    static ModStoreEntry mods[128];
    char asked[sizeof d->id];
    snprintf(asked, sizeof asked, "%s", id);   /* `id` may be the sheet's own */
    detail_clear(d);
    if (asked[0] == '\0') return;
    snprintf(d->id, sizeof d->id, "%s", asked);
    d->used = mod_store_used_in(asked);
    const int car = stock_car_of_id(asked), track = stock_track_of_id(asked);
    if (car >= 0 && stock_car_name(car) != NULL) {
        say_game_piece(d, stock_car_name(car), "car");
        d->used++;
        d->card = cd_card(cd, CAR_CARDS[car], &d->card_w, &d->card_h);
    } else if (track >= 0 && stock_track_name(track) != NULL) {
        say_game_piece(d, stock_track_name(track), "track");
        d->used++;
        d->card = cd_card(cd, TRACK_CARDS[track], &d->card_w, &d->card_h);
    } else if (say_listed(d, mods, mod_store_list(mods, 128), asked)) {
        char path[1400];
        snprintf(path, sizeof path, "%s/mods/%s/card.png", player, asked);
        d->card = manager_window_picture(path);
        float w = 0, h = 0;
        if (d->card != NULL && SDL_GetTextureSize(d->card, &w, &h)) d->card_w = (int)w, d->card_h = (int)h;
    } else if (!say_listed(d, mods, mod_store_removed(mods, 128), asked)) {
        snprintf(d->name, sizeof d->name, "%s", asked);
        snprintf(d->description, sizeof d->description, "Not installed.");
    }
}
