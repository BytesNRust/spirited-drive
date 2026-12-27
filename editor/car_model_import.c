/* See car_model_import.h. */
#include "car_model_import.h"

#include "formats/car_kit_paths.h"
#include "formats/exchange.h"
#include "studio/car_import.h"
#include "studio/car_kit.h"
#include "studio/car_resize.h"
#include "studio/car_texture.h"
#include "studio/car_wheel.h"
#include "studio/fsio.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define UNDO_DIR "build/import-undo"   /* what the last import replaced, as it was; build/ is disposable */
#define NEW_DIR "build/import-new"     /* the imported car as a kit, until its model is moved in */
#define STAGE_DIR "build/import-undo-new"   /* what this import replaces, until it took: then it is UNDO_DIR */

static void joined(char *out, size_t cap, const char *dir, const char *rel) { snprintf(out, cap, "%s/%s", dir, rel); }

static int remove_at(const char *path, ExchangeError *err)
{
    if (!fsio_exists(path) || fsio_remove_tree(path)) return 1;
    exchange_fail(err, "cannot remove %s", path);
    return 0;
}

/* `to`'s folder `rel` made a copy of `from`'s (gone when `from` has none) */
static int put_folder(const char *from, const char *to, const char *rel, ExchangeError *err)
{
    char src[PATH_MAX], dst[PATH_MAX];
    joined(src, sizeof src, from, rel), joined(dst, sizeof dst, to, rel);
    if (!remove_at(dst, err)) return 0;
    if (!fsio_exists(src)) return 1;
    FileSet set;
    fileset_init(&set);
    const int ok = fsio_read_tree(src, &set, err) && fsio_write_tree(dst, &set, 1, err);
    fileset_free(&set);
    return ok;
}

/* the Blender files of one level: near.obj, near.mtl, near.<label>.png (far the same) */
static int is_model_file(const char *name) { return strncmp(name, "near.", 5) == 0 || strncmp(name, "far.", 4) == 0; }

/* the model's Blender files of `from`/art-source/mesh into `to`'s, in the place of its own: the user's other files there stay */
static int put_blender(const char *from, const char *to, ExchangeError *err)
{
    char src[PATH_MAX], dst[PATH_MAX], path[PATH_MAX];
    joined(src, sizeof src, from, car_kit_path(CAR_KIT_SRC_MESH)), joined(dst, sizeof dst, to, car_kit_path(CAR_KIT_SRC_MESH));
    FileSet old, set, put;
    fileset_init(&old), fileset_init(&set), fileset_init(&put);
    int ok = (!fsio_exists(dst) || fsio_read_tree(dst, &old, err)) && (!fsio_exists(src) || fsio_read_tree(src, &set, err));
    for (size_t i = 0; ok && i < old.count; ++i) {
        if (!is_model_file(old.file[i].name)) continue;
        joined(path, sizeof path, dst, old.file[i].name);
        ok = fsio_remove(path);
        if (!ok) exchange_fail(err, "cannot remove %s", path);
    }
    for (size_t i = 0; ok && i < set.count; ++i)
        if (is_model_file(set.file[i].name)) ok = fileset_add(&put, set.file[i].name, set.file[i].data, set.file[i].size);
    ok = ok && fsio_write_tree(dst, &put, 1, err);
    fileset_free(&old), fileset_free(&set), fileset_free(&put);
    return ok;
}

/* `from`'s specs/pdn.tsv into `to`, when it has one */
static int put_pdn(const char *from, const char *to, ExchangeError *err)
{
    char src[PATH_MAX], dst[PATH_MAX];
    joined(src, sizeof src, from, car_kit_path(CAR_KIT_PDN)), joined(dst, sizeof dst, to, car_kit_path(CAR_KIT_PDN));
    if (!fsio_exists(src)) return 1;
    FileSet one;
    fileset_init(&one);
    size_t size = 0;
    uint8_t *data = fsio_read_file(src, &size, err);
    int ok = data != NULL && fileset_add(&one, car_kit_path(CAR_KIT_PDN), data, size) && fsio_write_tree(to, &one, 1, err);
    free(data);
    fileset_free(&one);
    return ok;
}

