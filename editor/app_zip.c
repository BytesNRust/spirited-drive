/* Deliver > Zip of a kit car or a whole track (Studio M4, M6): build/piece is made first, then each file is set against the CD's car or track the kit started from
 * (provenance.h) and the table is shown; the zips are written only from there: build/<id>-<version>.zip to share (format2.h) and build/<id>.zip for Install and Drive,
 * and none while the CD lacks one of those files. The CD's hashes are kept in <kit>/studio/cd_hashes.ini. */
#include "app.h"
#include "app_job.h"
#include "library.h"
#include "aw6_import.h"

#include "format2.h"
#include "card_central.h"

#include "formats/car_piece.h"
#include "studio/car_card.h"
#include "formats/mod_ini.h"
#include "formats/mod_check.h"
#include "formats/mod_expand.h"
#include "formats/slots.h"
#include "studio/car_kit.h"
#include "studio/car_new.h"
#include "studio/fsio.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

enum { WARRIOR_SLOT = 8 };

/* the CD stem of the car the kit started from: the kit's own record, else (a kit made before it was kept) the car the card takes its sounds from, which
 * New car set to the same one; NULL for none */
static const char *base_stem(const App *a, char *kept, size_t cap)
{
    if (car_kit_base(a->car.root, kept, cap)) return kept;
    const char *from = a->car.info.sound_from;
    if (strcmp(from, "warrior") == 0) return slot_stems(SLOT_CAR)[WARRIOR_SLOT];
    const int model = from[0] != '\0' ? car_template_model(from) : -1;
    return model >= 0 ? slot_stems(SLOT_CAR)[model] : NULL;
}

/* the open kit, a car's or a whole track's: its folder and its card's version */
static int whole_track(const App *a) { return a->kind == APP_KIND_KIT || a->kind == APP_KIND_IMPORT; }
static const char *kit_root(const App *a) { return whole_track(a) ? a->dir : a->car.root; }
static const char *card_version(const App *a) { return whole_track(a) ? a->kit_info.version : a->edit.now.value[CE_VERSION]; }

/* mod_expand's ModCdRead over the CD folder `ctx` (any case) */
static uint8_t *cd_read(void *ctx, const char *path, size_t *size)
{
    char real[2 * APP_PATH];
    ExchangeError err;
    memset(&err, 0, sizeof err);
    return fsio_find_ci((const char *)ctx, path, real, sizeof real) ? fsio_read_file(real, size, &err) : NULL;
}

/* 1 when the game would install `zip` from this CD */
static int installs(const App *a, const uint8_t *zip, size_t size, char *why, size_t why_cap)
{
    uint8_t *whole = NULL;
    size_t whole_size = 0;
    if (!mod_expand(zip, size, cd_read, (void *)a->export_src.cd, &whole, &whole_size, why, why_cap)) return 0;
    ModCheck c;
    const int ok = mod_check_zip(whole != NULL ? whole : zip, whole != NULL ? whole_size : size, &c, why, why_cap);
    if (ok) mod_check_free(&c);
    free(whole);
    return ok;
}

/* <id>-<version>.zip, the version as a file name takes it */
static void shared_name(const App *a, const char *version, char *out, size_t cap)
{
    char safe[MOD_INI_VERSION_MAX + 1];
    snprintf(safe, sizeof safe, "%s", version);
    for (char *p = safe; *p != '\0'; ++p)
        if (strchr("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._-", *p) == NULL) *p = '_';
    const char *id = whole_track(a) ? a->kit_info.id : a->car.info.id[0] != '\0' ? a->car.info.id : a->car.info.stem;
    snprintf(out, cap, "%s-%s.zip", id, safe);
}

