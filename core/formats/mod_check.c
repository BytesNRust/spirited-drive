/* See mod_check.h. */
#include "formats/mod_check.h"
#include "formats/tournament_ini.h"
#include "formats/stock_content.h"
#include "formats/edition_ini.h"

#include "formats/car_piece.h"
#include "formats/chunk.h"
#include "formats/cockpit_bank.h"
#include "formats/shape_bank.h"
#include "formats/track_piece.h"
#include "formats/exchange.h"
#include "formats/modpath.h"
#include "formats/png.h"
#include "formats/validate.h"
#include "formats/wav.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

static int refuse(char *why, size_t cap, const char *format, ...) __attribute__((format(printf, 3, 4)));
static int refuse(char *why, size_t cap, const char *format, ...)
{
    if (why != NULL && cap > 0) {
        va_list ap;
        va_start(ap, format);
        vsnprintf(why, cap, format, ap);
        va_end(ap);
    }
    return 0;
}

/* ---- names */

/* the path's components: their count, and the first, the last and the last's extension (after its last '.', "" without one) */
typedef struct {
    int count;
    char first[ZIP_NAME_MAX + 1];
    const char *last, *ext;
} Parts;

static Parts parts_of(const char *rel)
{
    Parts p = { 1, "", rel, "" };
    const char *slash = strchr(rel, '/');
    const size_t first = slash != NULL ? (size_t)(slash - rel) : strlen(rel);
    memcpy(p.first, rel, first);
    p.first[first] = '\0';
    for (const char *c = rel; *c; c++)
        if (*c == '/') p.count++, p.last = c + 1;
    const char *dot = strrchr(p.last, '.');
    p.ext = dot != NULL ? dot + 1 : "";
    return p;
}

static int is(const char *a, const char *b) { return strcasecmp(a, b) == 0; }

static int litter(const Parts *p)
{
    return is(p->first, "__MACOSX") || is(p->last, ".DS_Store") || is(p->last, "Thumbs.db") || is(p->last, "desktop.ini") ||
           strncmp(p->last, "._", 2) == 0 ||
           is(p->first, ".unsaved");   /* Studio: what Discard would put back (editor/kit_unsaved.h) */
}

/* The folders of the CD's tree and the extensions each holds there, "-" for a name without one (docs/modding/inventory.md §1): a game
 * file anywhere else, or of another type, is nothing the game would ask for. GAMEDATA/ is the player's (config, replays, modem), never a
 * mod's (dep59 step 2). */
static const struct {
    const char *dir, *exts;
} GAME_FOLDERS[] = {
    { "FRONTEND/ART", " ENG FFN FSH GER INV QFS " },        { "FRONTEND/GART", " ENG FFN FSH GER INV QFS " },
    { "FRONTEND/ART/CHECK", " FSH INV QFS " },              { "FRONTEND/GART/CHECK", " FSH INV QFS " },
    { "FRONTEND/ART/OPTION", " FSH INV QFS " },             { "FRONTEND/GART/OPTION", " FSH INV QFS " },
    { "FRONTEND/ART/CONTROL", " INV QFS " },                { "FRONTEND/GART/CONTROL", " INV QFS " },
    { "FRONTEND/ART/STATS", " INV QFS " },                  { "FRONTEND/GART/STATS", " INV QFS " },
    { "FRONTEND/ART/TRACKSEL", " INV QFS " },               { "FRONTEND/GART/TRACKSEL", " INV QFS " },
    { "FRONTEND/ART/FONTS", " FFN " },                      { "FRONTEND/GART/FONTS", " FFN " },
    { "FRONTEND/ART/IART", " - INV QFS TXT " },             { "FRONTEND/GART/IART", " - INV QFS TXT " },
    { "FRONTEND/SHOW", " QFS " },                           { "FRONTEND/GSHOW", " QFS " },
    { "FRONTEND/SPEECH", " EAS " },                         { "FRONTEND/GSPEECH", " EAS " },
    { "FRONTEND/MOVIE", " TGV " },                          { "FRONTEND/MUSIC", " AS4 ASF " },
    { "SIMDATA/CARFAMS", " - CFG CFM FSH OUT PDN " },       { "SIMDATA/CARSPECS", " - PBS " },
    { "SIMDATA/DASH", " FMM FSH " },                        { "SIMDATA/GDASH", " FMM FSH " },
    { "SIMDATA/ETRACKFM", " FAM " },                        { "SIMDATA/GTRACKFM", " FAM " },
    { "SIMDATA/NTRACKFM", " FAM " },
    { "SIMDATA/SLIDES", " QFS " },                          { "SIMDATA/GSLIDES", " QFS " },
    { "SIMDATA/MISC", " - B00 B01 B02 B03 B10 B11 B12 B13 B20 B21 B22 B23 FSB FSH MMB QFS TRI " },
    { "SIMDATA/SOUNDBNK", " BNK " },
};

