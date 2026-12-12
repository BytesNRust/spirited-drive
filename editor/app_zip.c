/* Deliver > Zip of a kit car (Studio M4): build/piece is made first, then each file is set against the CD car the kit started from (provenance.h) and the table is
 * shown; the zips are written only from there: build/<id>-<version>.zip to share (format2.h) and build/<id>.zip for Install and Drive,
 * and none while the CD lacks one of those files. The CD's hashes are kept in <kit>/studio/cd_hashes.ini. */
#include "app.h"
#include "library.h"

#include "format2.h"

#include "formats/car_piece.h"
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
    snprintf(out, cap, "%s-%s.zip", a->car.info.id[0] != '\0' ? a->car.info.id : a->car.info.stem, safe);
}

/* the version the dialog offers: the card's, or the first after it with no zip to share yet */
static void offered_version(App *a)
{
    snprintf(a->zip_version, sizeof a->zip_version, "%s", a->edit.now.value[CE_VERSION]);
    for (;;) {
        char name[128], path[2 * APP_PATH], next[MOD_INI_VERSION_MAX + 1];
        shared_name(a, a->zip_version, name, sizeof name);
        snprintf(path, sizeof path, "%s/build/%s", a->car.root, name);
        if (!fsio_exists(path) || !car_edit_version_next(a->zip_version, next, sizeof next)) return;
        snprintf(a->zip_version, sizeof a->zip_version, "%s", next);
    }
}

/* the dialog's version into the card, which the package of Install takes too: 0 with the card as it was and why in the status */
static int keep_version(App *a)
{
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
    if (!format2_zip(&a->zip_files, &a->zip_table, a->export_src.cd, a->zip_version, a->zip_notes, &zip, &size, why, why_cap)) return 0;
    shared_name(a, a->zip_version, a->zip_shared, sizeof a->zip_shared);
    char path[2 * APP_PATH];
    ExchangeError err;
    memset(&err, 0, sizeof err);
    snprintf(path, sizeof path, "%s/build/%s", a->car.root, a->zip_shared);
    int ok = installs(a, zip, size, why, why_cap);
    if (ok && !fsio_write_atomic(path, zip, size, &err)) ok = (snprintf(why, why_cap, "%s", err.message), 0);
    free(zip);
    if (!ok) a->zip_shared[0] = '\0';
    return ok;
}

void app_zip_close(App *a)
{
    a->zip_ask = APP_ZIP_NONE;
    provenance_free(&a->zip_table);
    fileset_free(&a->zip_files);
}

int app_zip_ask(App *a)
{
    app_zip_close(a);
    a->zip_written[0] = '\0';
    if (!app_build_files(a)) return 0;
    a->zip_ask = APP_ZIP_BUILDING;
    return 1;
}

void app_zip_files_built(App *a)
{
    if (!a->car_build.ok) {
        snprintf(a->status, sizeof a->status, "the car could not be built: %s", a->car_build.why);
        app_zip_close(a);
        return;
    }
    char piece[APP_PATH], studio[APP_PATH], cache[APP_PATH], why[APP_MSG];
    ExchangeError err;
    memset(&err, 0, sizeof err);
    snprintf(piece, sizeof piece, "%s/build/piece", a->car.root);
    snprintf(studio, sizeof studio, "%s/studio", a->car.root);
    snprintf(cache, sizeof cache, "%s/studio/cd_hashes.ini", a->car.root);
    mkdir(studio, 0755);   /* there already for most projects */
    ProvenanceBase base[CAR_PIECE_FILES];
    char kept[MOD_INI_STEM_MAX + 1];
    const char *from = base_stem(a, kept, sizeof kept);
    const int bases = from != NULL ? provenance_car_bases(a->car.info.stem, from, base) : 0;
    fileset_init(&a->zip_files);
    if (!fsio_read_tree(piece, &a->zip_files, &err) || !provenance_table(&a->zip_files, base, bases, a->export_src.cd, cache, &a->zip_table, why, sizeof why)) {
        snprintf(a->status, sizeof a->status, "zip: %s", err.message[0] != '\0' ? err.message : why);
        app_zip_close(a);
        return;
    }
    a->zip_ask = APP_ZIP_ASKING;
    a->zip_notes[0] = '\0';
    offered_version(a);
    snprintf(a->status, sizeof a->status, "zip: %zu files, %d not on the CD", a->zip_table.count, a->zip_table.problems);
}

int app_zip_write(App *a)
{
    if (a->zip_ask != APP_ZIP_ASKING) {
        snprintf(a->status, sizeof a->status, "zip: ask for it first (Deliver > Zip)");
        return 0;
    }
    for (size_t i = 0; i < a->zip_table.count; ++i)
        if (a->zip_table.row[i].kind == PROVENANCE_MISSING) {
            snprintf(a->status, sizeof a->status, "zip: %s is not on the CD (%d of the files this car starts from are missing): no zip", a->zip_table.row[i].cd_path, a->zip_table.problems);
            return 0;
        }
    char why[APP_MSG];
    a->zip_shared[0] = '\0';
    if (!keep_version(a)) return 0;   /* the table stays up, the status says why */
    const int ok = write_shared(a, why, sizeof why);
    app_zip_close(a);
    if (!ok) return snprintf(a->status, sizeof a->status, "zip: %s", why), 0;
    snprintf(a->zip_written, sizeof a->zip_written, "%s", a->zip_shared);
    library_packed_save(a->car.root, a->zip_shared, (long)time(NULL));
    return app_build(a);   /* build/<id>.zip too: what Install and Drive take */
}