/* the version the dialog offers: the card's, or the first after it with no zip to share yet */
static void offered_version(App *a)
{
    snprintf(a->zip_version, sizeof a->zip_version, "%s", card_version(a));
    for (;;) {
        char name[128], path[2 * APP_PATH], next[MOD_INI_VERSION_MAX + 1];
        shared_name(a, a->zip_version, name, sizeof name);
        snprintf(path, sizeof path, "%s/build/%s", kit_root(a), name);
        if (!fsio_exists(path) || !car_edit_version_next(a->zip_version, next, sizeof next)) return;
        snprintf(a->zip_version, sizeof a->zip_version, "%s", next);
    }
}

/* 1 for the card's version line, spaced as a hand may have written it */
static int is_version_line(const char *p, const char *end)
{
    while (p < end && (*p == ' ' || *p == '\t')) ++p;
    if (end - p < 7 || memcmp(p, "version", 7) != 0) return 0;
    for (p += 7; p < end && (*p == ' ' || *p == '\t'); ++p) {}
    return p < end && *p == '=';
}

/* a whole track's mod.ini with its version= line saying a->zip_version */
static int keep_kit_version(App *a)
{
    char path[2 * APP_PATH], text[MOD_INI_MAX_SIZE], why[160];
    ExchangeError err;
    memset(&err, 0, sizeof err);
    snprintf(path, sizeof path, "%s/mod.ini", a->dir);
    size_t size = 0, n = 0;
    uint8_t *card = fsio_read_file(path, &size, &err);
    if (card == NULL) return snprintf(a->status, sizeof a->status, "mod.ini: %s", err.message), 0;
    for (const char *p = (const char *)card, *const end = p + size; p < end && n < sizeof text;) {
        const char *eol = memchr(p, '\n', (size_t)(end - p));
        const char *next = eol != NULL ? eol + 1 : end;
        if (is_version_line(p, next)) n += (size_t)snprintf(text + n, sizeof text - n, "version=%s\n", a->zip_version);
        else n += (size_t)snprintf(text + n, sizeof text - n, "%.*s", (int)(next - p), p);
        p = next;
    }
    free(card);
    ModInfo info;
    if (n >= sizeof text || !mod_ini_parse((const uint8_t *)text, n, &info, why, sizeof why))
        return snprintf(a->status, sizeof a->status, "mod.ini: %s", n >= sizeof text ? "the card does not fit" : why), 0;
    if (strcmp(info.version, a->zip_version) != 0) return snprintf(a->status, sizeof a->status, "mod.ini: it has no version= line to write %s in", a->zip_version), 0;
    if (!fsio_write_atomic(path, (const uint8_t *)text, n, &err)) return snprintf(a->status, sizeof a->status, "mod.ini: %s", err.message), 0;
    a->kit_info = info;
    return 1;
}

/* the dialog's version into the card, which the package of Install takes too: 0 with the card as it was and why in the status */
static int keep_version(App *a)
{
    if (a->kind == APP_KIND_KIT) return strcmp(a->zip_version, a->kit_info.version) == 0 || keep_kit_version(a);
    if (a->kind == APP_KIND_IMPORT) {
        char why[APP_MSG];
        if (strcmp(a->zip_version, a->kit_info.version) == 0) return 1;
        if (!aw6_project_save_version(a->dir, a->zip_version, why, sizeof why)) return snprintf(a->status, sizeof a->status, "version: %s", why), 0;
        snprintf(a->kit_info.version, sizeof a->kit_info.version, "%s", a->zip_version);
        return 1;
    }
    if (strcmp(a->zip_version, a->edit.now.value[CE_VERSION]) == 0) return 1;
    if (!car_edit_set(&a->edit, CE_VERSION, a->zip_version)) return 1;
    if (app_save(a)) return 1;
    car_edit_undo(&a->edit);
    return 0;
}