/* whether `rel` (at least two parts, `p` its parts) is in a folder of the CD's tree with an extension that folder holds */
static int game_file(const Parts *p, const char *rel)
{
    const size_t dir = (size_t)(p->last - rel) - 1;
    const size_t n = strlen(p->ext);
    char ext[8] = " - ";
    if (n > 3) return 0;
    if (n > 0) {
        for (size_t i = 0; i < n; i++) ext[1 + i] = (char)(p->ext[i] >= 'a' && p->ext[i] <= 'z' ? p->ext[i] - 32 : p->ext[i]);
        ext[1 + n] = ' ', ext[2 + n] = '\0';
    }
    for (size_t i = 0; i < sizeof GAME_FOLDERS / sizeof GAME_FOLDERS[0]; i++)
        if (strlen(GAME_FOLDERS[i].dir) == dir && strncasecmp(rel, GAME_FOLDERS[i].dir, dir) == 0) return strstr(GAME_FOLDERS[i].exts, ext) != NULL;
    return 0;
}

ModFileKind mod_file_kind(const char *rel)
{
    const Parts p = parts_of(rel);
    if (litter(&p)) return MOD_KIND_SKIP;
    if (p.count >= 3 && (is(p.first, "SIMDATA") || is(p.first, "FRONTEND")))
        return game_file(&p, rel) ? MOD_KIND_GAME : MOD_KIND_NONE;
    if (p.count == 2 && (is(p.first, "track_light") || is(p.first, "track")) && is(p.ext, "txt")) return MOD_KIND_TEXT;
    if (p.count == 3 && (is(p.first, "car_masks") || is(p.first, "dash_masks") || is(p.first, "track_masks")) && is(p.ext, "png"))
        return MOD_KIND_PNG;
    if (p.count == 2 && (is(p.first, "car_pipes") || is(p.first, "car_popup")) && is(p.ext, "txt")) return MOD_KIND_TEXT;
    if (p.count == 2 && is(p.first, "sounds") && is(p.ext, "wav")) return MOD_KIND_WAV;
    if (p.count == 2 && is(p.first, "dash_wide") && is(p.ext, "png")) return MOD_KIND_PNG;   /* a car's wide dash (game/viewer/drive_wide_dash.c) */
    if (p.count == 2 && is(p.first, "dash_wide") && is(p.ext, "txt")) return MOD_KIND_TEXT;
    if (p.count == 3 && is(p.first, "skins") && car_piece_picture(rel)) return MOD_KIND_PNG;   /* a car piece's skin (dep59 step 3) */
    if (p.count == 1) {
        if (is(rel, "mod.ini")) return MOD_KIND_CARD;
        if (is(rel, "edition.ini") || is(rel, "tournament.ini")) return MOD_KIND_RECIPE;   /* port (BYTES-685) */
        if (car_piece_sound_wav(rel)) return MOD_KIND_WAV;   /* port (piece 2): a car piece's own sounds */
        if (is(rel, "car_envmap.png") || is(rel, "preview.png") || car_piece_picture(rel)) return MOD_KIND_PNG;   /* a car's pictures: dep59 step 3 */
        static const char *const DOCS[] = { "README", "README.txt", "README.md", "LICENSE", "LICENSE.txt", "LICENSE.md" };
        for (size_t i = 0; i < sizeof DOCS / sizeof DOCS[0]; i++)
            if (is(rel, DOCS[i])) return MOD_KIND_DOC;
    }
    return MOD_KIND_NONE;
}

/* ---- what each kind of piece may carry */

/* whether `rel` is <dir>/<name>/<file> with `name` `stem` (any case) */
static int in_stem_folder(const char *rel, const Parts *p, const char *dir, const char *stem)
{
    if (p->count != 3 || !is(p->first, dir)) return 0;
    const char *name = rel + strlen(p->first) + 1;
    const size_t n = (size_t)(p->last - name) - 1;
    return n == strlen(stem) && strncasecmp(name, stem, n) == 0;
}

/* whether `rel` is in the game folder `dir` (one level below it) with the extension `ext` ("" any) */
static int in_game_folder(const char *rel, const Parts *p, const char *dir, const char *ext)
{
    const size_t n = strlen(dir);
    return p->count == 3 && strncasecmp(rel, dir, n) == 0 && rel[n] == '/' && (ext[0] == '\0' || is(p->ext, ext));
}

/* a traffic or police car's model: their PDN has no size, so the collision takes it from the CFM (car_body_init) */
static int sizes_the_body(const char *rel, const Parts *p)
{
    static const char *const BY_MODEL[] = { "COPMUST", "COPCAMARO", "COPCAPRICE", "COPVIC", "WAGON", "CRX", "VANDURA", "BMW", "SUNBIRD",
                                            "JETTA", "RODEO", "AXXESS", "PROBE", "JEEP", "LEMANS", "PICKUP" };
    if (!in_game_folder(rel, p, "SIMDATA/CARFAMS", "CFM")) return 0;
    const size_t n = strlen(p->last) - strlen(".CFM");
    for (size_t i = 0; i < sizeof BY_MODEL / sizeof BY_MODEL[0]; i++)
        if (strlen(BY_MODEL[i]) == n && strncasecmp(p->last, BY_MODEL[i], n) == 0) return 1;
    return 0;
}

