/* See car_kit.h. */
#include "studio/car_kit.h"

#include "formats/car_kit.h"
#include "formats/car_kit_paths.h"
#include "formats/car_mask_codec.h"
#include "formats/car_piece.h"
#include "formats/kit_textures.h"
#include "formats/mod_ini.h"
#include "formats/png.h"
#include "formats/shpi_exchange.h"
#include "studio/car_import.h"
#include "studio/fsio.h"
#include "studio/mod_pack.h"

#include <dirent.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef NAME_MAX
#define NAME_MAX 255   /* Windows' limits.h has none */
#endif

/* `dir`/`rel` into `out` */
static void joined(char *out, size_t cap, const char *dir, const char *rel) { snprintf(out, cap, "%s/%s", dir, rel); }

/* 1 when `dir` holds anything */
static int has_files(const char *dir)
{
    DIR *d = opendir(dir);
    if (d == NULL) return 0;
    int any = 0;
    for (struct dirent *e; !any && (e = readdir(d)) != NULL;) any = strcmp(e->d_name, ".") != 0 && strcmp(e->d_name, "..") != 0;
    closedir(d);
    return any;
}

/* the file `rel` of `root` (any case) added to `set` as `name`; 1 also when there is none and it may be missing */
static int add_file(const char *root, const char *rel, FileSet *set, const char *name, int needed, ExchangeError *err)
{
    char path[PATH_MAX];
    if (!fsio_find_ci(root, rel, path, sizeof path)) {
        if (needed) exchange_fail(err, "%s has no %s", root, rel);
        return !needed;
    }
    size_t size = 0;
    uint8_t *data = fsio_read_file(path, &size, err);
    if (data == NULL) return 0;
    if (!fileset_add_owned(set, name, data, size)) { free(data); exchange_fail(err, "cannot add %s", name); return 0; }
    return 1;
}

/* the files below `root`/`rel` (none when it is missing) into `set` under `prefix` */
static int add_tree(const char *root, const char *rel, FileSet *set, const char *prefix, ExchangeError *err)
{
    char dir[PATH_MAX];
    if (!fsio_find_ci(root, rel, dir, sizeof dir)) return 1;
    FileSet tree;
    fileset_init(&tree);
    int ok = fsio_read_tree(dir, &tree, err) && fileset_move_prefixed(set, &tree, prefix);
    if (!ok && err->message[0] == '\0') exchange_fail(err, "%s: two files of one name", dir);
    fileset_free(&tree);
    return ok;
}

/* ---- car kit */

/* the car's three files from the piece (the PDN and PBS may be missing): their bytes, owned by `files` */
static int car_files(const char *piece, const char *stem, FileSet *files, ExchangeError *err)
{
    char paths[CAR_PIECE_FILES][CAR_PIECE_PATH];
    car_piece_paths(stem, paths);
    return add_file(piece, paths[0], files, "cfm", 1, err) && add_file(piece, paths[1], files, "pdn", 0, err) &&
           add_file(piece, paths[2], files, "pbs", 0, err);
}

static const char *const LEVEL[CAR_KIT_LEVELS] = { "near", "far" };
static const char *const MASK_SUFFIX[CAR_KIT_LEVELS] = { "", "_lo" };
static const char BLENDER_PREFIX[] = "mesh.blender.";   /* what a CarKitFlat's mesh set calls the Blender files: mesh.blender.obj, .mtl, .<label>.png */

/* `data` with each "mesh.blender." made `to` (the OBJ's mtllib line, the MTL's map_Kd names), in a new buffer; NULL if out of memory */
static uint8_t *rename_in(const uint8_t *data, size_t size, const char *to, size_t *out_size)
{
    const size_t from_len = sizeof BLENDER_PREFIX - 1, to_len = strlen(to);
    uint8_t *out = malloc(size * (to_len > from_len ? to_len : from_len) / from_len + 1), *w = out;
    if (out == NULL) return NULL;
    for (size_t i = 0; i < size;) {
        if (size - i >= from_len && memcmp(data + i, BLENDER_PREFIX, from_len) == 0) memcpy(w, to, to_len), w += to_len, i += from_len;
        else *w++ = data[i++];
    }
    *out_size = (size_t)(w - out);
    return out;
}

/* one level's mesh files into the kit: the Blender set as art-source/mesh/<near|far>.obj and .mtl, its see-through copies as
 * art-generated/mesh-preview/<near|far>.<label>.png (named for the level); the tables
 * into art-generated/model/<near|far>/mesh, with the game's mesh.obj (the build reads it); mesh.mtl, which it does not, is left out */