/* the zip to share, build/<id>-<version>.zip: format 2, none of the CD's files in it; its name into a->zip_shared */
static int write_shared(App *a, char *why, size_t why_cap)
{
    uint8_t *zip = NULL;
    size_t size = 0;
    app_job_slow();
    if (!format2_zip(&a->zip_files, &a->zip_table, a->export_src.cd, a->zip_job_version, a->zip_job_notes, &zip, &size, why, why_cap)) return 0;
    shared_name(a, a->zip_job_version, a->zip_shared, sizeof a->zip_shared);
    char path[2 * APP_PATH];
    ExchangeError err;
    memset(&err, 0, sizeof err);
    snprintf(path, sizeof path, "%s/build/%s", kit_root(a), a->zip_shared);
    int ok = installs(a, zip, size, why, why_cap);
    if (ok && !fsio_write_atomic(path, zip, size, &err)) ok = (snprintf(why, why_cap, "%s", err.message), 0);
    free(zip);
    if (!ok) a->zip_shared[0] = '\0';
    return ok;
}

int app_zip_to_show(const App *a, char *out, size_t cap)
{
    if (a->kind == APP_KIND_TRACK) return snprintf(out, cap, "%s", a->zip) > 0;   /* an own track's package is the zip to share too */
    return a->zip_written[0] != '\0' && snprintf(out, cap, "%s/build/%s", kit_root(a), a->zip_written) < (int)cap;
}

static int tweak_working(const App *a)
{
    return a->zip_ask == APP_ZIP_PACKING || a->zip_ask == APP_ZIP_CHECKING || a->zip_ask == APP_ZIP_APPLYING || a->zip_ask == APP_ZIP_REFRESHING;
}

int app_zip_busy(const App *a)
{
    return a->zip_ask == APP_ZIP_BUILDING || a->zip_ask == APP_ZIP_WRITING || tweak_working(a) || a->build_again != NULL;
}

void app_zip_close(App *a)
{
    app_job_wait(&a->zip_job);   /* it reads what is freed here */
    a->zip_ask = APP_ZIP_NONE;
    a->zip_compare = a->zip_tabling = 0;
    free(a->zip_base);
    a->zip_base = NULL;
    provenance_free(&a->zip_table);
    fileset_free(&a->zip_files);
}

/* A clone's card.png is its donor's Control Central photo (card_central.h), which is the CD's and says so in the file: what is shared carries the generic card in its place. The kit
 * and build/ keep it. 1 when it was swapped; a picture the author made has no such mark and stays. */
static int share_no_cd_card(FileSet *files)
{
    uint8_t *generic = NULL;
    size_t generic_len = 0;
    ExchangeError err = { { 0 } };
    for (size_t i = 0; i < files->count; ++i) {
        SetFile *f = &files->file[i];
        if (strcmp(f->name, "card.png") != 0 || !card_central_is_cd_photo(f->data, f->size)) continue;
        if (!car_card_generic_png(&generic, &generic_len, &err)) return 0;
        free(f->data);
        f->data = generic, f->size = generic_len;
        return 1;
    }
    return 0;
}

void app_compare_clear(App *a)
{
    free(a->compare);
    free(a->compare_paths);
    free(a->compare_cd);
    a->compare = NULL, a->compare_paths = NULL, a->compare_cd = NULL;
    a->compare_count = 0, a->compare_unchanged = 0, a->compare_have = 0;
}

/* a->zip_table's rows that are not the CD's unchanged, kept; the table is then closed */
static int keep_compare(App *a)
{
    const size_t n = a->zip_table.count;
    app_compare_clear(a);
    a->compare = (ProvenanceRow *)calloc(n > 0 ? n : 1, sizeof *a->compare);
    a->compare_paths = (char (*)[PROVENANCE_PATH])calloc(n > 0 ? n : 1, sizeof *a->compare_paths);
    a->compare_cd = (char (*)[PROVENANCE_PATH])calloc(n > 0 ? n : 1, sizeof *a->compare_cd);
    if (a->compare == NULL || a->compare_paths == NULL || a->compare_cd == NULL) {
        app_compare_clear(a);
        app_zip_close(a);
        return snprintf(a->status, sizeof a->status, "compare: out of memory"), 0;
    }
    for (size_t i = 0; i < n; ++i) {
        const ProvenanceRow *r = &a->zip_table.row[i];
        if (r->kind == PROVENANCE_CD) {
            snprintf(a->compare_cd[a->compare_unchanged++], sizeof a->compare_cd[0], "%s", r->path);
            continue;
        }
        const size_t at = a->compare_count++;
        a->compare[at] = *r;
        snprintf(a->compare_paths[at], sizeof a->compare_paths[at], "%s", r->path);
        a->compare[at].path = a->compare_paths[at];
    }
    a->compare_have = 1;
    app_zip_close(a);
    snprintf(a->status, sizeof a->status, "compared: %zu files yours or changed, %d of the CD's unchanged", a->compare_count, a->compare_unchanged);
    return 1;
}