/* everything an import replaces, from `from` into `to`; with no `with_pdn` the body's size stays */
static int put_model(const char *from, const char *to, int with_pdn, ExchangeError *err)
{
    return put_folder(from, to, car_kit_path(CAR_KIT_SRC_TEXTURES), err) && put_folder(from, to, car_kit_path(CAR_KIT_GEN_MODEL), err) &&
           put_folder(from, to, car_kit_path(CAR_KIT_GEN_PREVIEW), err) &&
           put_folder(from, to, car_kit_path(CAR_KIT_GEN_CAR_MASKS), err) && put_blender(from, to, err) && (!with_pdn || put_pdn(from, to, err));
}

/* the marker that tells the check the masks went with the old textures (in the tables' folder, so Undo takes it back) */
static int mark_imported(const char *made, ExchangeError *err)
{
    char path[PATH_MAX];
    joined(path, sizeof path, made, car_kit_path(CAR_KIT_GEN_IMPORTED));
    static const char text[] = "imported\n";
    return fsio_write_file(path, (const uint8_t *)text, sizeof text - 1, 1, err);
}

/* car import's work on the built piece */
static int import_piece(const char *piece, const char *kit, const char *cd, const CarModelImport *in, ExchangeError *err)
{
    char base[32], p[PATH_MAX], obj[PATH_MAX], data[PATH_MAX], low[PATH_MAX], textures[PATH_MAX];
    snprintf(p, sizeof p, "%s", piece), snprintf(obj, sizeof obj, "%s", in->obj), snprintf(data, sizeof data, "%s", cd);
    snprintf(low, sizeof low, "%s", in->low != NULL ? in->low : ""), snprintf(textures, sizeof textures, "%s", in->textures != NULL ? in->textures : "");
    char *argv[16] = { "car", "import", p, "--obj", obj, "--data", data, "--force" };
    int argc = 8;
    if (car_kit_base(kit, base, sizeof base)) argv[argc++] = "--donor", argv[argc++] = base;
    if (low[0] != '\0') argv[argc++] = "--low", argv[argc++] = low;
    if (textures[0] != '\0') argv[argc++] = "--textures", argv[argc++] = textures;
    if (in->keep_size) argv[argc++] = "--keep-pdn";
    return car_import_command(argc, argv, err);
}

/* the car made in `made` moved into the kit. The files it replaces are copied aside first and become the Undo only once it took: a failure keeps the Undo before it,
 * and one that cannot be put back keeps the copy too and says where */
static int swap_in(const char *kit, const char *made, int with_pdn, ExchangeError *err)
{
    char stage[PATH_MAX], undo[PATH_MAX];
    joined(stage, sizeof stage, kit, STAGE_DIR), joined(undo, sizeof undo, kit, UNDO_DIR);
    ExchangeError left = { { 0 } };
    if (!(remove_at(stage, err) && put_model(kit, stage, with_pdn, err))) {
        remove_at(stage, &left);
        return 0;
    }
    if (!put_model(made, kit, with_pdn, err)) {
        if (put_model(stage, kit, 1, &left)) remove_at(stage, &left);
        else {
            const ExchangeError why = *err;
            exchange_fail(err, "%.110s; the kit's files as they were are in its %s folder", why.message, STAGE_DIR);
        }
        return 0;
    }
    if (!remove_at(undo, err)) return 0;
    if (rename(stage, undo) == 0) return 1;
    exchange_fail(err, "cannot keep the Undo; the kit's files as they were are in its %s folder", STAGE_DIR);
    return 0;
}

/* car texture add / car resize on the built piece */
static int texture_piece(const char *piece, const CarTextureChange *c, ExchangeError *err)
{
    char p[PATH_MAX], name[32], png[PATH_MAX], size[32];
    snprintf(p, sizeof p, "%s", piece), snprintf(name, sizeof name, "%s", c->name);
    snprintf(png, sizeof png, "%s", c->png != NULL ? c->png : ""), snprintf(size, sizeof size, "%s", c->size != NULL ? c->size : "");
    char *argv[12] = { "car", c->resize ? "resize" : "texture" };
    int argc = 2;
    if (!c->resize) argv[argc++] = "add";
    argv[argc++] = p, argv[argc++] = name;
    if (c->far_model) argv[argc++] = "--low";
    if (!c->resize) argv[argc++] = png;
    else {
        if (size[0] != '\0') argv[argc++] = size;
        if (png[0] != '\0') argv[argc++] = "--image", argv[argc++] = png;
    }
    return c->resize ? car_resize_command(argc, argv, err) : car_texture_command(argc, argv, err);
}