static int mesh_into(const FileSet *mesh, int level, FileSet *out)
{
    char name[PATH_MAX], to[32], shown[PATH_MAX];
    snprintf(to, sizeof to, "%s.", LEVEL[level]);
    /* the MTL names its see-through copies from where it is */
    snprintf(shown, sizeof shown, "%s/%s/%s", car_kit_path(CAR_KIT_SRC_MESH_TO_KIT), car_kit_path(CAR_KIT_GEN_PREVIEW), to);
    const size_t prefix_len = sizeof BLENDER_PREFIX - 1;
    int ok = 1;
    for (size_t i = 0; ok && i < mesh->count; ++i) {
        const SetFile *f = &mesh->file[i];
        const size_t n = strlen(f->name);
        if (strncmp(f->name, BLENDER_PREFIX, prefix_len) == 0) {
            const int mtl = n > 4 && strcmp(f->name + n - 4, ".mtl") == 0, text = mtl || (n > 4 && strcmp(f->name + n - 4, ".obj") == 0);
            snprintf(name, sizeof name, "%s/%s%s", car_kit_path(text ? CAR_KIT_SRC_MESH : CAR_KIT_GEN_PREVIEW), to, f->name + prefix_len);
            size_t size = f->size;
            uint8_t *data = text ? rename_in(f->data, f->size, mtl ? shown : to, &size) : NULL;
            ok = text ? data != NULL && fileset_add_owned(out, name, data, size) : fileset_add(out, name, f->data, f->size);
            if (text && !ok) free(data);
        } else if ((n > 4 && strcmp(f->name + n - 4, ".tsv") == 0) || strcmp(f->name, "mesh.obj") == 0) {   /* the build reads the tables and the game's own mesh.obj */
            snprintf(name, sizeof name, "%s/%s", car_kit_path(level == CAR_KIT_NEAR ? CAR_KIT_NEAR_MESH : CAR_KIT_FAR_MESH), f->name);
            ok = fileset_add(out, name, f->data, f->size);
        }
    }
    return ok;
}

/* the kit's flat model and specs files of `flat`, each under its folder of the path table */
static int flat_into(CarKitFlat *flat, FileSet *out)
{
    static const CarKitPath BANK[CAR_KIT_LEVELS] = { CAR_KIT_NEAR_BANK, CAR_KIT_FAR_BANK };
    char prefix[PATH_MAX];
    int ok = 1;
    for (int l = 0; ok && l < CAR_KIT_LEVELS; ++l) {
        ok = mesh_into(&flat->mesh[l], l, out);
        snprintf(prefix, sizeof prefix, "%s/", car_kit_path(BANK[l]));
        ok = ok && fileset_move_prefixed(out, &flat->bank[l], prefix);
    }
    for (size_t i = 0; ok && i < flat->specs.count; ++i) ok = fileset_add(out, car_kit_path(CAR_KIT_SPECS), flat->specs.file[i].data, flat->specs.file[i].size);
    for (size_t i = 0; ok && i < flat->pdn.count; ++i) ok = fileset_add(out, car_kit_path(CAR_KIT_PDN), flat->pdn.file[i].data, flat->pdn.file[i].size);
    return ok;
}

/* the piece's card, masks (their stem level dropped), photos and skins into the kit's places */
static int piece_extras(const char *piece, const ModInfo *info, FileSet *out, ExchangeError *err)
{
    char rel[PATH_MAX], prefix[PATH_MAX];
    int ok = add_file(piece, "mod.ini", out, car_kit_path(CAR_KIT_MOD_INI), 1, err) && add_file(piece, "card.png", out, car_kit_path(CAR_KIT_CARD), 0, err);
    snprintf(rel, sizeof rel, "car_masks/%s", info->stem), snprintf(prefix, sizeof prefix, "%s/", car_kit_path(CAR_KIT_GEN_CAR_MASKS));
    ok = ok && add_tree(piece, rel, out, prefix, err);
    snprintf(rel, sizeof rel, "dash_masks/%s", info->stem), snprintf(prefix, sizeof prefix, "%s/", car_kit_path(CAR_KIT_GEN_DASH_MASKS));
    ok = ok && add_tree(piece, rel, out, prefix, err);
    snprintf(prefix, sizeof prefix, "%s/", car_kit_path(CAR_KIT_GEN_DASH_WIDE));
    ok = ok && add_tree(piece, "dash_wide", out, prefix, err);
    char dash[CAR_PIECE_DASH_FILES][CAR_PIECE_PATH];   /* its own cockpit, as piece_files puts it back */
    car_piece_dash_paths(info->stem, dash);
    for (int i = 0; ok && i < CAR_PIECE_DASH_FILES; ++i) ok = add_file(piece, dash[i], out, dash[i], 0, err);
    for (int i = 0; ok && i <= info->photo_count; ++i) {   /* photos=, then photo_small= */
        const char *name = i < info->photo_count ? info->photo[i] : info->photo_small;
        snprintf(rel, sizeof rel, "%s/%s", car_kit_path(CAR_KIT_PHOTOS), name);
        if (name[0] != '\0' && fileset_find(out, rel) == NULL) ok = add_file(piece, name, out, rel, 0, err);
    }
    ok = ok && add_file(piece, CAR_PIECE_ENGINE_WAV, out, CAR_PIECE_ENGINE_WAV, 0, err) &&   /* port (piece 2): its own engine, at the kit's top */
         add_file(piece, CAR_PIECE_ENGINE_OFF_WAV, out, CAR_PIECE_ENGINE_OFF_WAV, 0, err) &&
         add_file(piece, CAR_PIECE_SHIFT_WAV, out, CAR_PIECE_SHIFT_WAV, 0, err);   /* and its gear click */
    snprintf(prefix, sizeof prefix, "%s/", car_kit_path(CAR_KIT_SKINS));
    ok = ok && add_tree(piece, "skins", out, prefix, err);
    const char *readme = car_kit_readme();
    return ok && fileset_add(out, car_kit_path(CAR_KIT_README), (const uint8_t *)readme, strlen(readme));
}