/* the table of a->zip_files (read from build/piece when it is empty) against the CD files of a->zip_base; 0 with a->zip_why. The job's own thread. */
static int make_table(App *a)
{
    char piece[APP_PATH], studio[APP_PATH], cache[APP_PATH], why[APP_MSG];
    ExchangeError err;
    memset(&err, 0, sizeof err);
    why[0] = '\0';
    snprintf(piece, sizeof piece, "%s/build/piece", kit_root(a));
    snprintf(studio, sizeof studio, "%s/studio", kit_root(a));
    snprintf(cache, sizeof cache, "%s/studio/cd_hashes.ini", kit_root(a));
    mkdir(studio, 0755);   /* there already for most projects */
    a->zip_swapped = 0;
    if (a->zip_files.count == 0 && fsio_read_tree(piece, &a->zip_files, &err)) a->zip_swapped = share_no_cd_card(&a->zip_files);
    if (a->zip_files.count == 0 || !provenance_table(&a->zip_files, a->zip_base, a->zip_bases, a->export_src.cd, cache, &a->zip_table, why, sizeof why)) {
        snprintf(a->zip_why, sizeof a->zip_why, "zip: %s", err.message[0] != '\0' ? err.message : why);
        return 0;
    }
    return 1;
}

/* an import's files and the CD track they are set against */
static int import_files(App *a)
{
    char why[APP_MSG], track[8];
    fileset_init(&a->zip_files);
    if (!aw6_project_files(a->dir, &a->zip_files, track, sizeof track, why, sizeof why)) {
        fileset_free(&a->zip_files);
        return snprintf(a->zip_why, sizeof a->zip_why, "zip: %s", why), 0;
    }
    if (track[0] == '\0') {   /* every file would count as the player's own and the CD's would go in whole */
        fileset_free(&a->zip_files);
        return snprintf(a->zip_why, sizeof a->zip_why, "zip: this project does not say which of the game's tracks it was made over: import it again (no zip to share)"), 0;
    }
    a->zip_bases = provenance_track_bases(a->kit_info.stem, track, TRACK_PIECE_SEGMENTS_MAX, a->zip_base);
    return 1;
}

/* what the ask does off the window's thread: a whole track's or an import's build, then the table */
static void ask_work(void *arg)
{
    App *a = (App *)arg;
    char why[APP_MSG] = "";
    a->zip_built = a->zip_masks_written = 0;
    a->zip_why[0] = '\0';
    app_job_slow();
    a->zip_ok = 0;
    if (a->kind == APP_KIND_KIT) {
        if (!(a->zip_built = app_kit_make(a->dir, &a->zip_masks_written, why, sizeof why))) {
            snprintf(a->zip_why, sizeof a->zip_why, "build refused: %s", why);
            return;
        }
    } else if (a->kind == APP_KIND_IMPORT) {
        char zip[APP_PATH];
        if (!(a->zip_built = aw6_project_build(a->dir, zip, sizeof zip, why, sizeof why))) {
            snprintf(a->zip_why, sizeof a->zip_why, "build refused: %s", why);
            return;
        }
        if (!import_files(a)) return;
    }
    a->zip_ok = make_table(a);
}

