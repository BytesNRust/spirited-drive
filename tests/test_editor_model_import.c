/* Import a model (editor/car_model_import.c): a model of another shape replaces a car kit's, the kit still builds and validates, Undo puts the kit's files back, and a
 * refusal changes nothing; Add texture and Resize through the same way. argv[1] is the game's files (original/), argv[2] the port's data/, argv[3] tests/car_import/ (box.obj, the box car); without the CFM of
 * the Viper the block that needs it is skipped. */
#include "car_model_import.h"
#include "car_new_kit.h"
#include "formats/exchange.h"
#include "studio/car_kit.h"
#include "studio/car_kit_check.h"
#include "test.h"

#include <dirent.h>
#include <ftw.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static char root[400], kit[900];

static int rm_entry(const char *path, const struct stat *st, int flag, struct FTW *ftw)
{
    (void)st, (void)flag, (void)ftw;
    return remove(path);
}

/* the bytes of `rel` in the kit (malloc'd), NULL when it is not there */
static unsigned char *kit_file(const char *rel, size_t *len)
{
    char path[1200];
    snprintf(path, sizeof path, "%s/%s", kit, rel);
    FILE *f = fopen(path, "rb");
    if (f == NULL) return NULL;
    unsigned char *out = malloc(1u << 22);
    *len = out != NULL ? fread(out, 1, 1u << 22, f) : 0;
    fclose(f);
    return out;
}

static int in_kit(const char *rel)
{
    char path[1200];
    struct stat st;
    snprintf(path, sizeof path, "%s/%s", kit, rel);
    return lstat(path, &st) == 0;
}

typedef struct {
    unsigned char *data;
    size_t len;
} Saved;

static Saved saved(const char *rel)
{
    Saved s = { NULL, 0 };
    s.data = kit_file(rel, &s.len);
    return s;
}

static int same(Saved was, const char *rel)
{
    Saved now = saved(rel);
    const int eq = was.data != NULL && now.data != NULL && was.len == now.len && memcmp(was.data, now.data, now.len) == 0;
    free(now.data);
    return eq;
}

/* the kit builds as the Build button builds it (mod pack validates the piece) */
static int builds(void)
{
    ExchangeError err = { { 0 } };
    const int ok = car_kit_build_dir(kit, 0, NULL, &err);
    if (!ok) fprintf(stderr, "build: %s\n", err.message);
    return ok;
}

/* 1 when the kit's check (the Problems panel) says the textures are to be painted again */
static int says_paint_again(void)
{
    CarCheckList list = { 0 };
    int said = 0;
    CHECK(car_kit_check(kit, &list));
    for (size_t i = 0; i < list.count; ++i) said = said || strstr(list.item[i].text, "paint them again") != NULL;
    car_check_free(&list);
    return said;
}

/* the near bank's PNG of the texture `name` (NNNN_name.png): its path in `out`, 0 when it is not there */
static int bank_png(const char *name, char *out, size_t cap)
{
    char dir[1200], tail[32];
    snprintf(dir, sizeof dir, "%s/model/near/bank", kit);
    snprintf(tail, sizeof tail, "_%s.png", name);
    DIR *d = opendir(dir);
    if (d == NULL) return 0;
    int found = 0;
    for (struct dirent *e; !found && (e = readdir(d)) != NULL;) {
        const size_t n = strlen(e->d_name), t = strlen(tail);
        if (n > t && strcmp(e->d_name + n - t, tail) == 0) found = snprintf(out, cap, "%s/%s", dir, e->d_name) > 0;
    }
    closedir(d);
    return found;
}

/* "WxH" of that PNG, "" when it is not there */
static const char *bank_size(const char *name)
{
    static char text[32];
    char path[1500];
    unsigned char h[24];
    text[0] = '\0';
    FILE *f = bank_png(name, path, sizeof path) ? fopen(path, "rb") : NULL;
    if (f == NULL) return text;
    if (fread(h, 1, sizeof h, f) == sizeof h) snprintf(text, sizeof text, "%ux%u", h[18] << 8 | h[19], h[22] << 8 | h[23]);
    fclose(f);
    return text;
}

