/* port (dep59 step 3): Control Central's load_added_card (central.h): the piece's picture read from its folder (CarPiece.dir) and made a
 * bank (added_card.h). Made at each change of car and freed with the screen's art: nothing is kept that a change of mods could leave
 * stale. */
#include "formats/fsh.h"
#include "formats/stock_content.h"
#include "game/frontend/added_card.h"
#include "game/frontend/added_card_text.h"
#include "game/frontend/central_glue_private.h"
#include "game/frontend/ea_lib.h"
#include "game/platform/platform.h"
#include "game/race/car_registry.h"
#include "game/sys/data_path.h"
#include "game/sys/resource.h"
#include "game/sys/tournament_file.h"
#include "game/sys/track_registry.h"
#include "game/sys/port_log.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { POINTER_COLOUR = 0xfe, SEE_THROUGH = 0xff };

/* `name` in the piece's folder, read as a picture; 0 when there is none or it cannot be read */
static int picture_of(const CarPiece *p, const char *name, PngImage *img)
{
    char path[CAR_PIECE_DIR_MAX + 16];
    snprintf(path, sizeof path, "%s/%s", p->dir, name);
    size_t size = 0;
    uint8_t *data = platform_read_file(path, &size);
    if (data == NULL) return 0;
    const int read = png_read(data, size, img) == PNG_OK;
    platform_free_file(data);
    if (!read) port_log("car piece: %s: %s is not a picture the game can read\n", p->id, name);
    return read;
}

enum { WARRIOR_MODEL = 11 };

/* the Warrior's card (the CD's CONTROL/WAR1.QFS for the player, WAR2.QFS for the rival) with its name over it: the CD's two carry none, as it is the secret car, and every other card
 * does. Restomod's Control Central asks for it (central_draw.c); the picture is the CD's own, on the screen's palette, the name the way an added car's is drawn (added_card.h).
 * 0 when the CD's card cannot be read or is not the size a card is. */
static int32_t warrior_card(int rival, const uint8_t palette[768])
{
    const char *const file = rival ? "control/war2.qfs" : "control/war1.qfs";
    size_t size = 0;
    uint8_t *data = resource_load_art(file, &size);
    Fsh fsh;
    uint32_t index;
    FshEntry e;
    const int w = rival ? ADDED_RIVAL_W : ADDED_CARD_W, h = rival ? ADDED_RIVAL_H : ADDED_CARD_H;
    const int ok = data != NULL && fsh_open(&fsh, data, size) == FSH_OK && fsh_find(&fsh, "0000", &index) == FSH_OK && fsh_entry(&fsh, index, &e) == FSH_OK &&
                   e.width == w && e.height == h && e.payload_size >= (size_t)w * h;
    if (!ok) {
        port_log("Control Central: the Warrior's card %s was not read as a %dx%d picture: no card is drawn\n", file, w, h);
        resource_free(data);
        return 0;
    }
    PngImage img;
    memset(&img, 0, sizeof img);
    img.width = (uint32_t)w, img.height = (uint32_t)h, img.indexed = 1;
    memcpy(img.palette, palette, sizeof img.palette);
    img.pixels = malloc((size_t)w * h);
    if (img.pixels == NULL) {
        resource_free(data);
        return 0;
    }
    memcpy(img.pixels, e.payload, (size_t)w * h);
    resource_free(data);
    uint8_t usable[256];
    memset(usable, 1, sizeof usable);
    usable[POINTER_COLOUR] = usable[SEE_THROUGH] = 0;   /* the screen's own */
    char why[160], text[MOD_INI_NAME_MAX + 4];
    size_t bank_size = 0;
    AddedCardName name;
    uint8_t *mask = NULL;
    const int named = added_card_name_letters(stock_car_name(STOCK_CAR_WARRIOR), rival, &name, &mask, text, (int)sizeof text);
    uint8_t *bank = added_card_bank_named(&img, rival, 0, named ? &name : NULL, palette, usable, &bank_size, why, sizeof why);
    free(img.pixels);
    free(mask);
    if (bank == NULL) {
        port_log("Control Central: the Warrior's card: %s\n", why);
        return 0;
    }
    return ea_bank_put(bank, bank_size, rival ? "the Warrior's rival card" : "the Warrior's card");
}