/* the files a tweak may not carry: what the race reads to run (docs/modding/inventory.md, "Files that change the race"): the track's TRI
 * and the rest of SIMDATA/MISC but its INFO (the B*, FSB, MMB, FSH and QFS there have no reader: in doubt, race), a car's PBS and PDN, the CFM of a car whose
 * PDN has no size, and the port's track/<TRACK>.txt (its tunnel, canyon and snow lines change the grip) */
static int changes_the_race(const char *rel, const Parts *p)
{
    const size_t n = strlen(p->last);
    const int info = n > 4 && p->ext[0] == '\0' && strncasecmp(p->last + n - 4, "INFO", 4) == 0;   /* <TRACK>INFO: the sky, look only */
    return (in_game_folder(rel, p, "SIMDATA/MISC", "") && !info) || in_game_folder(rel, p, "SIMDATA/CARSPECS", "") ||
           in_game_folder(rel, p, "SIMDATA/CARFAMS", "PDN") || sizes_the_body(rel, p) ||
           (p->count == 2 && is(p->first, "track") && is(p->ext, "txt"));
}

/* whether `rel` is one of the wide dash's files of the car `stem`, any case: the names the game reads */
static int wide_dash_file(const char *stem, const char *rel)
{
    static const char *const AFTER[] = { ".png", ".txt", "_body.png", "_wiper.png", "_wiper1.png", "_wiper2.png", "_wiper3.png", "_wiper4.png", "_mask.png",
                                         "_wiper_side.png", "_wiper_top.png" };
    const size_t dir = strlen("dash_wide/"), n = strlen(stem);
    if (strlen(rel) < dir + n || strncasecmp(rel, "dash_wide/", dir) != 0 || strncasecmp(rel + dir, stem, n) != 0) return 0;
    for (size_t i = 0; i < sizeof AFTER / sizeof AFTER[0]; i++)
        if (is(rel + dir + n, AFTER[i])) return 1;
    return 0;
}

static int dash_file(const char *stem, const char *rel)
{
    char paths[CAR_PIECE_DASH_FILES][CAR_PIECE_PATH];
    car_piece_dash_paths(stem, paths);
    for (int i = 0; i < CAR_PIECE_DASH_FILES; i++)
        if (is(rel, paths[i])) return 1;
    return 0;
}

static const char *recipe_name(int type) { return type == MOD_TYPE_EDITION ? "edition.ini" : "tournament.ini"; }

ModFileRule mod_file_rule(int type, const char *stem, const char *rel)
{
    const Parts p = parts_of(rel);
    const ModFileKind kind = mod_file_kind(rel);
    if (kind == MOD_KIND_CARD || kind == MOD_KIND_DOC || (kind == MOD_KIND_PNG && is(rel, "preview.png"))) return MOD_FILE_OK;
    if (type == MOD_TYPE_EDITION || type == MOD_TYPE_TOURNAMENT)   /* port (BYTES-685): its recipe, and nothing the game would lay over its own */
        return is(rel, recipe_name(type)) ? MOD_FILE_OK : MOD_FILE_FOREIGN;
    if (kind == MOD_KIND_RECIPE) return MOD_FILE_FOREIGN;
    if (type == MOD_TYPE_TRACK && strcmp(rel, "card.png") == 0) return MOD_FILE_OK;   /* port (dep59 step 5, T7e): its card, 208 x 127 (pictures_ok) */
    if (type == MOD_TYPE_TRACK) return track_piece_owns(stem, rel) ? MOD_FILE_OK : MOD_FILE_FOREIGN;   /* dep59 step 5: its stages' files */
    if (type == MOD_TYPE_CAR) {
        if (!car_piece_stem_ok(stem)) return MOD_FILE_FOREIGN;
        char paths[CAR_PIECE_FILES][CAR_PIECE_PATH];
        car_piece_paths(stem, paths);
        for (int i = 0; i < CAR_PIECE_FILES; i++)
            if (is(rel, paths[i])) return MOD_FILE_OK;
        if (kind == MOD_KIND_PNG && car_piece_picture(rel)) return MOD_FILE_OK;   /* port (dep59 step 3): its pictures and skins */
        if (car_piece_sound_wav(rel) || dash_file(stem, rel) || wide_dash_file(stem, rel)) return MOD_FILE_OK;
        const int mask = kind == MOD_KIND_PNG && (in_stem_folder(rel, &p, "car_masks", stem) || in_stem_folder(rel, &p, "dash_masks", stem));
        return mask ? MOD_FILE_OK : MOD_FILE_FOREIGN;
    }
    if (kind < 0 || (kind == MOD_KIND_PNG && car_piece_picture(rel)) || car_piece_sound_wav(rel)) return MOD_FILE_FOREIGN;   /* a car's own: no tweak brings one */
    return changes_the_race(rel, &p) ? MOD_FILE_RACE : MOD_FILE_OK;
}