/* the job ended: what a build changes in the window, then the dialog's question */
static int ask_done(App *a)
{
    a->zip_tabling = 0;
    if (a->kind == APP_KIND_KIT && a->zip_masks_written > 0) a->tmasks_loaded = 0;   /* the panel reads its folder again */
    const int built = !a->zip_built || (a->kind == APP_KIND_KIT ? app_kit_built(a) : (app_import_built(a), 1));
    if (!built || !a->zip_ok) {
        if (built) snprintf(a->status, sizeof a->status, "%s", a->zip_why);
        app_zip_close(a);
        return 0;
    }
    if (a->zip_compare) return keep_compare(a);
    a->zip_ask = APP_ZIP_ASKING;
    a->zip_notes[0] = '\0';
    offered_version(a);
    snprintf(a->status, sizeof a->status, "zip: %zu files, %d not on the CD%s", a->zip_table.count, a->zip_table.problems,
             a->zip_swapped ? "; card.png is the CD's photo: the zip to share gets the generic card" : "");
    return 1;
}

static int ask_start(App *a)
{
    if (!app_job_start(&a->zip_job, ask_work, a)) {
        snprintf(a->status, sizeof a->status, "zip: it could not be started");
        app_zip_close(a);
        return 0;
    }
    a->zip_ask = APP_ZIP_BUILDING;
    a->zip_tabling = 1;
    snprintf(a->status, sizeof a->status, "preparing the zip...");
    return 1;
}

static int zip_start(App *a, int compare)
{
    app_zip_close(a);
    a->zip_compare = compare;
    if (compare) app_compare_clear(a);
    else a->zip_written[0] = '\0';
    if (a->kind != APP_KIND_KIT && a->kind != APP_KIND_IMPORT) {
        if (!app_build_files(a)) return 0;
        a->zip_ask = APP_ZIP_BUILDING;
        return 1;
    }
    a->zip_base = (ProvenanceBase *)calloc(PROVENANCE_TRACK_BASES_MAX, sizeof *a->zip_base);
    if (a->zip_base == NULL) return snprintf(a->status, sizeof a->status, "zip: out of memory"), 0;
    a->zip_bases = 0;
    if (a->kind == APP_KIND_KIT) {
        /* without the track it was made from, every file would count as its own and the CD's would go in whole: no zip to share. Every stage a track can have gets its base, whatever the card's segments= says */
        char from[MOD_INI_STEM_MAX + 1];
        if (!car_kit_base(a->dir, from, sizeof from)) {
            app_zip_close(a);
            return snprintf(a->status, sizeof a->status, "zip: cannot tell which of the game's tracks this was made from (studio/origin.ini): no zip to share"), 0;
        }
        a->zip_bases = provenance_track_bases(a->kit_info.stem, from, TRACK_PIECE_SEGMENTS_MAX, a->zip_base);
    }
    if (!app_build_ready(a) || (a->kind == APP_KIND_IMPORT && a->aw6_edited && !app_import_save(a))) {   /* the package holds the card as the panel shows it */
        app_zip_close(a);
        return 0;
    }
    return ask_start(a);
}

int app_zip_ask(App *a) { return zip_start(a, 0); }

int app_zip_compare(App *a) { return zip_start(a, 1); }

void app_zip_files_built(App *a)
{
    if (!a->car_build.ok) {
        snprintf(a->status, sizeof a->status, "the car could not be built: %s", a->car_build.why);
        app_zip_close(a);
        return;
    }
    a->zip_base = (ProvenanceBase *)calloc(CAR_PIECE_FILES, sizeof *a->zip_base);
    if (a->zip_base == NULL) {
        snprintf(a->status, sizeof a->status, "zip: out of memory");
        app_zip_close(a);
        return;
    }
    char kept[MOD_INI_STEM_MAX + 1];
    const char *from = base_stem(a, kept, sizeof kept);
    a->zip_bases = from != NULL ? provenance_car_bases(a->car.info.stem, from, a->zip_base) : 0;
    ask_start(a);
}

