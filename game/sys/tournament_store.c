/* port: see tournament_store.h. */
#include "game/sys/tournament_store.h"

#include "formats/card_art.h"
#include "formats/mod_ini.h"
#include "formats/png.h"
#include "game/platform/platform.h"
#include "game/sys/edition_file.h"
#include "game/sys/port_log.h"
#include "game/sys/tournament_file.h"
#include "game/sys/tournament_progress.h"

#include <stdio.h>
#include <string.h>

enum { REL_MAX = MOD_INI_ID_MAX + 48 };

static int refuse(char *why, size_t cap, const char *text)
{
    if (why != NULL && cap > 0) snprintf(why, cap, "%s", text);
    return 0;
}

static void rel_of(const char *id, const char *tail, char out[REL_MAX])
{
    snprintf(out, REL_MAX, "tournaments/%s.ini%s", id, tail);
}

/* 1 when `id` is one the player may write */
static int players(const char *id)
{
    return id != NULL && mod_ini_id_ok(id) && strcmp(id, "original") != 0 && !tournament_is_ours(id);
}

static int taken(const char *id)
{
    char rel[REL_MAX];
    rel_of(id, "", rel);
    return tournament_is_ours(id) || platform_user_exists(rel) || edition_mod_recipe(id, MOD_TYPE_TOURNAMENT, NULL, 0);
}

void tournament_store_new_id(const char *name, char out[MOD_INI_ID_MAX + 1])
{
    char stem[MOD_INI_ID_MAX + 1];
    size_t n = 0;
    for (const char *p = name; *p != '\0' && n < MOD_INI_ID_MAX - 3; p++) {   /* room kept for "-NN" */
        const char c = *p >= 'A' && *p <= 'Z' ? (char)(*p - 'A' + 'a') : *p;
        const int keep = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
        if (keep) stem[n++] = c;
        else if (n > 0 && stem[n - 1] != '-') stem[n++] = '-';
    }
    while (n > 0 && stem[n - 1] == '-') n--;
    stem[n] = '\0';
    if (!mod_ini_id_ok(stem) || strcmp(stem, "original") == 0) snprintf(stem, sizeof stem, "tournament");
    snprintf(out, MOD_INI_ID_MAX + 1, "%s", stem);
    for (int k = 2; taken(out) && k < 100; k++) snprintf(out, MOD_INI_ID_MAX + 1, "%s-%d", stem, k);
}

/* 1 when `a` and `b` race the same tracks in the same order */
static int same_tracks(const TournamentIni *a, const TournamentIni *b)
{
    if (a->races != b->races) return 0;
    for (int i = 0; i < a->races; i++)
        if (strcmp(a->race[i].track, b->race[i].track) != 0) return 0;
    return 1;
}

int tournament_store_save(const char *id, const TournamentIni *t, char *why, size_t why_cap)
{
    if (!players(id)) return refuse(why, why_cap, "That tournament cannot be changed");
    char own[REL_MAX];
    rel_of(id, "", own);
    if (!platform_user_exists(own) && edition_mod_recipe(id, MOD_TYPE_TOURNAMENT, NULL, 0))   /* port (BYTES-685): a copy would hide the mod's updates */
        return refuse(why, why_cap, "That tournament comes from a mod: copy it to change it");
    static char text[TOURNAMENT_MAX_SIZE];
    static TournamentIni check, old;
    const int size = tournament_ini_format(t, text, sizeof text);
    if (size <= 0) return refuse(why, why_cap, "The tournament is too long to save");
    if (!tournament_ini_parse((const uint8_t *)text, (size_t)size, &check, why, why_cap)) return 0;   /* never a file the game refuses */
    const int was = tournament_load(id, &old, NULL, 0);
    char rel[REL_MAX], fresh[REL_MAX];
    rel_of(id, "", rel), rel_of(id, ".new", fresh);
    if (!platform_user_mkdirs("tournaments") || !platform_user_write_file_at(fresh, (const uint8_t *)text, (size_t)size))
        return refuse(why, why_cap, "The tournament could not be saved");
    if ((platform_user_exists(rel) && !platform_user_remove_tree(rel)) || !platform_user_rename(fresh, rel)) {
        port_log("tournament_store: %s could not be put in place of %s\n", fresh, rel);
        return refuse(why, why_cap, "The tournament could not be saved");
    }
    if (was && !same_tracks(&old, &check)) {
        TournamentProgress p = tournament_progress_load(id);
        tournament_progress_restart(&p);
        if (!tournament_progress_save(id, &p)) port_log("tournament_store: the progress of %s could not be started again\n", id);
    }
    port_log("tournament_store: saved %s\n", id);
    return 1;
}

static void art_of(const char *id, const char *tail, char out[REL_MAX])
{
    snprintf(out, REL_MAX, "tournaments/%s.png%s", id, tail);
}

/* 1 when the game would show it as the card (formats/card_art.h) */
static int card_picture(const uint8_t *png, size_t size)
{
    PngImage img;
    if (size > CARD_ART_MAX || png_read(png, size, &img) != PNG_OK) return 0;
    const int fits = img.width == CARD_ART_W && img.height == CARD_ART_H;
    png_free(img.pixels);
    return fits;
}

int tournament_store_save_art(const char *id, const uint8_t *png, size_t size, char *why, size_t why_cap)
{
    char rel[REL_MAX], fresh[REL_MAX], ini[REL_MAX];
    if (!players(id)) return refuse(why, why_cap, "That tournament cannot be changed");
    rel_of(id, "", ini);
    if (!platform_user_exists(ini)) return refuse(why, why_cap, "There is no such tournament");
    if (!card_picture(png, size)) return refuse(why, why_cap, "That picture cannot be used as a card");
    art_of(id, "", rel), art_of(id, ".new", fresh);
    if (!platform_user_write_file_at(fresh, png, size) || (platform_user_exists(rel) && !platform_user_remove_tree(rel))
        || !platform_user_rename(fresh, rel))
        return refuse(why, why_cap, "The picture could not be saved");
    port_log("tournament_store: picture of %s saved\n", id);
    return 1;
}

int tournament_store_remove_art(const char *id, char *why, size_t why_cap)
{
    char rel[REL_MAX];
    if (!players(id)) return refuse(why, why_cap, "That tournament cannot be changed");
    art_of(id, "", rel);
    if (platform_user_exists(rel) && !platform_user_remove_tree(rel)) return refuse(why, why_cap, "The picture could not be removed");
    return 1;
}

int tournament_store_delete(const char *id, char *why, size_t why_cap)
{
    char rel[REL_MAX];
    if (!players(id)) return refuse(why, why_cap, "That tournament cannot be deleted");
    rel_of(id, "", rel);
    if (!platform_user_exists(rel)) return refuse(why, why_cap, "There is no such tournament");
    char progress[REL_MAX];
    snprintf(progress, sizeof progress, "tournaments/progress/%s.ini", id);
    if (!platform_user_remove_tree(rel)) return refuse(why, why_cap, "The tournament could not be deleted");
    if (platform_user_exists(progress) && !platform_user_remove_tree(progress)) port_log("tournament_store: %s stays\n", progress);
    if (!tournament_store_remove_art(id, NULL, 0)) port_log("tournament_store: the picture of %s stays\n", id);
    port_log("tournament_store: deleted %s\n", id);
    return 1;
}
