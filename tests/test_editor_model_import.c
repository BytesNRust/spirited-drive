/* Import a model (editor/car_model_import.c): a model of another shape replaces a car kit's, the kit still builds and validates, Undo puts the kit's files back, and a
 * refusal changes nothing; Add texture and Resize through the same way. argv[1] is the game's files (original/), argv[2] the port's data/, argv[3] tests/car_import/ (box.obj, the box car); without the CFM of
 * the Viper the block that needs it is skipped. */
#include "car_model_import.h"
#include "car_new_kit.h"
#include "formats/cfm_build.h"
#include "formats/chunk.h"
#include "formats/mesh.h"
#include "formats/mesh_build.h"
#include "formats/png.h"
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
    snprintf(dir, sizeof dir, "%s/art-generated/model/near/bank", kit);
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

/* the near texture PSD of `name`, as a path inside the kit */
static int psd_rel(const char *name, char *out, size_t cap)
{
    char dir[1200], tail[32];
    snprintf(dir, sizeof dir, "%s/art-source/textures/near", kit);
    snprintf(tail, sizeof tail, "_%s.psd", name);
    DIR *d = opendir(dir);
    if (d == NULL) return 0;
    int found = 0;
    for (struct dirent *e; !found && (e = readdir(d)) != NULL;) {
        const size_t n = strlen(e->d_name), t = strlen(tail);
        if (n > t && strcmp(e->d_name + n - t, tail) == 0) found = snprintf(out, cap, "art-source/textures/near/%s", e->d_name) > 0;
    }
    closedir(d);
    return found;
}

/* a byte after the PSD's picture: stands for a person's work a fresh PSD would not have */
static int mark_psd(const char *rel)
{
    char path[1200];
    snprintf(path, sizeof path, "%s/%s", kit, rel);
    FILE *f = fopen(path, "ab");
    return f != NULL && fputc('x', f) == 'x' && fclose(f) == 0;
}

/* the copy Studio keeps of a PSD it is about to replace: NAME.before-<action>.psd beside it */
static const char *before(const char *psd, const char *action, char *out, size_t cap)
{
    snprintf(out, cap, "%.*s.before-%s.psd", (int)(strlen(psd) - 4), psd, action);
    return out;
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
    char psd[300], old[400];
    CHECK(psd_rel("rsid", psd, sizeof psd) && mark_psd(psd));
    Saved painted = saved(psd);
    CHECK(car_model_texture(kit, &twice, why, sizeof why));
    CHECK(same(painted, before(psd, "texture", old, sizeof old)));   // the person's PSD is kept beside the new one
    free(painted.data);
    CHECK(strcmp(bank_size("rsid"), "452x150") == 0);
    CHECK(same(masks, "art-generated/car_masks/rsid_mask.png"));
    CHECK(builds() && !same(cfm, "build/piece/SIMDATA/CARFAMS/BOXCAR.CFM"));
    CHECK(car_model_import_undo(kit, why, sizeof why));
    CHECK(strcmp(bank_size("rsid"), "226x75") == 0 && builds() && same(cfm, "build/piece/SIMDATA/CARFAMS/BOXCAR.CFM"));
    free(masks.data), free(cfm.data);
}

/* the lowest and highest y of the tyre quads in the built piece's near mesh; 0 without them */
static int tyre_height(int32_t *low, int32_t *high)
{
    size_t len = 0, clen[CFM_CHILDREN];
    unsigned char *cfm = kit_file("build/piece/SIMDATA/CARFAMS/BOXCAR.CFM", &len);
    const uint8_t *child[CFM_CHILDREN];
    ExchangeError err = { { 0 } };
    Chunk c;
    Mesh m;
    MeshDesc d;
    const int ok = cfm != NULL && cfm_describe(cfm, len, child, clen, &err) && chunk_open(&c, child[0], clen[0]) == CHUNK_OK &&
                   mesh_open(&m, &c) == MESH_OK && mesh_describe(&m, &d, &err);
    *low = INT32_MAX, *high = INT32_MIN;
    for (uint32_t i = 0; ok && i < d.polygon_count; i++) {
        const MeshDescPolygon *q = &d.polygons[i];
        if (strncmp(d.textures[q->texture].label, "frntires", 8) != 0 && strncmp(d.textures[q->texture].label, "rertires", 8) != 0) continue;
        for (int k = 0; k < (q->flags & 7); k++) {
            const int32_t y = d.vertices[q->vertex[k]].y;
            *low = y < *low ? y : *low, *high = y > *high ? y : *high;
        }
    }
    if (ok) mesh_desc_free(&d);
    free(cfm);
    return ok && *high > *low;
}

/* the bytes of the near bank's PNG of `name` */
static Saved bank_saved(const char *name)
{
    char path[1500];
    Saved s = { NULL, 0 };
    if (bank_png(name, path, sizeof path)) s = saved(path + strlen(kit) + 1);
    return s;
}

static int bank_same(Saved was, const char *name)
{
    Saved now = bank_saved(name);
    const int eq = was.data != NULL && now.data != NULL && was.len == now.len && memcmp(was.data, now.data, now.len) == 0;
    free(now.data);
    return eq;
}

