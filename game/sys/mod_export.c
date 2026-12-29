/* port (BYTES-685): see mod_export.h. */
#include "game/sys/mod_export.h"

#include "formats/edition_ini.h"
#include "formats/exchange.h"
#include "formats/mod_check.h"
#include "formats/tournament_ini.h"
#include "formats/zip.h"
#include "game/platform/platform.h"
#include "game/sys/edition_file.h"
#include "game/sys/port_log.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { REL_MAX = 160, CARD_MAX = 16384 };

static int refuse(char *why, size_t cap, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(why, cap, fmt, ap);
    va_end(ap);
    return 0;
}

/* `text` (the card, `n` of CARD_MAX used) with the line after it; 0 once it does not fit */
static int line(char *text, size_t *n, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    const int k = vsnprintf(text + *n, CARD_MAX - *n, fmt, ap);
    va_end(ap);
    if (k < 0 || (size_t)k >= CARD_MAX - *n) return 0;
    *n += (size_t)k;
    return 1;
}

/* the recipe of `from` (free it with platform_free_file): the player's file, else an installed mod's */
static uint8_t *recipe_of(int type, const char *from, size_t *size)
{
    char rel[REL_MAX];
    snprintf(rel, sizeof rel, "%s/%s.ini", type == MOD_TYPE_EDITION ? "editions" : "tournaments", from);
    uint8_t *data = platform_user_read_file_at(rel, size);
    if (data == NULL && edition_mod_recipe(from, type, rel, sizeof rel)) data = platform_user_read_file_at(rel, size);
    return data;
}

/* the version of the installed mod `id` into `version`; 0 when it is not there or made_with= could not hold it */
static int version_of(const char *id, char version[MOD_INI_VERSION_MAX + 1])
{
    char rel[REL_MAX];
    snprintf(rel, sizeof rel, "mods/%s/mod.ini", id);
    size_t size = 0;
    uint8_t *data = platform_user_read_file_at(rel, &size);
    if (data == NULL) return 0;
    ModInfo card;
    char why[160];
    const int ok = mod_ini_parse(data, size, &card, why, sizeof why) && strpbrk(card.version, ", @") == NULL;
    platform_free_file(data);
    if (ok) snprintf(version, MOD_INI_VERSION_MAX + 1, "%s", card.version);
    return ok;
}

/* the card: name from the recipe, needs= and made_with= from what it names */
static int card_text(int type, const ModExportCard *card, const char *name, const ModNeeds *needs, char *text, size_t *n)
{
    *n = 0;
    int ok = line(text, n, "id=%s\nname=%s\nversion=%s\ntype=%s\n", card->id, name, card->version, type == MOD_TYPE_EDITION ? "edition" : "tournament");
    if (ok && card->author != NULL && card->author[0] != '\0') ok = line(text, n, "author=%s\n", card->author);
    for (int i = 0; ok && i < needs->count; i++) ok = line(text, n, "%s%s", i == 0 ? "needs=" : ",", needs->id[i]);
    if (ok && needs->count > 0) ok = line(text, n, "\n");
    int made = 0;
    for (int i = 0; ok && i < needs->count; i++) {
        char version[MOD_INI_VERSION_MAX + 1];
        if (version_of(needs->id[i], version)) ok = line(text, n, "%s%s@%s", made++ == 0 ? "made_with=" : ",", needs->id[i], version);
    }
    if (ok && made > 0) ok = line(text, n, "\n");
    return ok;
}

/* the recipe's own name: the mod's */
static int name_of(int type, const uint8_t *data, size_t size, char *name, size_t cap)
{
    char why[160];
    if (type == MOD_TYPE_EDITION) {
        static Edition e;
        if (!edition_parse(data, size, &e, why, sizeof why)) return 0;
        snprintf(name, cap, "%s", e.name);
    } else {
        static TournamentIni t;
        if (!tournament_ini_parse(data, size, &t, why, sizeof why)) return 0;
        snprintf(name, cap, "%s", t.name);
    }
    return 1;
}

/* exports/<id>-<version>.zip, with what a file's name cannot hold made '-' */
static void path_of(const ModExportCard *card, char path[MOD_EXPORT_PATH])
{
    char version[MOD_INI_VERSION_MAX + 1];
    snprintf(version, sizeof version, "%s", card->version);
    for (char *p = version; *p != '\0'; p++)
        if (!((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || (*p >= '0' && *p <= '9') || *p == '.' || *p == '_')) *p = '-';
    snprintf(path, MOD_EXPORT_PATH, "exports/%s-%s.zip", card->id, version);
}

/* the zip of the card and the recipe, checked as an install checks it (malloc'd) */
static uint8_t *zip_of(int type, const char *card, size_t card_size, const uint8_t *recipe, size_t recipe_size, size_t *size, char *why, size_t why_cap)
{
    FileSet set;
    fileset_init(&set);
    uint8_t *zip = NULL;
    if (fileset_add(&set, "mod.ini", (const uint8_t *)card, card_size)
        && fileset_add(&set, type == MOD_TYPE_EDITION ? "edition.ini" : "tournament.ini", recipe, recipe_size))
        zip = zip_write_stored(&set, size);
    fileset_free(&set);
    if (zip == NULL) {
        refuse(why, why_cap, "the zip could not be made");
        return NULL;
    }
    ModCheck c;
    if (!mod_check_zip(zip, *size, &c, why, why_cap)) {
        free(zip);
        return NULL;
    }
    mod_check_free(&c);
    return zip;
}

int mod_export(int type, const char *from, const ModExportCard *card, char path[MOD_EXPORT_PATH], char *why, size_t why_cap)
{
    path[0] = '\0';
    if (!mod_ini_id_ok(card->id)) return refuse(why, why_cap, "\"%.40s\" is not a mod's id: small letters, digits and -", card->id);
    if (card->version == NULL || card->version[0] == '\0') return refuse(why, why_cap, "give it a version");
    size_t recipe_size = 0;
    uint8_t *recipe = mod_ini_id_ok(from) ? recipe_of(type, from, &recipe_size) : NULL;
    if (recipe == NULL) return refuse(why, why_cap, "there is no %s called %.40s", type == MOD_TYPE_EDITION ? "edition" : "tournament", from);
    static ModNeeds needs;
    static char text[CARD_MAX];
    char name[128];
    size_t n = 0, size = 0;
    uint8_t *zip = NULL;
    int ok = mod_recipe_needs(type, recipe, recipe_size, &needs, why, why_cap);
    ok = ok && name_of(type, recipe, recipe_size, name, sizeof name);
    if (ok && !card_text(type, card, name, &needs, text, &n)) ok = refuse(why, why_cap, "the card is too long");
    if (ok) ok = (zip = zip_of(type, text, n, recipe, recipe_size, &size, why, why_cap)) != NULL;
    if (ok) {
        path_of(card, path);
        if (!platform_user_mkdirs("exports") || !platform_user_write_file_at(path, zip, size)) {
            path[0] = '\0';
            ok = refuse(why, why_cap, "the zip could not be written in exports/");
        }
    }
    if (ok) port_log("mods: %s made into %s\n", from, path);
    free(zip);
    platform_free_file(recipe);
    return ok;
}