/* art-source/textures: a PSD a texture of both banks, with the piece's colour masks painted in its "mask" layer */
static int textures_into(const char *piece, const ModInfo *info, const CarKitFlat *flat, FileSet *out, ExchangeError *err)
{
    char rel[PATH_MAX], prefix[PATH_MAX];
    FileSet masks;
    fileset_init(&masks);
    snprintf(rel, sizeof rel, "car_masks/%s", info->stem);
    int ok = add_tree(piece, rel, &masks, "", err);
    for (int l = 0; ok && l < CAR_KIT_LEVELS; ++l) {
        uint8_t pal[768];
        FileSet textures;
        fileset_init(&textures);
        snprintf(prefix, sizeof prefix, "%s/%s/", car_kit_path(CAR_KIT_SRC_TEXTURES), LEVEL[l]);
        ok = shpi_flat_palette(&flat->bank[l], pal, err) && kit_textures_make(&textures, &flat->bank[l], pal, &masks, MASK_SUFFIX[l], err) &&
             fileset_move_prefixed(out, &textures, prefix);
        fileset_free(&textures);
    }
    fileset_free(&masks);
    return ok;
}

static int make_kit(const char *piece, const char *kit, ExchangeError *err)
{
    ModInfo info;
    if (!car_piece_card(piece, &info, err)) return 0;
    FileSet bin, out;
    fileset_init(&bin), fileset_init(&out);
    CarKitFlat flat;
    car_kit_flat_init(&flat);
    int ok = car_files(piece, info.stem, &bin, err);
    if (ok) {
        const SetFile *c = fileset_find(&bin, "cfm"), *s = fileset_find(&bin, "pbs"), *d = fileset_find(&bin, "pdn");
        ok = car_kit_write(c->data, c->size, s ? s->data : NULL, s ? s->size : 0, d ? d->data : NULL, d ? d->size : 0, &flat, err);
    }
    ok = ok && textures_into(piece, &info, &flat, &out, err);   /* before flat_into takes the banks away */
    if (ok && !flat_into(&flat, &out)) exchange_fail(err, "cannot lay the model out"), ok = 0;
    ok = ok && piece_extras(piece, &info, &out, err) && fsio_write_tree(kit, &out, 0, err);
    if (ok) printf("kit %s: %zu files; build it with tnfs-studio car build %s\n", kit, out.count, kit);
    car_kit_flat_free(&flat);
    fileset_free(&bin), fileset_free(&out);
    return ok;
}

static int save_origin(const char *kit, const char *origin, const char *base, ExchangeError *err)
{
    char path[PATH_MAX], text[64];
    joined(path, sizeof path, kit, "studio/origin.ini");
    const int n = snprintf(text, sizeof text, "origin=%s\nbase=%s\n", origin, base);
    return fsio_write_file(path, (const uint8_t *)text, (size_t)n, 1, err);
}

int car_kit_save_base(const char *kit, const char *base, ExchangeError *err) { return save_origin(kit, "clone", base, err); }

int car_kit_save_retouch(const char *kit, const char *base, ExchangeError *err) { return save_origin(kit, "retouch", base, err); }

int car_kit_base(const char *kit, char *base, size_t cap)
{
    char path[PATH_MAX], line[64];
    joined(path, sizeof path, kit, "studio/origin.ini");
    FILE *f = fopen(path, "r");
    if (f == NULL) return 0;
    int found = 0;
    while (!found && fgets(line, sizeof line, f) != NULL) {
        if (strncmp(line, "base=", 5) != 0) continue;
        const char *value = line + 5;
        const size_t n = strcspn(value, "\r\n");
        found = n > 0 && n <= MOD_INI_STEM_MAX && n < cap && strspn(value, "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789") == n;   /* a stem, so it names no path */
        if (found) memcpy(base, value, n), base[n] = '\0';
    }
    fclose(f);
    return found;
}

void car_kit_lock(const char *kit)
{
    static const char NOTE[] = "Studio makes everything here from art-source/: it is read-only and written again on every save and build.\n"
                               "Do not edit these files. Paint the PSDs in art-source/ instead (textures/, masks/dash.psd, dash_wide/).\n";
    char dir[PATH_MAX], note[PATH_MAX];
    joined(dir, sizeof dir, kit, "art-generated");
    if (!fsio_exists(dir)) return;
    joined(note, sizeof note, dir, "README.txt");
    ExchangeError none = { { 0 } };
    if (!fsio_exists(note)) (void)fsio_write_file(note, (const uint8_t *)NOTE, sizeof NOTE - 1, 0, &none);
    fsio_lock_tree(dir);
}

int car_kit_from_piece(const char *piece, const char *kit, ExchangeError *err)
{
    if (!make_kit(piece, kit, err)) return 0;
    car_kit_lock(kit);
    return 1;
}

int car_kit_skin_new(const char *kit, const char *name, ExchangeError *err)
{
    if (!car_piece_skin_name_ok(name, strlen(name))) { exchange_fail(err, "'%s' is not a skin's name: 1 to %d of a-z, 0-9 and '-'", name, CAR_PIECE_SKIN_NAME_MAX); return 0; }
    char skins[PATH_MAX], rel[PATH_MAX], dir[PATH_MAX];
    joined(skins, sizeof skins, kit, car_kit_path(CAR_KIT_SKINS));
    joined(dir, sizeof dir, skins, name);
    if (fsio_exists(dir)) { exchange_fail(err, "there is a skin '%s' already", name); return 0; }
    char names[CAR_PIECE_SKINS_MAX][CAR_PIECE_SKIN_NAME_MAX + 1];
    if (car_kit_skins(kit, names, CAR_PIECE_SKINS_MAX) >= CAR_PIECE_SKINS_MAX) { exchange_fail(err, "a car holds %d skins", CAR_PIECE_SKINS_MAX); return 0; }
    static const CarKitPath BANK[CAR_KIT_LEVELS] = { CAR_KIT_NEAR_BANK, CAR_KIT_FAR_BANK };
    FileSet out;
    fileset_init(&out);
    int ok = 1;
    for (int l = 0; ok && l < CAR_KIT_LEVELS; ++l) {
        FileSet bank;
        fileset_init(&bank);
        joined(rel, sizeof rel, kit, car_kit_path(BANK[l]));
        ok = fsio_read_tree(rel, &bank, err);
        for (size_t i = 0; ok && i < bank.count; ++i) {
            const char *file = bank.file[i].name, *ext = strrchr(file, '.');
            if (strchr(file, '/') != NULL || ext == NULL || strcmp(ext, ".png") != 0) continue;
            const char *tex = file + strspn(file, "0123456789");   /* the bank's NNNN_ order is not part of a texture's name */
            if (*tex == '_') ++tex;
            snprintf(rel, sizeof rel, "%.*s%s.png", (int)(ext - tex), tex, l == 1 ? "_lo" : "");
            ok = fileset_add(&out, rel, bank.file[i].data, bank.file[i].size);
        }
        fileset_free(&bank);
    }
    if (ok && out.count == 0) exchange_fail(err, "%s: the kit has no textures", kit), ok = 0;
    ok = ok && fsio_write_tree(dir, &out, 0, err);
    fileset_free(&out);
    return ok;
}