int mod_file_of_piece(int type, const char *stem, const char *rel)
{
    const Parts p = parts_of(rel);
    if (stem == NULL || stem[0] == '\0') return 0;
    if (type == MOD_TYPE_TRACK) return track_piece_owns(stem, rel);
    if (type == MOD_TYPE_CAR) {
        if (!car_piece_stem_ok(stem)) return 0;
        char paths[CAR_PIECE_FILES][CAR_PIECE_PATH];
        car_piece_paths(stem, paths);
        for (int i = 0; i < CAR_PIECE_FILES; i++)
            if (is(rel, paths[i])) return 1;
        if (dash_file(stem, rel) || wide_dash_file(stem, rel)) return 1;
        return in_stem_folder(rel, &p, "car_masks", stem) || in_stem_folder(rel, &p, "dash_masks", stem) || in_stem_folder(rel, &p, "skins", stem);
    }
    return 0;
}

int mod_track_light_changes_race(const char *text, size_t n)
{
    for (size_t i = 0; i < n;) {
        while (i < n && (text[i] == ' ' || text[i] == '\t' || text[i] == '\r')) i++;   /* the line's first word */
        size_t w = i;
        while (w < n && text[w] != ' ' && text[w] != '\t' && text[w] != '\r' && text[w] != '\n' && text[w] != '#') w++;
        const size_t len = w - i;
        if ((len == 6 && strncmp(text + i, "tunnel", 6) == 0) || (len == 4 && strncmp(text + i, "snow", 4) == 0) || (len == 8 && strncmp(text + i, "snow_map", 8) == 0)) return 1;
        while (w < n && text[w] != '\n') w++;
        i = w + 1;
    }
    return 0;
}

/* the folder that is the mod's root: "" when the card is at the zip's root, else the one top folder that holds the card and everything
 * else (the litter apart); 0 when there is neither */
int mod_zip_root(const ZipArchive *z, char root[ZIP_NAME_MAX + 1])
{
    char rel[ZIP_NAME_MAX + 1];
    root[0] = '\0';
    for (size_t i = 0; i < z->count; i++)
        if (modpath_clean(z->entries[i].name, rel, sizeof rel) && is(rel, "mod.ini")) return 1;
    for (size_t i = 0; i < z->count; i++) {
        if (!modpath_clean(z->entries[i].name, rel, sizeof rel)) continue;
        const Parts p = parts_of(rel);
        if (litter(&p)) continue;
        if (root[0] == '\0') snprintf(root, ZIP_NAME_MAX + 1, "%s/", p.first);
        if (strncmp(rel, root, strlen(root)) != 0 && strcmp(rel, p.first) != 0) return 0;   /* outside the folder */
    }
    if (root[0] == '\0') return 0;
    char card[ZIP_NAME_MAX + 16];
    snprintf(card, sizeof card, "%smod.ini", root);
    for (size_t i = 0; i < z->count; i++)
        if (modpath_clean(z->entries[i].name, rel, sizeof rel) && is(rel, card)) return 1;
    root[0] = '\0';
    return 0;
}

/* the path entry `entry_name` is installed at, below the mod's folder: its cleaned name without the root; 0 when it has none */
static int install_path(const ModCheck *c, const char *entry_name, char *rel, size_t cap)
{
    char clean[ZIP_NAME_MAX + 1];
    if (!modpath_clean(entry_name, clean, sizeof clean)) return 0;
    const size_t r = strlen(c->root);
    if (strncmp(clean, c->root, r) != 0 || clean[r] == '\0' || strlen(clean + r) + 1 > cap) return 0;
    memcpy(rel, clean + r, strlen(clean + r) + 1);
    return 1;
}

/* ---- content */

static int text_ok(const uint8_t *data, size_t size, size_t max) { return size <= max && memchr(data, '\0', size) == NULL; }

/* what the race's readers refuse when they load, which the original's limits (validate_file) let through: a car's two shape banks, and
 * a dashboard's bank; 0 with `why` set */
static int banks_ok(const char *rel, const uint8_t *data, size_t size, char *why, size_t cap)
{
    const Parts p = parts_of(rel);
    if (in_game_folder(rel, &p, "SIMDATA/CARFAMS", "CFM")) {
        Chunk root, bank;
        const int open = chunk_open(&root, data, size) == CHUNK_OK;   /* the race reads the file as it is, packed or not */
        for (uint32_t child = 1; child <= 3; child += 2)
            if (!open || chunk_child(&root, child, &bank) != CHUNK_OK || bank.kind != CHUNK_KIND_BITMAP || !shape_bank_valid(bank.data, bank.size))
                return refuse(why, cap, "%s is not valid for the game: a shape bank it cannot read", rel);
    }
    if (in_game_folder(rel, &p, "SIMDATA/DASH", "FSH") || in_game_folder(rel, &p, "SIMDATA/GDASH", "FSH")) {
        char found[128];
        if (!cockpit_bank_load_check(data, size, found, sizeof found)) return refuse(why, cap, "%s is not valid for the game: %s", rel, found);
    }
    return 1;
}