/* 1 when the Blender material file names the texture `name` */
static int mtl_names(const char *name)
{
    size_t len = 0;
    unsigned char *mtl = kit_file("art-source/mesh/near.mtl", &len);
    int found = 0;
    for (size_t i = 0, n = strlen(name); mtl != NULL && !found && i + n <= len; ++i) found = memcmp(mtl + i, name, n) == 0;
    free(mtl);
    return found;
}

/* Add texture and Resize on the kit Import a model left: the same files change, the same Undo takes them back */
static void textures(void)
{
    char why[300] = "", png[1500];
    CHECK(car_model_import_undo(kit, why, sizeof why));   // the Viper's own model again
    CHECK(builds());
    CHECK(bank_png("frnt", png, sizeof png));
    CHECK(strcmp(bank_size("rsid"), "226x75") == 0);
    Saved masks = saved("art-generated/car_masks/rsid_mask.png"), cfm = saved("build/piece/SIMDATA/CARFAMS/BOXCAR.CFM");
    CHECK(masks.data != NULL && cfm.data != NULL);

    const CarTextureChange add = { 0, "badg", png, NULL, 0 };
    CHECK(car_model_texture(kit, &add, why, sizeof why));
    if (why[0] != '\0') fprintf(stderr, "why: %s\n", why);
    CHECK(bank_size("badg")[0] != '\0' && mtl_names("_badg"));
    CHECK(same(masks, "art-generated/car_masks/rsid_mask.png") && !says_paint_again());
    CHECK(builds() && !same(cfm, "build/piece/SIMDATA/CARFAMS/BOXCAR.CFM"));
    CHECK(!car_model_texture(kit, &add, why, sizeof why) && strstr(why, "badg") != NULL);   // a name the bank has
    CHECK(bank_size("badg")[0] != '\0');
    CHECK(car_model_import_undo(kit, why, sizeof why));
    CHECK(bank_size("badg")[0] == '\0' && !mtl_names("_badg"));
    CHECK(builds() && same(cfm, "build/piece/SIMDATA/CARFAMS/BOXCAR.CFM"));

    const CarTextureChange bad = { 1, "rsid", NULL, "9999999x1", 0 };
    CHECK(!car_model_texture(kit, &bad, why, sizeof why) && strstr(why, "size") != NULL);
    CHECK(strcmp(bank_size("rsid"), "226x75") == 0 && !car_model_import_can_undo(kit));
    const CarTextureChange twice = { 1, "rsid", NULL, "452x150", 0 };
    CHECK(car_model_texture(kit, &twice, why, sizeof why));
    CHECK(strcmp(bank_size("rsid"), "452x150") == 0);
    CHECK(same(masks, "art-generated/car_masks/rsid_mask.png"));
    CHECK(builds() && !same(cfm, "build/piece/SIMDATA/CARFAMS/BOXCAR.CFM"));
    CHECK(car_model_import_undo(kit, why, sizeof why));
    CHECK(strcmp(bank_size("rsid"), "226x75") == 0 && builds() && same(cfm, "build/piece/SIMDATA/CARFAMS/BOXCAR.CFM"));
    free(masks.data), free(cfm.data);
}

