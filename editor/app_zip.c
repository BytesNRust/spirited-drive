/* Deliver > Zip of a kit car (Studio M4): build/piece is made first, then each file is set against the CD car the kit started from (provenance.h) and the table is
 * shown; the zip is written only from there, and not while the CD lacks one of those files. The CD's hashes are kept in <kit>/studio/cd_hashes.ini. */
#include "app.h"

#include "formats/car_piece.h"
#include "formats/slots.h"
#include "studio/car_kit.h"
#include "studio/car_new.h"
#include "studio/fsio.h"

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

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

void app_zip_close(App *a)
{
    a->zip_ask = APP_ZIP_NONE;
    provenance_free(&a->zip_table);
    fileset_free(&a->zip_files);
}

int app_zip_ask(App *a)
{
    app_zip_close(a);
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
    app_zip_close(a);
    return app_build(a);
}