/* entry `rel`'s content checked by its kind; 0 with `why` set when it is refused. A picture was measured already (pictures_ok). */
static int content_ok(ModFileKind kind, const char *rel, const uint8_t *data, size_t size, ModCheck *c, char *why, size_t cap)
{
    switch (kind) {
    case MOD_KIND_GAME: {
        Report report;
        report_init(&report);
        validate_file(data, size, rel, &report);
        int ok = 1;
        for (size_t i = 0; ok && i < report.count; i++) {
            const Finding *f = &report.item[i];
            if (!f->limit->fatal) continue;
            const size_t n = strlen(rel);   /* the finding starts with the file's name, already said */
            const char *found = strncmp(f->item, rel, n) == 0 && strncmp(f->item + n, ": ", 2) == 0 ? f->item + n + 2 : f->item;
            ok = refuse(why, cap, "%s is not valid for the game: %s (%s)", rel, found, f->limit->id);
        }
        report_free(&report);
        return ok && banks_ok(rel, data, size, why, cap);
    }
    case MOD_KIND_TEXT: return text_ok(data, size, MOD_TEXT_MAX) ? 1 : refuse(why, cap, "%s is not a text file of up to 1 MB", rel);
    case MOD_KIND_DOC: return text_ok(data, size, MOD_DOC_MAX) ? 1 : refuse(why, cap, "%s is not a text file of up to 64 KB", rel);
    case MOD_KIND_PNG: {
        PngImage image;
        const PngResult read = png_read(data, size, &image);
        if (read != PNG_OK) return refuse(why, cap, "%s is not a readable PNG (png: %s)", rel, png_result_str(read));
        png_free(image.pixels);
        if (is(rel, "preview.png")) c->has_preview = 1;
        return 1;
    }
    case MOD_KIND_WAV: {
        WavInfo info;
        uint8_t *pcm = NULL;
        const int good = wav_read(data, size, &info, &pcm) == WAV_OK;
        free(pcm);
        return good ? 1 : refuse(why, cap, "%s is not a readable WAV", rel);
    }
    case MOD_KIND_CARD: return mod_ini_parse(data, size, &c->info, why, cap);
    case MOD_KIND_RECIPE: return 1;   /* recipe_ok reads it, with the card's needs */
    default: return refuse(why, cap, "%s is not a file the game reads", rel);
    }
}

/* ---- the whole check */

enum { KIND_FOLDER = -3 };   /* in the check's own list: a folder entry below the root (never installed, but its name is taken) */

/* entry `i`'s path below the root and its kind; 0 with `why` set when its name refuses the mod. *kind is MOD_KIND_SKIP for the litter
 * and the root's own entry, KIND_FOLDER for any other folder entry. */
static int entry_ok(const ZipArchive *z, size_t i, const ModCheck *c, char *rel, int *kind, char *why, size_t cap)
{
    const ZipEntry *e = &z->entries[i];
    char clean[ZIP_NAME_MAX + 1];
    if (!modpath_clean(e->name, clean, sizeof clean)) return refuse(why, cap, "%s: the name leaves the mod's folder", e->name);
    if (e->is_special) return refuse(why, cap, "%s is a link or a special file", e->name);
    const Parts p = parts_of(clean);
    *kind = MOD_KIND_SKIP;
    if (litter(&p)) return 1;
    if (!install_path(c, e->name, rel, ZIP_NAME_MAX + 1)) {
        if (c->root[0] != '\0' && strcmp(clean, p.first) == 0 && e->is_dir) return 1;   /* the root folder's own entry */
        return refuse(why, cap, "%s is outside the mod's folder", e->name);
    }
    if (e->is_dir) return *kind = KIND_FOLDER, 1;
    *kind = mod_file_kind(rel);
    if (*kind == MOD_KIND_NONE) return refuse(why, cap, "%s is not a file the game reads", rel);
    return 1;
}

/* whether the file `file` would need the name of a folder the zip makes: a folder entry of that name, or the folder above another entry */
static int folder_named(const char *file, char (*rels)[ZIP_NAME_MAX + 1], const int *kinds, size_t count)
{
    const size_t n = strlen(file);
    for (size_t j = 0; j < count; j++) {
        if (kinds[j] < 0 && kinds[j] != KIND_FOLDER) continue;
        if (kinds[j] == KIND_FOLDER && is(rels[j], file)) return 1;
        if (strlen(rels[j]) > n && rels[j][n] == '/' && strncasecmp(rels[j], file, n) == 0) return 1;
    }
    return 0;
}

static int names_ok(const ZipArchive *z, ModCheck *c, char (*rels)[ZIP_NAME_MAX + 1], int *kinds, char *why, size_t cap)
{
    for (size_t i = 0; i < z->count; i++) {
        if (!entry_ok(z, i, c, rels[i], &kinds[i], why, cap)) return 0;
        if (kinds[i] < 0) continue;
        for (size_t j = 0; j < i; j++)
            if (kinds[j] >= 0 && is(rels[i], rels[j])) return refuse(why, cap, "%s and %s are the same file", rels[j], rels[i]);
    }
    for (size_t i = 0; i < z->count; i++)
        if (kinds[i] >= 0 && folder_named(rels[i], rels, kinds, z->count)) return refuse(why, cap, "%s is both a file and a folder", rels[i]);
    return 1;
}