int32_t cg_load_added_card(void *ctx, int car, int rival, const uint8_t palette[768])
{
    (void)ctx;
    if (car == WARRIOR_MODEL) return warrior_card(rival, palette);
    const CarPiece *p = car_registry_piece(car);
    if (p == NULL || p->dir[0] == '\0') return 0;
    PngImage img;
    int from_card = 0;
    if (!rival || !picture_of(p, "rival.png", &img)) {
        if (!picture_of(p, "card.png", &img)) {
            port_log("car piece: %s has no card.png: no card is drawn\n", p->id);
            return 0;
        }
        from_card = rival;
    }
    uint8_t usable[256];
    memset(usable, 1, sizeof usable);
    usable[POINTER_COLOUR] = usable[SEE_THROUGH] = 0;   /* the screen's own */
    char why[160], text[MOD_INI_NAME_MAX + 4];
    size_t size = 0;
    AddedCardName name;   /* its name over the picture, as the CD's cards carry theirs, unless the picture shows its own */
    uint8_t *mask = NULL;
    const int named = !p->card_name_off && added_card_name_letters(p->name, rival, &name, &mask, text, (int)sizeof text);
    uint8_t *bank = added_card_bank_named(&img, rival, from_card, named ? &name : NULL, palette, usable, &size, why, sizeof why);
    png_free(img.pixels);
    free(mask);
    if (bank == NULL) {
        port_log("car piece: %s: %s\n", p->id, why);
        return 0;
    }
    return ea_bank_put(bank, size, rival ? "an added car's rival card" : "an added car's card");
}

/* `data` (freed here) as a tournament's picture; 0, with a log line, when it is not one */
static int png_of_size(const char *id, uint8_t *data, size_t size, int w, int h, PngImage *img)
{
    enum { MOST = 1024 * 1024 };
    const int read = data != NULL && size <= MOST && png_read(data, size, img) == PNG_OK;
    platform_free_file(data);
    if (read && (int)img->width == w && (int)img->height == h) return 1;
    if (read) png_free(img->pixels);
    port_log("tournament: %s: its picture is not a %dx%d PNG of at most 1 MiB\n", id, w, h);
    return 0;
}

static int cup_png(const char *id, uint8_t *data, size_t size, PngImage *img)
{
    return png_of_size(id, data, size, ADDED_RIVAL_W, ADDED_RIVAL_H, img);
}

/* the player's picture of a tournament of theirs: <player folder>/tournaments/<id>.png */
static int players_cup_picture(const char *id, PngImage *img)
{
    char rel[MOD_INI_ID_MAX + 32];
    snprintf(rel, sizeof rel, "tournaments/%s.png", id);
    if (tournament_is_ours(id) || !platform_user_exists(rel)) return 0;
    size_t size = 0;
    uint8_t *const data = platform_user_read_file_at(rel, &size);
    return cup_png(id, data, size, img);
}

/* one of the game's pictures (data/tournament_cards/<id>.png), `w` x `h` */
static int shipped_picture(const char *id, int w, int h, PngImage *img)
{
    char relative[64], found[DATA_PATH_CANDIDATES][DATA_PATH_MAX];
    snprintf(relative, sizeof relative, "tournament_cards/%s.png", id);
    (void)data_path_candidates(relative, found);
    for (int i = 0; i < DATA_PATH_CANDIDATES; i++) {
        if (found[i][0] == '\0' || !data_path_exists(found[i])) continue;
        size_t size = 0;
        uint8_t *const data = platform_read_file(found[i], &size);
        if (png_of_size(id, data, size, w, h, img)) return 1;
    }
    return 0;
}

static int shipped_cup_picture(const char *id, PngImage *img) { return shipped_picture(id, ADDED_RIVAL_W, ADDED_RIVAL_H, img); }