int car_kit_skins(const char *kit, char (*names)[CAR_PIECE_SKIN_NAME_MAX + 1], int max)
{
    char skins[PATH_MAX];
    joined(skins, sizeof skins, kit, car_kit_path(CAR_KIT_SKINS));
    if (!fsio_exists(skins)) return 0;
    ExchangeError err = { 0 };
    FileSet set;
    fileset_init(&set);
    int n = 0;
    if (fsio_read_tree(skins, &set, &err))
        for (size_t i = 0; i < set.count && n < max; ++i) {
            const char *slash = strchr(set.file[i].name, '/');
            if (slash == NULL || !car_piece_skin_name_ok(set.file[i].name, (size_t)(slash - set.file[i].name))) continue;
            char name[CAR_PIECE_SKIN_NAME_MAX + 1];
            snprintf(name, sizeof name, "%.*s", (int)(slash - set.file[i].name), set.file[i].name);
            int seen = 0;
            for (int k = 0; k < n; ++k) seen |= strcmp(names[k], name) == 0;
            if (!seen) memcpy(names[n++], name, sizeof name);
        }
    fileset_free(&set);
    return n;
}

int car_kit_command(int argc, char **argv, ExchangeError *err)
{
    if (argc >= 2 && strcmp(argv[1], "skin") == 0) {
        if (argc != 4) { exchange_fail(err, "usage: tnfs-studio car skin KIT_DIR NAME"); return 0; }
        if (!car_kit_skin_new(argv[2], argv[3], err)) return 0;
        printf("skin '%s': paint its textures in %s/%s/%s\n", argv[3], argv[2], car_kit_path(CAR_KIT_SKINS), argv[3]);
        return 1;
    }
    if (argc != 4) { exchange_fail(err, "usage: tnfs-studio car kit PIECE_DIR KIT_DIR"); return 0; }
    if (has_files(argv[3])) { exchange_fail(err, "%s has files already: a kit is made into an empty folder", argv[3]); return 0; }
    return car_kit_from_piece(argv[2], argv[3], err);
}

/* ---- the textures' PSDs made into what the build reads (kit_textures.h) */

/* 1 when the two indexed PNGs hold the same indexes */
static int same_pixels(const SetFile *a, const SetFile *b)
{
    PngImage x, y;
    memset(&x, 0, sizeof x), memset(&y, 0, sizeof y);
    const int same = png_read(a->data, a->size, &x) == PNG_OK && png_read(b->data, b->size, &y) == PNG_OK && x.indexed && y.indexed && x.width == y.width &&
                     x.height == y.height && memcmp(x.pixels, y.pixels, (size_t)x.width * x.height) == 0;
    png_free(x.pixels), png_free(y.pixels);
    return same;
}

/* 1 when the two masks say the same of a w x h texture */
static int same_classes(const uint8_t *a, size_t a_len, const uint8_t *b, size_t b_len, int w, int h)
{
    uint8_t *x = malloc((size_t)w * (size_t)h), *y = malloc((size_t)w * (size_t)h);
    const int same = x != NULL && y != NULL && car_mask_parse(a, a_len, w, h, x) && car_mask_parse(b, b_len, w, h, y) && memcmp(x, y, (size_t)w * (size_t)h) == 0;
    free(x), free(y);
    return same;
}

/* the name in car_masks of the texture of the PSD `psd` (NNNN_label.psd) */
static void mask_name(const char *psd, const char *suffix, char *out, size_t cap)
{
    const char *stem = psd, *dot = strchr(psd, '.');
    if (strspn(stem, "0123456789") == 4 && stem[4] == '_') stem += 5;
    snprintf(out, cap, "%.*s%s_mask.png", (int)(dot - stem), stem, suffix);
}

/* art-generated/car_masks: what `masks` holds for the texture of the PSD `psd` is written, and a mask it no longer has removed; a file that says the same
 * already is left as it is */