/* a wide dash's wiper drawing, <stem>_wiper_side.png or _top.png: a small picture of the arm and blade, not a screen of the dash */
static int wiper_drawing(const char *rel)
{
    const size_t n = strlen(rel);
    return (n > 15 && strcasecmp(rel + n - 15, "_wiper_side.png") == 0) || (n > 14 && strcasecmp(rel + n - 14, "_wiper_top.png") == 0);
}

/* every picture's size read from its header before any is unpacked and read: each within its limit, all of them within the total */
static int pictures_ok(const ZipArchive *z, const ModCheck *c, char (*rels)[ZIP_NAME_MAX + 1], const int *kinds, char *why, size_t cap)
{
    uint64_t total = 0;
    for (size_t i = 0; i < z->count; i++) {
        if (kinds[i] != MOD_KIND_PNG) continue;
        uint8_t *data = NULL;
        size_t size = 0;
        const ZipResult r = zip_extract(z, i, &data, &size);
        if (r != ZIP_OK) return refuse(why, cap, "%s: %s", rels[i], zip_result_text(r));
        uint32_t w, h;
        const int read = png_size(data, size, &w, &h) == PNG_OK;
        free(data);
        if (!read) return refuse(why, cap, "%s is not a readable PNG", rels[i]);
        const int preview = is(rels[i], "preview.png");
        if (preview && (w > MOD_PREVIEW_W || h > MOD_PREVIEW_H))
            return refuse(why, cap, "preview.png is larger than %d x %d", MOD_PREVIEW_W, MOD_PREVIEW_H);
        if (c->info.type == MOD_TYPE_TRACK && strcmp(rels[i], "card.png") == 0 && (w != MOD_TRACK_CARD_W || h != MOD_TRACK_CARD_H))
            return refuse(why, cap, "card.png is %u x %u, not %d x %d", (unsigned)w, (unsigned)h, MOD_TRACK_CARD_W, MOD_TRACK_CARD_H);
        const int wide = parts_of(rels[i]).count == 2 && is(parts_of(rels[i]).first, "dash_wide");
        if (wide && wiper_drawing(rels[i])) {
            if (w > MOD_WIPER_DRAWING_W || h > MOD_WIPER_DRAWING_H)
                return refuse(why, cap, "%s is larger than %d x %d", rels[i], MOD_WIPER_DRAWING_W, MOD_WIPER_DRAWING_H);
        } else if (wide && (w != MOD_WIDE_DASH_W || h != MOD_WIDE_DASH_H))
            return refuse(why, cap, "%s is %u x %u, not %d x %d", rels[i], (unsigned)w, (unsigned)h, MOD_WIDE_DASH_W, MOD_WIDE_DASH_H);
        if (!wide && (w > MOD_PNG_MAX_SIDE || h > MOD_PNG_MAX_SIDE)) return refuse(why, cap, "%s is larger than %d x %d", rels[i], MOD_PNG_MAX_SIDE, MOD_PNG_MAX_SIDE);
        total += (uint64_t)w * h;
        if (total > MOD_PNG_MAX_PIXELS) return refuse(why, cap, "the mod's pictures add up to more than %u pixels", (unsigned)MOD_PNG_MAX_PIXELS);
    }
    return 1;
}

static int contents_ok(const ZipArchive *z, ModCheck *c, char (*rels)[ZIP_NAME_MAX + 1], const int *kinds, char *why, size_t cap)
{
    for (size_t i = 0; i < z->count; i++) {
        if (kinds[i] < 0) continue;
        uint8_t *data = NULL;
        size_t size = 0;
        const ZipResult r = zip_extract(z, i, &data, &size);
        if (r != ZIP_OK) return refuse(why, cap, "%s: %s", rels[i], zip_result_text(r));
        const int good = content_ok((ModFileKind)kinds[i], rels[i], data, size, c, why, cap);
        free(data);
        if (!good) return 0;
        c->entries[c->entry_count].index = i;
        memcpy(c->entries[c->entry_count].path, rels[i], sizeof rels[i]);
        c->entry_count++, c->bytes += size, c->kinds[kinds[i]]++;
    }
    return c->kinds[MOD_KIND_CARD] == 1 ? 1 : refuse(why, cap, "the mod has no mod.ini");
}

/* the card read before any other file: what the piece is decides what it may carry */
static int card_first(const ZipArchive *z, ModCheck *c, const int *kinds, char *why, size_t cap)
{
    for (size_t i = 0; i < z->count; i++) {
        if (kinds[i] != MOD_KIND_CARD) continue;
        uint8_t *data = NULL;
        size_t size = 0;
        const ZipResult r = zip_extract(z, i, &data, &size);
        if (r != ZIP_OK) return refuse(why, cap, "mod.ini: %s", zip_result_text(r));
        const int parsed = mod_ini_parse(data, size, &c->info, why, cap);
        free(data);
        return parsed;
    }
    return refuse(why, cap, "the mod has no mod.ini");
}

/* a card of a newer format is refused before the names are: its zip may hold files this game has no name for, and the player needs to
 * hear "update" */