static void write_work(void *arg)
{
    App *a = (App *)arg;
    a->zip_built = a->zip_masks_written = 0;
    a->zip_ok = write_shared(a, a->zip_why, sizeof a->zip_why);
    if (!a->zip_ok) return;
    /* build/<id>.zip too, what Install and Drive take: a whole track's or an import's is made here, off the window's thread */
    char why[APP_MSG] = "", zip[APP_PATH];
    if (a->kind == APP_KIND_KIT) a->zip_built = app_kit_make(a->dir, &a->zip_masks_written, why, sizeof why);
    else if (a->kind == APP_KIND_IMPORT) a->zip_built = aw6_project_build(a->dir, zip, sizeof zip, why, sizeof why);
    else return;   /* a car's is app_build's, a thread of its own */
    if (!a->zip_built) snprintf(a->zip_why, sizeof a->zip_why, "build refused: %s", why);
}

/* 1 when the table allows it and the card has the version: what is left is the zip itself */
static int write_ready(App *a)
{
    if (a->zip_ask != APP_ZIP_ASKING) {
        snprintf(a->status, sizeof a->status, "zip: ask for it first (Deliver > Zip)");
        return 0;
    }
    for (size_t i = 0; i < a->zip_table.count; ++i)
        if (a->zip_table.row[i].kind == PROVENANCE_MISSING) {
            snprintf(a->status, sizeof a->status, "zip: %s is not on the CD (%d of the files it starts from are missing): no zip", a->zip_table.row[i].cd_path, a->zip_table.problems);
            return 0;
        }
    a->zip_shared[0] = '\0';
    a->zip_why[0] = '\0';
    snprintf(a->zip_job_version, sizeof a->zip_job_version, "%s", a->zip_version);
    snprintf(a->zip_job_notes, sizeof a->zip_job_notes, "%s", a->zip_notes);
    /* what a build takes from the window, before the thread: the light and an import's card as the panel shows them */
    if ((a->kind == APP_KIND_KIT || a->kind == APP_KIND_IMPORT) && (!app_build_ready(a) || (a->kind == APP_KIND_IMPORT && a->aw6_edited && !app_import_save(a)))) return 0;
    return keep_version(a);   /* when not, the table stays up and the status says why */
}

/* the zip is made (or not): the table goes, the library hears of it */
static int write_done(App *a)
{
    const int ok = a->zip_ok;
    a->zip_ask = APP_ZIP_ASKING;   /* app_zip_close waits for a job that is running, and this one has ended */
    app_zip_close(a);
    if (!ok) return snprintf(a->status, sizeof a->status, "zip: %s", a->zip_why), 0;
    snprintf(a->zip_written, sizeof a->zip_written, "%s", a->zip_shared);
    library_packed_save(kit_root(a), a->zip_shared, (long)time(NULL));
    if (a->kind != APP_KIND_KIT && a->kind != APP_KIND_IMPORT) return app_build(a);   /* build/<id>.zip too: what Install and Drive take */
    if (a->zip_masks_written > 0) a->tmasks_loaded = 0;   /* the panel reads its folder again */
    if (!a->zip_built) return snprintf(a->status, sizeof a->status, "%s", a->zip_why), 0;
    if (a->kind == APP_KIND_KIT) return app_kit_built(a);
    app_import_built(a);
    return 1;
}

int app_zip_write(App *a)
{
    if (!write_ready(a)) return 0;
    write_work(a);
    return write_done(a);
}

int app_zip_write_start(App *a)
{
    if (!write_ready(a)) return 0;
    if (!app_job_start(&a->zip_job, write_work, a)) return snprintf(a->status, sizeof a->status, "zip: it could not be started"), 0;
    a->zip_ask = APP_ZIP_WRITING;
    return 1;
}

int app_zip_poll(App *a)
{
    if (a->zip_ask != APP_ZIP_WRITING && !tweak_working(a) && !a->zip_tabling) return 0;
    if (app_job_running(&a->zip_job)) return 1;
    if (tweak_working(a)) return a->zip_ask = APP_ZIP_NONE, 0;
    if (a->zip_tabling) (void)ask_done(a);
    else (void)write_done(a);
    return 0;
}