static int put_mask(const char *kit, const char *psd, const SetFile *png, const FileSet *masks, const char *suffix, ExchangeError *err)
{
    char name[NAME_MAX + 1], path[PATH_MAX];
    mask_name(psd, suffix, name, sizeof name);
    snprintf(path, sizeof path, "%s/%s/%s", kit, car_kit_path(CAR_KIT_GEN_CAR_MASKS), name);
    const SetFile *made = fileset_find(masks, name);
    if (made == NULL) {
        if (fsio_exists(path) && !fsio_remove(path)) { exchange_fail(err, "cannot remove %s", path); return 0; }
        return 1;
    }
    uint32_t w = 0, h = 0;
    size_t size = 0;
    ExchangeError none = { { 0 } };
    uint8_t *old = fsio_exists(path) ? fsio_read_file(path, &size, &none) : NULL;
    const int same = old != NULL && png_size(png->data, png->size, &w, &h) == PNG_OK && same_classes(old, size, made->data, made->size, (int)w, (int)h);
    free(old);
    return same || fsio_write_file(path, made->data, made->size, 1, err);
}

enum { BANK_KEY = 0xff };   /* the car banks' transparent index (mesh_exchange.c) */

/* 1 when the RGBA preview `old` already shows the texture `rgba`: the colour under a transparent pixel is not looked at */
static int shows(const uint8_t *old, size_t old_len, const uint8_t *rgba, uint32_t w, uint32_t h)
{
    PngImage was;
    memset(&was, 0, sizeof was);
    int same = png_read(old, old_len, &was) == PNG_OK && !was.indexed && was.width == w && was.height == h;
    for (size_t i = 0; same && i < (size_t)w * h; ++i)
        same = was.pixels[4 * i + 3] == rgba[4 * i + 3] && (rgba[4 * i + 3] == 0 || memcmp(was.pixels + 4 * i, rgba + 4 * i, 3) == 0);
    png_free(was.pixels);
    return same;
}

/* art-generated/mesh-preview/<level>.<label>.png, Blender's see-through copy of the texture `f` (NNNN_label.png) of a level's bank, made again when it
 * shows something else. A texture with no copy gets none: the MTL does not ask for one */
static int put_preview(const char *kit, int level, const SetFile *f, ExchangeError *err)
{
    const char *label = strspn(f->name, "0123456789") == 4 && f->name[4] == '_' ? f->name + 5 : f->name;
    char path[PATH_MAX];
    snprintf(path, sizeof path, "%s/%s/%s.%s", kit, car_kit_path(CAR_KIT_GEN_PREVIEW), LEVEL[level], label);
    if (!fsio_exists(path)) return 1;
    PngImage t;
    memset(&t, 0, sizeof t);
    if (png_read(f->data, f->size, &t) != PNG_OK || !t.indexed) return png_free(t.pixels), 1;
    const size_t n = (size_t)t.width * t.height;
    uint8_t *rgba = malloc(n * 4);
    if (rgba == NULL) return png_free(t.pixels), exchange_fail(err, "out of memory"), 0;
    for (size_t i = 0; i < n; ++i) {
        memcpy(rgba + 4 * i, t.palette + 3 * t.pixels[i], 3);
        rgba[4 * i + 3] = t.pixels[i] == BANK_KEY ? 0 : 255;
    }
    size_t old_len = 0, len = 0;
    ExchangeError none = { { 0 } };
    uint8_t *old = fsio_read_file(path, &old_len, &none), *png = NULL;
    int ok = 1;
    if (old == NULL || !shows(old, old_len, rgba, t.width, t.height)) {
        ok = png_write_rgba(rgba, t.width, t.height, &png, &len) == PNG_OK && fsio_write_file(path, png, len, 1, err);
        png_free(png);
    }
    free(old), free(rgba), png_free(t.pixels);
    return ok;
}

/* `bank` (the flat bank of one level) with the textures of art-source/textures/<level> over it; with `write`, art-generated gets what changed */
static int convert_level(const char *kit, int level, FileSet *bank, int write, uint32_t *moved, ExchangeError *err)
{
    static const CarKitPath BANK[CAR_KIT_LEVELS] = { CAR_KIT_NEAR_BANK, CAR_KIT_FAR_BANK };
    char dir[PATH_MAX], path[PATH_MAX];
    snprintf(dir, sizeof dir, "%s/%s/%s", kit, car_kit_path(CAR_KIT_SRC_TEXTURES), LEVEL[level]);
    if (!fsio_exists(dir)) return 1;
    FileSet src, was, masks;
    fileset_init(&src), fileset_init(&was), fileset_init(&masks);
    uint8_t pal[768];
    int ok = fsio_read_tree(dir, &src, err) && shpi_flat_palette(bank, pal, err);
    for (size_t i = 0; ok && i < bank->count; ++i) ok = fileset_add(&was, bank->file[i].name, bank->file[i].data, bank->file[i].size);
    if (ok && !kit_textures_convert(bank, pal, &src, MASK_SUFFIX[level], &masks, moved, err)) {
        char why[sizeof err->message];
        memcpy(why, err->message, sizeof why);
        exchange_fail(err, "%s/%s/%s", car_kit_path(CAR_KIT_SRC_TEXTURES), LEVEL[level], why);
        ok = 0;
    }
    for (size_t i = 0; ok && i < bank->count; ++i) {
        SetFile *now = &bank->file[i];
        const SetFile *old = fileset_find(&was, now->name);
        if (old == NULL || (old->size == now->size && memcmp(old->data, now->data, now->size) == 0)) continue;
        if (same_pixels(old, now)) continue;
        snprintf(path, sizeof path, "%s/%s/%s", kit, car_kit_path(BANK[level]), now->name);
        ok = !write || fsio_write_file(path, now->data, now->size, 1, err);
    }
    for (size_t i = 0; write && ok && i < src.count; ++i) {
        const char *name = src.file[i].name, *dot = strchr(name, '.');
        if (dot == NULL || strcmp(dot, ".psd") != 0) continue;
        char png[NAME_MAX + 1];
        snprintf(png, sizeof png, "%.*s.png", (int)(dot - name), name);
        const SetFile *f = fileset_find(bank, png);
        ok = f == NULL || (put_mask(kit, name, f, &masks, MASK_SUFFIX[level], err) && put_preview(kit, level, f, err));
    }
    fileset_free(&src), fileset_free(&was), fileset_free(&masks);
    return ok;
}