static int format_ok(const ZipArchive *z, const ModCheck *c, char *why, size_t cap)
{
    for (size_t i = 0; i < z->count; i++) {
        char rel[ZIP_NAME_MAX + 1];
        if (!install_path(c, z->entries[i].name, rel, sizeof rel) || !is(rel, "mod.ini")) continue;
        uint8_t *data = NULL;
        size_t size = 0;
        if (zip_extract(z, i, &data, &size) != ZIP_OK) return 1;   /* card_first says what is wrong with it */
        ModInfo info;
        char reason[256];
        const int newer = !mod_ini_parse(data, size, &info, reason, sizeof reason) && info.format > MOD_FORMAT_MAX;
        free(data);
        return newer ? refuse(why, cap, "%s", reason) : 1;
    }
    return 1;
}

/* every file one its kind of piece may carry */
static int rules_ok(const ZipArchive *z, const ModCheck *c, char (*rels)[ZIP_NAME_MAX + 1], const int *kinds, char *why, size_t cap)
{
    for (size_t i = 0; i < z->count; i++) {
        if (kinds[i] < 0) continue;
        switch (mod_file_rule(c->info.type, c->info.stem, rels[i])) {
        case MOD_FILE_OK: break;
        case MOD_FILE_RACE: return refuse(why, cap, "%s changes the race: a tweak cannot carry it", rels[i]);
        case MOD_FILE_FOREIGN:
            if (c->info.type == MOD_TYPE_TWEAK) return refuse(why, cap, "%s is not one of the files of a tweak", rels[i]);
            if (c->info.type == MOD_TYPE_EDITION || c->info.type == MOD_TYPE_TOURNAMENT)
                return refuse(why, cap, "%s is not one of the files of %s", rels[i], c->info.type == MOD_TYPE_EDITION ? "an edition" : "a tournament");
            return refuse(why, cap, "%s is not one of the files of the %s %s", rels[i], c->info.type == MOD_TYPE_TRACK ? "track" : "car", c->info.stem);
        }
    }
    return 1;
}

/* a car or a track: the check the game makes before it lets it race (car_piece_check, track_piece_check), on its files as the zip has them */
static int piece_ok(const ZipArchive *z, const ModCheck *c, char (*rels)[ZIP_NAME_MAX + 1], const int *kinds, char *why, size_t cap)
{
    const int type = c->info.type;
    if (type != MOD_TYPE_CAR && type != MOD_TYPE_TRACK) return 1;
    FileSet set;
    fileset_init(&set);
    int ok = 1;
    for (size_t i = 0; i < z->count && ok; i++) {
        const int picture = type == MOD_TYPE_CAR && kinds[i] == MOD_KIND_PNG && car_piece_picture(rels[i]);
        const int engine = type == MOD_TYPE_CAR && kinds[i] == MOD_KIND_WAV && car_piece_sound_wav(rels[i]);
        if (kinds[i] != MOD_KIND_GAME && !picture && !engine) continue;   /* its files, a car's pictures and engine loops */
        uint8_t *data = NULL;
        size_t size = 0;
        const ZipResult r = zip_extract(z, i, &data, &size);
        ok = r == ZIP_OK ? fileset_add_owned(&set, rels[i], data, size) : refuse(why, cap, "%s: %s", rels[i], zip_result_text(r));
        if (r == ZIP_OK && !ok) free(data), refuse(why, cap, "out of memory");
    }
    if (ok) {
        Report report;
        report_init(&report);
        ok = type == MOD_TYPE_CAR ? car_piece_check(&c->info, &set, &report) : track_piece_check(&c->info, &set, NULL, &report);
        if (!ok) {
            refuse(why, cap, "the %s is not good", type == MOD_TYPE_CAR ? "car" : "track");
            for (size_t i = 0; i < report.count; i++)
                if (report.item[i].limit->fatal) {
                    refuse(why, cap, "%s: %s", report.item[i].limit->id, report.item[i].item);
                    break;
                }
        }
        report_free(&report);
    }
    fileset_free(&set);
    return ok;
}

/* port (BYTES-685): `id` into `out` once, unless it is the game's own */
static void need(ModNeeds *out, const char *id, int stock)
{
    if (stock) return;
    for (int i = 0; i < out->count; i++)
        if (strcmp(out->id[i], id) == 0) return;
    if (out->count < MOD_INI_NEEDS_MAX) snprintf(out->id[out->count++], sizeof out->id[0], "%s", id);
}

int mod_recipe_needs(int type, const uint8_t *data, size_t size, ModNeeds *out, char *why, size_t cap)
{
    const int edition = type == MOD_TYPE_EDITION;
    void *recipe = malloc(edition ? sizeof(Edition) : sizeof(TournamentIni));
    char reason[160];
    out->count = 0;
    if (recipe == NULL) return refuse(why, cap, "out of memory");
    int ok;
    if (edition) {
        const Edition *e = recipe;
        ok = edition_parse(data, size, recipe, reason, sizeof reason);
        for (int i = 0; ok && i < e->cars; i++) need(out, e->car[i], stock_car_of_id(e->car[i]) >= 0);
        for (int i = 0; ok && i < e->tracks; i++) need(out, e->track[i], stock_track_of_id(e->track[i]) >= 0);
        for (int i = 0; ok && i < e->tweaks; i++) need(out, e->tweak[i], 0);
    } else {
        const TournamentIni *t = recipe;
        ok = tournament_ini_parse(data, size, recipe, reason, sizeof reason);
        for (int i = 0; ok && i < t->cars; i++) need(out, t->car[i], stock_car_of_id(t->car[i]) >= 0);
        for (int i = 0; ok && i < t->races; i++) need(out, t->race[i].track, stock_track_of_id(t->race[i].track) >= 0);
    }
    free(recipe);
    return ok ? 1 : refuse(why, cap, "%s: %s", recipe_name(type), reason);
}