static void imports(const char *cd, const char *port, const char *fixture)
{
    char cars[800], why[300] = "", obj[900], probe[900];
    snprintf(probe, sizeof probe, "%s/SIMDATA/CARFAMS/DVIPER.CFM", cd);
    if (access(probe, R_OK) != 0) {
        printf("skip: no DVIPER.CFM in %s\n", cd);
        return;
    }
    snprintf(cars, sizeof cars, "%s/cars", root);
    mkdir(cars, 0755);
    CHECK(car_new_kit(cd, port, cars, "viper", "Box", "box-car", kit, sizeof kit, why, sizeof why));
    CHECK(builds());
    CHECK(in_kit("art-generated/car_masks"));
    CHECK(!says_paint_again());
    Saved near_obj = saved("art-source/mesh/near.obj"), pdn = saved("specs/pdn.tsv"), cfm = saved("build/piece/SIMDATA/CARFAMS/BOXCAR.CFM");
    CHECK(near_obj.data != NULL && pdn.data != NULL && cfm.data != NULL);
    char blend[1200];
    snprintf(blend, sizeof blend, "%s/art-source/mesh/mine.blend", kit);
    FILE *f = fopen(blend, "w");
    CHECK(f != NULL);
    if (f != NULL) fclose(f);

    CHECK(!car_model_import_can_undo(kit));
    const CarModelImport missing = { "/no/such/car.obj", NULL, NULL, 0 };
    CHECK(!car_model_import(kit, cd, &missing, why, sizeof why) && strstr(why, "car.obj") != NULL);
    CHECK(same(near_obj, "art-source/mesh/near.obj") && same(pdn, "specs/pdn.tsv") && in_kit("art-generated/car_masks"));
    CHECK(!car_model_import_can_undo(kit));

    snprintf(obj, sizeof obj, "%s/box.obj", fixture);
    const CarModelImport box = { obj, NULL, NULL, 0 };
    CHECK(car_model_import(kit, cd, &box, why, sizeof why));
    if (why[0] != '\0') fprintf(stderr, "why: %s\n", why);
    CHECK(car_model_import_can_undo(kit));
    CHECK(!car_model_import(kit, cd, &missing, why, sizeof why) && car_model_import_can_undo(kit));   // a refusal keeps the Undo of the import before it
    why[0] = '\0';
    CHECK(!same(near_obj, "art-source/mesh/near.obj") && !same(pdn, "specs/pdn.tsv"));
    CHECK(!in_kit("art-generated/car_masks"));   // the masks were for the old textures
    CHECK(says_paint_again());
    CHECK(in_kit("art-source/mesh/mine.blend"));
    CHECK(builds() && !same(cfm, "build/piece/SIMDATA/CARFAMS/BOXCAR.CFM"));

    CHECK(car_model_import_undo(kit, why, sizeof why));
    CHECK(same(near_obj, "art-source/mesh/near.obj") && same(pdn, "specs/pdn.tsv") && in_kit("art-generated/car_masks") && in_kit("art-source/mesh/mine.blend"));
    CHECK(!car_model_import_can_undo(kit));
    CHECK(!says_paint_again());
    CHECK(builds() && same(cfm, "build/piece/SIMDATA/CARFAMS/BOXCAR.CFM"));

    const CarModelImport kept = { obj, NULL, NULL, 1 };   // Keep size: the PDN stays
    CHECK(car_model_import(kit, cd, &kept, why, sizeof why));
    CHECK(same(pdn, "specs/pdn.tsv") && !same(near_obj, "art-source/mesh/near.obj"));

    // a swap that fails and cannot be put back: the copy of the kit's files stays and the refusal says where (the kit's folder read-only: its model/ cannot be replaced)
    CHECK(chmod(kit, 0500) == 0);
    if (access(kit, W_OK) != 0) {   // not as root, who writes there anyway
        CHECK(!car_model_import(kit, cd, &box, why, sizeof why) && strstr(why, "build/import-undo-new") != NULL);
        CHECK(in_kit("build/import-undo-new/model/near/bank/entries.tsv"));
        CHECK(car_model_import_can_undo(kit));   // the Undo of the import before it is as it was
    }
    CHECK(chmod(kit, 0755) == 0);
    textures();
    free(near_obj.data), free(pdn.data), free(cfm.data);
}

int main(int argc, char **argv)
{
    const char *cd = argc > 1 ? argv[1] : "", *port = argc > 2 ? argv[2] : "", *fixture = argc > 3 ? argv[3] : "";
    snprintf(root, sizeof root, "%s/model_import_XXXXXX", getenv("TMPDIR") != NULL ? getenv("TMPDIR") : "/tmp");
    if (mkdtemp(root) == NULL) return perror("mkdtemp"), 1;
    imports(cd, port, fixture);
    nftw(root, rm_entry, 16, FTW_DEPTH | FTW_PHYS);
    return TEST_REPORT();
}