int car_kit_apply_textures(const char *kit, ExchangeError *err)
{
    static const CarKitPath BANK[CAR_KIT_LEVELS] = { CAR_KIT_NEAR_BANK, CAR_KIT_FAR_BANK };
    char dir[PATH_MAX];
    int ok = 1;
    for (int l = 0; ok && l < CAR_KIT_LEVELS; ++l) {
        FileSet bank;
        fileset_init(&bank);
        joined(dir, sizeof dir, kit, car_kit_path(BANK[l]));
        ok = fsio_read_tree(dir, &bank, err) && convert_level(kit, l, &bank, 1, NULL, err);
        fileset_free(&bank);
    }
    if (ok) car_kit_lock(kit);
    return ok;
}

/* 1 when the two PNGs show the same: size and colours */
static int same_picture(const uint8_t *a, size_t a_len, const uint8_t *b, size_t b_len)
{
    PngImage x, y;
    memset(&x, 0, sizeof x), memset(&y, 0, sizeof y);
    int same = png_read(a, a_len, &x) == PNG_OK && png_read(b, b_len, &y) == PNG_OK && x.indexed == y.indexed && x.width == y.width && x.height == y.height;
    const size_t n = same ? (size_t)x.width * x.height : 0;
    if (same && !x.indexed) same = memcmp(x.pixels, y.pixels, n * 4) == 0;
    for (size_t i = 0; same && x.indexed && i < n; ++i) same = memcmp(x.palette + 3 * x.pixels[i], y.palette + 3 * y.pixels[i], 3) == 0;
    png_free(x.pixels), png_free(y.pixels);
    return same;
}

/* the file `rel` of the kit, malloc'd; NULL when it is not there or does not read */
static uint8_t *kit_data(const char *kit, const char *rel, size_t *len)
{
    char path[PATH_MAX];
    joined(path, sizeof path, kit, rel);
    ExchangeError none = { { 0 } };
    return fsio_exists(path) ? fsio_read_file(path, len, &none) : NULL;
}

/* 1 when the texture of the PSD `psd` of one level is in `made` as it is in `kit`: its bank picture and its mask */
static int same_texture(const char *kit, const char *made, int level, const char *psd)
{
    static const CarKitPath BANK[CAR_KIT_LEVELS] = { CAR_KIT_NEAR_BANK, CAR_KIT_FAR_BANK };
    char rel[2][PATH_MAX], name[NAME_MAX + 1];
    mask_name(psd, MASK_SUFFIX[level], name, sizeof name);
    snprintf(rel[0], sizeof rel[0], "%s/%.*s.png", car_kit_path(BANK[level]), (int)(strrchr(psd, '.') - psd), psd);
    snprintf(rel[1], sizeof rel[1], "%s/%s", car_kit_path(CAR_KIT_GEN_CAR_MASKS), name);
    int same = 1;
    for (int k = 0; same && k < 2; ++k) {
        size_t a_len = 0, b_len = 0;
        uint8_t *a = kit_data(kit, rel[k], &a_len), *b = kit_data(made, rel[k], &b_len);
        if (k == 1 && a == NULL && b == NULL) same = 1;   /* no mask either way */
        else if (a == NULL || b == NULL) same = 0;
        else if (k == 0) same = same_picture(a, a_len, b, b_len);
        else same = a_len == b_len && memcmp(a, b, a_len) == 0;
        free(a), free(b);
    }
    return same;
}

/* the PSD `name` of one level as it was, written into `made` beside the new one: NAME.before-<action>.psd, numbered when the kit has that one already */
static int keep_copy(const FileSet *mine, const char *dir, const SetFile *f, const char *action, ExchangeError *err)
{
    const int stem = (int)(strlen(f->name) - strlen(".psd"));
    char name[NAME_MAX + 1], to[PATH_MAX];
    snprintf(name, sizeof name, "%.*s.before-%s.psd", stem, f->name, action);
    for (int n = 2; fileset_find(mine, name) != NULL; ++n) snprintf(name, sizeof name, "%.*s.before-%s-%d.psd", stem, f->name, action, n);
    joined(to, sizeof to, dir, name);
    return fsio_write_file(to, f->data, f->size, 1, err);
}

int car_kit_keep_psds(const char *kit, const char *made, const char *action, ExchangeError *err)
{
    int ok = 1;
    for (int l = 0; ok && l < CAR_KIT_LEVELS; ++l) {
        char was[PATH_MAX], now[PATH_MAX], rel[PATH_MAX], to[PATH_MAX];
        snprintf(rel, sizeof rel, "%s/%s", car_kit_path(CAR_KIT_SRC_TEXTURES), LEVEL[l]);
        joined(was, sizeof was, kit, rel), joined(now, sizeof now, made, rel);
        if (!fsio_exists(was)) continue;
        FileSet mine;
        fileset_init(&mine);
        ok = fsio_read_tree(was, &mine, err);
        for (size_t i = 0; ok && i < mine.count; ++i) {
            const SetFile *f = &mine.file[i];
            const char *dot = strchr(f->name, '.');
            joined(to, sizeof to, now, f->name);
            if (dot == NULL || strcmp(dot, ".psd") != 0) {   /* no source of a texture: an earlier copy, or a file of the person's */
                if (!fsio_exists(to)) ok = fsio_write_file(to, f->data, f->size, 1, err);
            } else if (same_texture(kit, made, l, f->name)) {
                ok = fsio_write_file(to, f->data, f->size, 1, err);
            } else {
                size_t len = 0;
                uint8_t *fresh = fsio_exists(to) ? fsio_read_file(to, &len, err) : NULL;
                if (fresh == NULL || len != f->size || memcmp(fresh, f->data, len) != 0) ok = keep_copy(&mine, now, f, action, err);
                free(fresh);
            }
        }
        fileset_free(&mine);
    }
    return ok;
}