/* a tournament's card (the rival card's size): the player's picture, else the game's, else the flat card; its name over it */
int32_t cg_load_cup_card(void *ctx, const char *id, const char *name, const uint8_t palette[768])
{
    (void)ctx;
    PngImage img;
    const int have = players_cup_picture(id, &img) || shipped_cup_picture(id, &img);
    uint8_t usable[256];
    memset(usable, 1, sizeof usable);
    usable[POINTER_COLOUR] = usable[SEE_THROUGH] = 0;   /* the screen's own */
    char why[160], text[MOD_INI_NAME_MAX + 4];
    size_t size = 0;
    AddedCardName letters;   /* red at the foot, as the CD's cards carry theirs */
    uint8_t *mask = NULL;
    const int named = added_card_name_letters(name, 1, &letters, &mask, text, (int)sizeof text);
    uint8_t *const bank = added_cup_card_bank(have ? &img : NULL, named ? &letters : NULL, palette, usable, &size, why, sizeof why);
    if (have) png_free(img.pixels);
    free(mask);
    if (bank == NULL) {
        port_log("tournament: %s: %s\n", id, why);
        return 0;
    }
    return ea_bank_put(bank, size, "a tournament's card");
}

/* an added track's card: its folder's card.png (ADDED_TRACK_W x ADDED_TRACK_H), or the flat card, its name over it unless card_name=off */
int32_t cg_load_track_card(void *ctx, int track, const uint8_t palette[768])
{
    (void)ctx;
    const TrackPiece *p = track_registry_piece(track);
    if (p == NULL) return 0;
    PngImage img;
    int have = 0;
    if (p->dir[0] != '\0') {
        char path[sizeof p->dir + 16];
        snprintf(path, sizeof path, "%s/card.png", p->dir);
        size_t size = 0;
        uint8_t *data = platform_read_file(path, &size);
        if (data != NULL) {
            have = png_read(data, size, &img) == PNG_OK;
            platform_free_file(data);
            if (!have) port_log("track piece: %s: card.png is not a picture the game can read: the flat card is drawn\n", p->id);
        }
    }
    uint8_t usable[256];
    memset(usable, 1, sizeof usable);
    usable[POINTER_COLOUR] = usable[SEE_THROUGH] = 0;   /* the screen's own */
    char why[160], text[MOD_INI_NAME_MAX + 4];
    size_t size = 0;
    AddedCardName name;
    uint8_t *mask = NULL;
    const int named = !p->card_name_off && added_track_card_name_letters(p->name, &name, &mask, text, (int)sizeof text);
    uint8_t *bank = added_track_card_bank(have ? &img : NULL, named ? &name : NULL, palette, usable, &size, why, sizeof why);
    if (have) png_free(img.pixels);
    free(mask);
    if (bank == NULL) {
        port_log("track piece: %s: %s\n", p->id, why);
        return 0;
    }
    return ea_bank_put(bank, size, "an added track's card");
}

/* port (BYTES-1291): the Tournament race type card while the '26 Series is shown: '96 Tournament on the CD's own, '26 Series on our
 * picture (data/tournament_cards/series-26.png) */
int32_t cg_load_race_card(void *ctx, const uint8_t *card, int series, const uint8_t palette[768])
{
    (void)ctx;
    PngImage img = { 0 };
    int have = 0;
    if (series) {
        have = shipped_picture("series-26", ADDED_RACE_W, ADDED_RACE_H, &img);
        if (!have) return 0;
    }
    uint8_t usable[256];
    memset(usable, 1, sizeof usable);
    usable[POINTER_COLOUR] = usable[SEE_THROUGH] = 0;   /* the screen's own */
    char why[160], text[MOD_INI_NAME_MAX + 4];
    size_t size = 0;
    AddedCardName letters;
    uint8_t *mask = NULL;
    const int named = added_card_name_letters(series ? "'26 Series" : "'96 Tournament", 1, &letters, &mask, text, (int)sizeof text);
    uint8_t *const bank = added_race_card_bank(card, have ? &img : NULL, named ? &letters : NULL, palette, usable, &size, why, sizeof why);
    if (have) png_free(img.pixels);
    free(mask);
    if (bank == NULL) {
        port_log("race type card: %s\n", why);
        return 0;
    }
    return ea_bank_put(bank, size, "a race type card");
}