/* Wheels: the four tyre frames from one picture, and the wheels' size, on a car that is in the projects already */
static void wheels(void)
{
    char why[300] = "", png[900];
    static uint8_t rgba[64 * 64 * 4];
    for (int y = 0; y < 64; y++)
        for (int x = 0; x < 64; x++) {
            uint8_t *t = rgba + 4 * (y * 64 + x);
            const int r2 = (x - 32) * (x - 32) + (y - 32) * (y - 32);
            t[0] = (uint8_t)(r2 < 400 && x > 30 && x < 35 ? 250 : 30), t[1] = t[2] = t[0], t[3] = (uint8_t)(r2 < 1024 ? 255 : 0);
        }
    uint8_t *bytes = NULL;
    size_t bytes_len = 0;
    snprintf(png, sizeof png, "%s/wheel.png", root);
    CHECK(png_write_rgba(rgba, 64, 64, &bytes, &bytes_len) == PNG_OK);
    FILE *f = fopen(png, "wb");
    CHECK(f != NULL && fwrite(bytes, 1, bytes_len, f) == bytes_len);
    if (f != NULL) fclose(f);
    png_free(bytes);

    CHECK(builds());
    Saved one = bank_saved("tyr1"), two = bank_saved("tyr2"), four = bank_saved("tyr4");
    Saved obj = saved("art-source/mesh/near.obj"), cfm = saved("build/piece/SIMDATA/CARFAMS/BOXCAR.CFM");
    int32_t low = 0, high = 0, now_low = 0, now_high = 0;
    CHECK(one.data != NULL && two.data != NULL && four.data != NULL && obj.data != NULL && tyre_height(&low, &high));

    char kept[300], remade[300];
    CHECK(psd_rel("rsid", kept, sizeof kept) && psd_rel("tyr1", remade, sizeof remade) && mark_psd(kept) && mark_psd(remade));
    Saved mine = saved(kept), tyre_psd = saved(remade);

    CHECK(car_model_wheels(kit, png, 0, why, sizeof why));
    if (why[0] != '\0') fprintf(stderr, "why: %s\n", why);
    CHECK(!bank_same(one, "tyr1") && !bank_same(two, "tyr2") && !bank_same(four, "tyr4"));
    CHECK(same(mine, kept));             // a texture the change did not touch keeps its PSD, layers and all
    CHECK(!same(tyre_psd, remade));      // a texture it did change has a new one
    char old[400];
    CHECK(same(tyre_psd, before(remade, "wheels", old, sizeof old)));
    free(mine.data), free(tyre_psd.data);
    CHECK(builds() && !same(cfm, "build/piece/SIMDATA/CARFAMS/BOXCAR.CFM"));
    CHECK(tyre_height(&now_low, &now_high) && now_low == low && now_high == high);   // the size was not asked
    CHECK(car_model_import_undo(kit, why, sizeof why));
    CHECK(bank_same(one, "tyr1") && builds() && same(cfm, "build/piece/SIMDATA/CARFAMS/BOXCAR.CFM"));

    CHECK(car_model_wheels(kit, "", 130, why, sizeof why));   // the size alone
    if (why[0] != '\0') fprintf(stderr, "why: %s\n", why);
    CHECK(bank_same(one, "tyr1") && !same(obj, "art-source/mesh/near.obj"));
    CHECK(builds() && tyre_height(&now_low, &now_high) && now_low == low);   // still on the ground
    CHECK(abs((now_high - now_low) - (high - low) * 13 / 10) <= 2);
    CHECK(car_model_import_undo(kit, why, sizeof why));
    CHECK(same(obj, "art-source/mesh/near.obj"));

    CHECK(!car_model_wheels(kit, png, 400, why, sizeof why) && strstr(why, "size") != NULL);
    CHECK(!car_model_wheels(kit, "/no/such/wheel.png", 0, why, sizeof why) && strstr(why, "wheel.png") != NULL);
    CHECK(!car_model_wheels(kit, NULL, 100, why, sizeof why) && why[0] != '\0');   // nothing asked
    CHECK(bank_same(one, "tyr1") && same(obj, "art-source/mesh/near.obj"));
    free(one.data), free(two.data), free(four.data), free(obj.data), free(cfm.data);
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
    char psd[300], old[400];
    CHECK(psd_rel("rsid", psd, sizeof psd) && mark_psd(psd));
    Saved painted = saved(psd);
    CHECK(car_model_import(kit, cd, &box, why, sizeof why));
    if (why[0] != '\0') fprintf(stderr, "why: %s\n", why);
    CHECK(same(painted, before(psd, "model", old, sizeof old)));   // the painted PSD of the old model is kept
    free(painted.data);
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

    // a swap that fails and cannot be put back: the copy of the kit's files stays and the refusal says where (art-source read-only: its textures/ cannot be replaced)
    char sources[900];
    snprintf(sources, sizeof sources, "%s/art-source", kit);
    CHECK(chmod(sources, 0500) == 0);
    if (access(sources, W_OK) != 0) {   // not as root, who writes there anyway
        CHECK(!car_model_import(kit, cd, &box, why, sizeof why) && strstr(why, "build/import-undo-new") != NULL);
        CHECK(in_kit("build/import-undo-new/art-generated/model/near/bank/entries.tsv"));
        CHECK(car_model_import_can_undo(kit));   // the Undo of the import before it is as it was
    }
    CHECK(chmod(sources, 0755) == 0);
    textures();
    wheels();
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