int car_kit_remake_textures(const char *kit, ExchangeError *err)
{
    static const CarKitPath BANK[CAR_KIT_LEVELS] = { CAR_KIT_NEAR_BANK, CAR_KIT_FAR_BANK };
    char dir[PATH_MAX];
    FileSet masks;
    fileset_init(&masks);
    joined(dir, sizeof dir, kit, car_kit_path(CAR_KIT_GEN_CAR_MASKS));
    int ok = !fsio_exists(dir) || fsio_read_tree(dir, &masks, err);
    for (int l = 0; ok && l < CAR_KIT_LEVELS; ++l) {
        uint8_t pal[768];
        FileSet bank, textures;
        fileset_init(&bank), fileset_init(&textures);
        joined(dir, sizeof dir, kit, car_kit_path(BANK[l]));
        ok = fsio_read_tree(dir, &bank, err) && shpi_flat_palette(&bank, pal, err) && kit_textures_make(&textures, &bank, pal, &masks, MASK_SUFFIX[l], err);
        snprintf(dir, sizeof dir, "%s/%s/%s", kit, car_kit_path(CAR_KIT_SRC_TEXTURES), LEVEL[l]);
        ok = ok && fsio_write_tree(dir, &textures, 1, err);
        fileset_free(&bank), fileset_free(&textures);
    }
    fileset_free(&masks);
    return ok;
}

/* ---- car build */

/* the kit's sources as car_kit_build reads them */
static int read_flat(const char *kit, CarKitFlat *flat, int write, uint32_t *moved, ExchangeError *err)
{
    static const CarKitPath MESH[CAR_KIT_LEVELS] = { CAR_KIT_NEAR_MESH, CAR_KIT_FAR_MESH }, BANK[CAR_KIT_LEVELS] = { CAR_KIT_NEAR_BANK, CAR_KIT_FAR_BANK },
                            OBJ[CAR_KIT_LEVELS] = { CAR_KIT_SRC_NEAR_OBJ, CAR_KIT_SRC_FAR_OBJ };
    char dir[PATH_MAX];
    for (int l = 0; l < CAR_KIT_LEVELS; ++l) {
        joined(dir, sizeof dir, kit, car_kit_path(MESH[l]));
        if (!fsio_read_tree(dir, &flat->mesh[l], err)) return 0;   /* the tables */
        if (!add_file(kit, car_kit_path(OBJ[l]), &flat->mesh[l], car_kit_path(CAR_KIT_MESH_OBJ), 1, err)) return 0;
        joined(dir, sizeof dir, kit, car_kit_path(BANK[l]));
        if (!fsio_read_tree(dir, &flat->bank[l], err) || !convert_level(kit, l, &flat->bank[l], write, moved, err)) return 0;
    }
    return add_file(kit, car_kit_path(CAR_KIT_SPECS), &flat->specs, "specs.tsv", 0, err) && add_file(kit, car_kit_path(CAR_KIT_PDN), &flat->pdn, "pdn.tsv", 0, err);
}

/* the piece as the game installs it: the card, the car's files, its own cockpit, the masks under the stem, the photos at the root, the skins as they are */
static int piece_files(const char *kit, const ModInfo *info, const CarKitBuilt *built, FileSet *out, ExchangeError *err)
{
    char paths[CAR_PIECE_FILES][CAR_PIECE_PATH], prefix[PATH_MAX];
    car_piece_paths(info->stem, paths);
    int ok = add_file(kit, car_kit_path(CAR_KIT_MOD_INI), out, "mod.ini", 1, err) && add_file(kit, car_kit_path(CAR_KIT_CARD), out, "card.png", 0, err) &&
             fileset_add(out, paths[0], built->cfm, built->cfm_len) && (built->pdn == NULL || fileset_add(out, paths[1], built->pdn, built->pdn_len)) &&
             (built->pbs == NULL || fileset_add(out, paths[2], built->pbs, built->pbs_len));
    snprintf(prefix, sizeof prefix, "car_masks/%s/", info->stem);
    ok = ok && add_tree(kit, car_kit_path(CAR_KIT_GEN_CAR_MASKS), out, prefix, err);
    snprintf(prefix, sizeof prefix, "dash_masks/%s/", info->stem);
    ok = ok && add_tree(kit, car_kit_path(CAR_KIT_GEN_DASH_MASKS), out, prefix, err);
    ok = ok && add_tree(kit, car_kit_path(CAR_KIT_GEN_DASH_WIDE), out, "dash_wide/", err);
    /* the car's own cockpit, when the kit has one (`od1 dash`): mod pack refuses half of it */
    char dash[CAR_PIECE_DASH_FILES][CAR_PIECE_PATH];
    car_piece_dash_paths(info->stem, dash);
    for (int i = 0; i < CAR_PIECE_DASH_FILES; ++i) ok = ok && add_file(kit, dash[i], out, dash[i], 0, err);
    ok = ok && add_file(kit, CAR_PIECE_ENGINE_WAV, out, CAR_PIECE_ENGINE_WAV, 0, err) &&
         add_file(kit, CAR_PIECE_ENGINE_OFF_WAV, out, CAR_PIECE_ENGINE_OFF_WAV, 0, err) &&
         add_file(kit, CAR_PIECE_SHIFT_WAV, out, CAR_PIECE_SHIFT_WAV, 0, err);
    snprintf(prefix, sizeof prefix, "%s/", car_kit_path(CAR_KIT_SKINS));
    return ok && add_tree(kit, car_kit_path(CAR_KIT_PHOTOS), out, "", err) && add_tree(kit, car_kit_path(CAR_KIT_SKINS), out, prefix, err);
}