int car_model_import(const char *kit, const char *cd, const CarModelImport *in, char *why, size_t why_cap)
{
    char piece[PATH_MAX], made[PATH_MAX];
    joined(piece, sizeof piece, kit, car_kit_path(CAR_KIT_BUILD_PIECE)), joined(made, sizeof made, kit, NEW_DIR);
    ExchangeError err = { { 0 } };
    const int ok = car_kit_build_files(kit, &err) && import_piece(piece, kit, cd, in, &err) && remove_at(made, &err) && car_kit_from_piece(piece, made, &err) &&
                   mark_imported(made, &err) && car_kit_keep_psds(kit, made, "model", &err) && swap_in(kit, made, !in->keep_size, &err);
    if (ok) car_kit_lock(kit);
    ExchangeError left = { { 0 } };
    remove_at(made, &left);
    snprintf(why, why_cap, "%s", ok ? "" : err.message);
    return ok;
}

int car_model_import_can_undo(const char *kit)
{
    char undo[PATH_MAX];
    joined(undo, sizeof undo, kit, UNDO_DIR);
    return fsio_exists(undo);
}

int car_model_import_undo(const char *kit, char *why, size_t why_cap)
{
    char undo[PATH_MAX];
    joined(undo, sizeof undo, kit, UNDO_DIR);
    ExchangeError err = { { 0 } };
    if (!fsio_exists(undo)) {
        snprintf(why, why_cap, "there is no import to take back");
        return 0;
    }
    const int ok = put_model(undo, kit, 1, &err) && remove_at(undo, &err);
    if (ok) car_kit_lock(kit);
    snprintf(why, why_cap, "%s", ok ? "" : err.message);
    return ok;
}

/* car wheel on the built piece */
static int wheel_piece(const char *piece, const char *picture, int percent, ExchangeError *err)
{
    char p[PATH_MAX], png[PATH_MAX], size[16];
    snprintf(p, sizeof p, "%s", piece), snprintf(png, sizeof png, "%s", picture), snprintf(size, sizeof size, "%d", percent);
    char *argv[8] = { "car", "wheel", p };
    int argc = 3;
    if (png[0] != '\0') argv[argc++] = png;
    argv[argc++] = "--size", argv[argc++] = size;
    return car_wheel_command(argc, argv, err);
}

/* a change to the built piece, `change`, made the kit's: the banks, tables and Blender files from it replace the kit's. The car masks
 * stay; masks not painted again since an import stay said */
typedef int (*PieceChange)(const char *piece, const void *arg, ExchangeError *err);

static int change_kit(const char *kit, const char *action, PieceChange change, const void *arg, char *why, size_t why_cap)
{
    char piece[PATH_MAX], made[PATH_MAX], marker[PATH_MAX];
    joined(piece, sizeof piece, kit, car_kit_path(CAR_KIT_BUILD_PIECE)), joined(made, sizeof made, kit, NEW_DIR), joined(marker, sizeof marker, kit, car_kit_path(CAR_KIT_GEN_IMPORTED));
    ExchangeError err = { { 0 } };
    const int ok = car_kit_build_files(kit, &err) && change(piece, arg, &err) && remove_at(made, &err) && car_kit_from_piece(piece, made, &err) &&
                   (!fsio_exists(marker) || mark_imported(made, &err)) && car_kit_keep_psds(kit, made, action, &err) && swap_in(kit, made, 0, &err);
    if (ok) car_kit_lock(kit);
    ExchangeError left = { { 0 } };
    remove_at(made, &left);
    snprintf(why, why_cap, "%s", ok ? "" : err.message);
    return ok;
}

static int texture_change(const char *piece, const void *arg, ExchangeError *err) { return texture_piece(piece, arg, err); }

int car_model_texture(const char *kit, const CarTextureChange *c, char *why, size_t why_cap) { return change_kit(kit, "texture", texture_change, c, why, why_cap); }

typedef struct {
    const char *picture;
    int percent;
} WheelChange;

static int wheel_change(const char *piece, const void *arg, ExchangeError *err)
{
    const WheelChange *w = arg;
    return wheel_piece(piece, w->picture, w->percent, err);
}

int car_model_wheels(const char *kit, const char *picture, int percent, char *why, size_t why_cap)
{
    const WheelChange w = { picture != NULL ? picture : "", percent != 0 ? percent : 100 };
    return change_kit(kit, "wheels", wheel_change, &w, why, why_cap);
}