/* port (BYTES-685): an edition or a tournament has its recipe, and every piece it names that is not the game's own is in the card's needs */
static int recipe_ok(const ZipArchive *z, const ModCheck *c, char (*rels)[ZIP_NAME_MAX + 1], const int *kinds, char *why, size_t cap)
{
    const int type = c->info.type;
    if (type != MOD_TYPE_EDITION && type != MOD_TYPE_TOURNAMENT) return 1;
    uint8_t *card = NULL, *recipe = NULL;
    size_t card_size = 0, recipe_size = 0;
    for (size_t i = 0; i < z->count; i++) {   /* both were read once already, by contents_ok */
        if (kinds[i] == MOD_KIND_CARD && card == NULL && zip_extract(z, i, &card, &card_size) != ZIP_OK) card = NULL;
        if (kinds[i] == MOD_KIND_RECIPE && recipe == NULL && is(rels[i], recipe_name(type)) && zip_extract(z, i, &recipe, &recipe_size) != ZIP_OK)
            recipe = NULL;
    }
    ModNeeds *needs = malloc(sizeof *needs);
    int ok = needs != NULL && card != NULL ? 1 : refuse(why, cap, "out of memory");
    if (ok && recipe == NULL) ok = refuse(why, cap, "the mod has no %s", recipe_name(type));
    if (ok) {
        mod_ini_needs(card, card_size, needs);
        for (int i = 0; ok && i < needs->count; i++)
            if (strcmp(needs->id[i], c->info.id) == 0) ok = refuse(why, cap, "mod.ini: needs names the mod itself");
    }
    ModNeeds *named = ok ? malloc(sizeof *named) : NULL;
    if (ok && named == NULL) ok = refuse(why, cap, "out of memory");
    ok = ok && mod_recipe_needs(type, recipe, recipe_size, named, why, cap);
    for (int i = 0; ok && i < named->count; i++) {
        int in = 0;
        for (int k = 0; k < needs->count && !in; k++) in = strcmp(needs->id[k], named->id[i]) == 0;
        if (!in) ok = refuse(why, cap, "mod.ini: needs lacks %s, which %s names", named->id[i], recipe_name(type));
    }
    free(named), free(needs), free(card), free(recipe);
    return ok;
}

/* `whole`: the zip holds every file of the mod, so a car or a track is checked as the game checks it */
static int check_zip(const uint8_t *zip, size_t size, int whole, ModCheck *out, char *why, size_t why_cap)
{
    memset(out, 0, sizeof *out);
    ZipArchive z;
    const ZipResult r = zip_open(zip, size, &z);
    if (r != ZIP_OK) return refuse(why, why_cap, "%s", zip_result_text(r));
    if (!mod_zip_root(&z, out->root)) return zip_close(&z), refuse(why, why_cap, "the mod has no mod.ini at its root");
    char (*rels)[ZIP_NAME_MAX + 1] = calloc(z.count > 0 ? z.count : 1, sizeof *rels);
    int *kinds = calloc(z.count > 0 ? z.count : 1, sizeof *kinds);
    out->entries = calloc(z.count > 0 ? z.count : 1, sizeof *out->entries);
    int ok = rels != NULL && kinds != NULL && out->entries != NULL ? 1 : refuse(why, why_cap, "out of memory");
    ok = ok && format_ok(&z, out, why, why_cap) && names_ok(&z, out, rels, kinds, why, why_cap) && card_first(&z, out, kinds, why, why_cap) &&
         rules_ok(&z, out, rels, kinds, why, why_cap) && pictures_ok(&z, out, rels, kinds, why, why_cap) &&
         contents_ok(&z, out, rels, kinds, why, why_cap) && recipe_ok(&z, out, rels, kinds, why, why_cap) &&
         (!whole || piece_ok(&z, out, rels, kinds, why, why_cap));
    free(rels), free(kinds);
    zip_close(&z);
    if (!ok) mod_check_free(out);
    return ok;
}

int mod_check_zip(const uint8_t *zip, size_t size, ModCheck *out, char *why, size_t why_cap) { return check_zip(zip, size, 1, out, why, why_cap); }

int mod_check_zip_part(const uint8_t *zip, size_t size, ModCheck *out, char *why, size_t why_cap) { return check_zip(zip, size, 0, out, why, why_cap); }

void mod_check_free(ModCheck *c)
{
    if (c == NULL) return;
    free(c->entries);
    const ModCheck empty = { 0 };
    *c = empty;
}