/* build/piece/ written again from `files` and zipped as build/<id>.zip (mod pack: validated, the installation's own check); for an original's stem only build/piece/ */
static int write_build(const char *kit, const ModInfo *info, const FileSet *files, int pack_it, int verbose, ExchangeError *err)
{
    const int original = car_piece_stem_is_original(info->stem);   /* an exported original: its car file for the Preview, and no package (nothing to validate or install) */
    char dir[PATH_MAX], zip[PATH_MAX];
    joined(dir, sizeof dir, kit, car_kit_path(CAR_KIT_BUILD_PIECE));
    snprintf(zip, sizeof zip, "%s/%s/%s.zip", kit, car_kit_path(CAR_KIT_BUILD), info->id[0] != '\0' ? info->id : info->stem);
    if (fsio_exists(dir) && !fsio_remove_tree(dir)) { exchange_fail(err, "cannot empty %s", dir); return 0; }
    if (!fsio_write_tree(dir, files, 0, err)) return 0;
    if (original) {
        if (verbose) printf("built %s: the car's files only, an original car has no package\n", dir);
        return 1;
    }
    if (!pack_it) return 1;
    char *pack[] = { "mod", "pack", dir, zip, "--force" };
    if (!mod_command(5, pack, err)) return 0;
    if (verbose) printf("built %s and %s\n", dir, zip);
    return 1;
}

static int build_dir(const char *kit, int pack_it, int verbose, uint32_t *moved, ExchangeError *err)
{
    char obj[PATH_MAX], old[PATH_MAX], bank[PATH_MAX];
    joined(obj, sizeof obj, kit, car_kit_path(CAR_KIT_SRC_NEAR_OBJ));
    snprintf(old, sizeof old, "%s/model/near/mesh/%s", kit, car_kit_path(CAR_KIT_MESH_OBJ));   /* where the first layout kept it */
    if (!fsio_exists(obj) && fsio_exists(old)) {
        exchange_fail(err, "%s: old layout (model/near/mesh/): not built. Make a new kit with tnfs-studio car kit; its OBJs are in %s/", kit, car_kit_path(CAR_KIT_SRC_MESH));
        return 0;
    }
    if (!fsio_exists(obj)) { exchange_fail(err, "%s is not a car kit: it has no %s (tnfs-studio car kit makes one)", kit, car_kit_path(CAR_KIT_SRC_NEAR_OBJ)); return 0; }
    joined(bank, sizeof bank, kit, "model/near/bank");   /* the textures at the kit's top: the layout before art-source/textures */
    if (fsio_exists(bank)) { exchange_fail(err, "%s: old layout (model/near/bank): not built. Bring it over with tnfs-studio car migrate %s", kit, kit); return 0; }
    uint32_t nearest = 0;
    if (moved != NULL) *moved = 0;
    ModInfo info;
    if (!car_piece_card(kit, &info, err)) return 0;
    CarKitFlat flat;
    car_kit_flat_init(&flat);
    CarKitBuilt built;
    memset(&built, 0, sizeof built);
    FileSet files;
    fileset_init(&files);
    int ok = read_flat(kit, &flat, 1, &nearest, err) && car_kit_build(&flat, &built, err) && piece_files(kit, &info, &built, &files, err) && write_build(kit, &info, &files, pack_it, verbose, err);
    car_kit_lock(kit);
    if (ok && verbose && nearest > 0) printf("%u pixels of the textures moved to the nearest palette colour\n", nearest);
    if (ok && moved != NULL) *moved = nearest;
    fileset_free(&files);
    car_kit_built_free(&built);
    car_kit_flat_free(&flat);
    return ok;
}

int car_kit_build_dir(const char *kit, int verbose, uint32_t *moved, ExchangeError *err)
{
    return build_dir(kit, 1, verbose, moved, err);
}

int car_kit_build_files(const char *kit, ExchangeError *err)
{
    return build_dir(kit, 0, 0, NULL, err);
}

int car_build_command(int argc, char **argv, ExchangeError *err)
{
    if (argc != 3) { exchange_fail(err, "usage: tnfs-studio car build KIT_DIR"); return 0; }
    return car_kit_build_dir(argv[2], 1, NULL, err);
}

int car_kit_cfm_of_dir(const char *kit, uint8_t **cfm, size_t *cfm_len, ExchangeError *err)
{
    CarKitFlat flat;
    car_kit_flat_init(&flat);
    CarKitBuilt built;
    memset(&built, 0, sizeof built);
    int ok = read_flat(kit, &flat, 0, NULL, err) && car_kit_build(&flat, &built, err);   /* nothing written */
    if (ok) {
        *cfm = built.cfm, *cfm_len = built.cfm_len;
        built.cfm = NULL;
    }
    car_kit_built_free(&built);
    car_kit_flat_free(&flat);
    return ok;
}
