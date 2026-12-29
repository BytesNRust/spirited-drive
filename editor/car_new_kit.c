/* See car_new_kit.h. */
#include "car_new_kit.h"
#include "studio/gt2.h"
#include "studio/nfs2.h"
#include "studio/nfs3.h"
#include "studio/od1.h"

#include "car_export.h"
#include "card_backdrop.h"
#include "card_central.h"
#include "card_photo.h"
#include "model_scene.h"
#include "studio/car_card.h"
#include "formats/car_kit_paths.h"
#include "formats/car_piece.h"
#include "formats/exchange.h"
#include "formats/mod_ini.h"
#include "formats/od1_cockpit.h"
#include "formats/slots.h"
#include "studio/car_kit.h"
#include "studio/car_new.h"
#include "studio/fsio.h"
#include "tweak.h"

#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

enum { PATH = 1024, STEM_DIGITS = 2, CARD_PHOTO_PERCENT = 80 };

static int refuse(char *why, size_t cap, const char *text, const char *detail)
{
    snprintf(why, cap, "%s%s%s", text, detail[0] != '\0' ? ": " : "", detail);
    return 0;
}

/* 1 when the kit folder `dir` has a card that says stem=`stem` (any case) */
static int kit_has_stem(const char *dir, const char *stem)
{
    char path[PATH], line[160];
    snprintf(path, sizeof path, "%s/mod.ini", dir);
    FILE *f = fopen(path, "r");
    if (f == NULL) return 0;
    int found = 0;
    while (!found && fgets(line, sizeof line, f) != NULL)
        found = strncmp(line, "stem=", 5) == 0 && strncasecmp(line + 5, stem, strlen(stem)) == 0 && (line[5 + strlen(stem)] == '\n' || line[5 + strlen(stem)] == '\r' || line[5 + strlen(stem)] == '\0');
    fclose(f);
    return found;
}

static int stem_taken(const char *cars_dir, const char *stem)
{
    DIR *d = opendir(cars_dir);
    int taken = 0;
    for (struct dirent *e = d != NULL ? readdir(d) : NULL; !taken && e != NULL; e = readdir(d)) {
        char dir[PATH];
        if (e->d_name[0] == '.') continue;
        snprintf(dir, sizeof dir, "%s/%s", cars_dir, e->d_name);
        taken = kit_has_stem(dir, stem);
    }
    if (d != NULL) closedir(d);
    return taken;
}

int car_new_stem(const char *cars_dir, const char *id, char *stem, size_t cap)
{
    char base[MOD_INI_STEM_MAX + 1];
    size_t n = 0;
    for (const char *c = id; *c != '\0' && n < MOD_INI_STEM_MAX; ++c)
        if (isalnum((unsigned char)*c)) base[n++] = (char)toupper((unsigned char)*c);
    base[n] = '\0';
    if (!car_piece_stem_ok(base)) {   // empty, or a car of the game's: an X in front makes it ours
        char with_x[MOD_INI_STEM_MAX + 1];
        snprintf(with_x, sizeof with_x, "X%.*s", MOD_INI_STEM_MAX - 1, base);
        snprintf(base, sizeof base, "%s", with_x);
    }
    if (!car_piece_stem_ok(base)) return 0;
    char cand[MOD_INI_STEM_MAX + 1];
    snprintf(cand, sizeof cand, "%s", base);
    for (int k = 1; stem_taken(cars_dir, cand); ++k) {
        if (k > 99) return 0;
        snprintf(cand, sizeof cand, "%.*s%0*d", MOD_INI_STEM_MAX - STEM_DIGITS, base, STEM_DIGITS, k);
    }
    if (!car_piece_stem_ok(cand) || strlen(cand) >= cap) return 0;
    snprintf(stem, cap, "%s", cand);
    return 1;
}

/* `car new` through the command the tool has: its argument list built here */
static int run_car_new(const char *cd, const char *port, const char *template_word, const char *name, const char *id, const char *stem, const char *out, char *why, size_t cap)
{
    char t[64], i[64], s[16], o[PATH], n[160], d[PATH], p[PATH];
    snprintf(t, sizeof t, "%s", template_word), snprintf(i, sizeof i, "%s", id), snprintf(s, sizeof s, "%s", stem);
    snprintf(o, sizeof o, "%s", out), snprintf(n, sizeof n, "%s", name[0] != '\0' ? name : id), snprintf(d, sizeof d, "%s", cd), snprintf(p, sizeof p, "%s", port);
    char *argv[] = { "car", "new", "--template", t, "--id", i, "--stem", s, "--out", o, "--name", n, "--data", d, "--port-data", p };
    ExchangeError err = { { 0 } };
    if (car_command((int)(sizeof argv / sizeof argv[0]), argv, &err)) return 1;
    return refuse(why, cap, "car new", err.message);
}

/* `key`=`value` in the card at `path` */
static int set_card_key(const char *path, const char *key, const char *value, char *why, size_t cap)
{
    size_t size = 0, len = 0;
    char text[MOD_INI_MAX_SIZE + 1];
    ExchangeError err = { { 0 } };
    uint8_t *now = fsio_read_file(path, &size, &err);
    const int ok = now != NULL && mod_ini_set((const char *)now, size, key, value, text, sizeof text, &len, NULL, why, cap) &&
                   fsio_write_atomic(path, (const uint8_t *)text, len, &err);
    free(now);
    if (!ok && why[0] == '\0') refuse(why, cap, "mod.ini", err.message);
    return ok;
}

/* CAR_PAINTS_NOTE above the card's paints= line */
static int note_paints(const char *path, char *why, size_t cap)
{
    size_t size = 0;
    ExchangeError err = { { 0 } };
    uint8_t *now = fsio_read_file(path, &size, &err);
    char text[MOD_INI_MAX_SIZE + 1];
    int ok = now != NULL;
    if (ok) {
        snprintf(text, sizeof text, "%.*s", (int)size, (const char *)now);
        const char *line = strstr(text, "\npaints=");
        if (line != NULL) {
            char noted[MOD_INI_MAX_SIZE + 1];
            const int n = snprintf(noted, sizeof noted, "%.*s%s%s", (int)(line + 1 - text), text, CAR_PAINTS_NOTE, line + 1);
            ok = n > 0 && (size_t)n < sizeof noted && fsio_write_atomic(path, (const uint8_t *)noted, (size_t)n, &err);
        }
    }
    free(now);
    return ok || refuse(why, cap, "mod.ini", err.message[0] != '\0' ? err.message : "no room for the colours' note");
}

/* the files of `from` (none: nothing to do) over those of `to` */
static int copy_over(const char *from, const char *to, char *why, size_t cap)
{
    if (!fsio_exists(from)) return 1;
    ExchangeError err = { { 0 } };
    FileSet set = { 0 };
    const int ok = fsio_read_tree(from, &set, &err) && fsio_write_tree(to, &set, 1, &err);
    fileset_free(&set);
    return ok || refuse(why, cap, "the retouched files do not copy", err.message);
}

static const ExportCar *donor_of(int model)
{
    const ExportCar *car = NULL;
    for (int i = 0; (car = car_export_car(i)) != NULL; ++i)
        if (car->kind == EXPORT_DRIVABLE && car->model == model) return car;
    return NULL;
}

/* A clone starts as the donor looks in this workspace: its Control Central card, the colours the game lists for it, then what Retouch changed (tweaks/<car>, beside cars/) over the kit's colours, masks and PSDs */
int car_new_donor_paints(const char *cars_dir, int model, char *paints, size_t paints_cap, char *why, size_t cap)
{
    const ExportCar *car = donor_of(model);
    if (car == NULL) return refuse(why, cap, "no such car of the game's", "");
    char id[64], tweak[PATH], from[PATH];
    tweak_id(car->folder, id, sizeof id);
    if (snprintf(tweak, sizeof tweak, "%s/../tweaks/%s", cars_dir, id) >= (int)sizeof tweak) return refuse(why, cap, "the path is too long", cars_dir);
    if (!car_export_paints(model, paints, paints_cap, why, cap)) return 0;
    snprintf(from, sizeof from, "%s/studio/paints.txt", tweak);
    if (fsio_exists(from)) {
        size_t size = 0;
        ExchangeError err = { { 0 } };
        uint8_t *text = fsio_read_file(from, &size, &err);
        if (text == NULL) return refuse(why, cap, "the retouched colours do not read", err.message);
        snprintf(paints, paints_cap, "%.*s", (int)size, (const char *)text);
        paints[strcspn(paints, "\r\n")] = '\0';
        free(text);
    }
    return 1;
}

static int donor_look(const char *kit, const char *cd, const char *cars_dir, int model, char *why, size_t cap)
{
    const ExportCar *car = donor_of(model);
    if (car == NULL) return refuse(why, cap, "no such car of the game's", "");
    char id[64], tweak[PATH], from[PATH], to[PATH], card[PATH], paints[2048];
    tweak_id(car->folder, id, sizeof id);
    if (snprintf(tweak, sizeof tweak, "%s/../tweaks/%s", cars_dir, id) >= (int)sizeof tweak || snprintf(card, sizeof card, "%s/%s", kit, car_kit_path(CAR_KIT_MOD_INI)) >= (int)sizeof card)
        return refuse(why, cap, "the path is too long", cars_dir);
    if (!car_new_donor_paints(cars_dir, model, paints, sizeof paints, why, cap)) return 0;
    uint8_t *png = NULL;
    size_t png_len = 0;
    ExchangeError png_err = { { 0 } };
    char no_card[160];
    snprintf(to, sizeof to, "%s/%s", kit, car_kit_path(CAR_KIT_CARD));
    if (card_central_car_png(cd, car->file, &png, &png_len, no_card, sizeof no_card) && !fsio_write_file(to, png, png_len, 1, &png_err))
        return free(png), refuse(why, cap, "card.png", png_err.message);
    free(png);   /* no card of the CD's: the kit keeps the generic one, which Build says */
    if (paints[0] != '\0' && (!set_card_key(card, "paints", paints, why, cap) || !note_paints(card, why, cap))) return 0;
    const struct { const char *from, *name; CarKitPath to; } copy[] = {
        { "car_masks", car->folder, CAR_KIT_GEN_CAR_MASKS },
        { "dash_masks", car->file, CAR_KIT_GEN_DASH_MASKS },
    };
    int ok = 1;
    for (size_t k = 0; ok && k < sizeof copy / sizeof *copy; ++k) {
        snprintf(from, sizeof from, "%s/%s/%s", tweak, copy[k].from, copy[k].name);
        snprintf(to, sizeof to, "%s/%s", kit, car_kit_path(copy[k].to));
        ok = copy_over(from, to, why, cap);
    }
    /* of the tweak's PSDs only the dash's: its body masks are baked into the textures' below, and Build would undo an edit to the others */
    if (ok && snprintf(from, sizeof from, "%s/studio/psd/dash.psd", tweak) < (int)sizeof from && fsio_exists(from)) {
        snprintf(to, sizeof to, "%s/%s/dash.psd", kit, car_kit_path(CAR_KIT_SRC_MASKS));
        size_t len = 0;
        ExchangeError psd_err = { { 0 } };
        uint8_t *data = fsio_read_file(from, &len, &psd_err);
        ok = data != NULL && fsio_write_file(to, data, len, 1, &psd_err);
        free(data);
        if (!ok) return refuse(why, cap, "dash.psd", psd_err.message);
    }
    ExchangeError err = { { 0 } };   /* the tweak's masks painted into the textures' PSDs: Build makes the masks from those */
    if (ok && !car_kit_remake_textures(kit, &err)) return refuse(why, cap, "the retouched masks do not go into the textures", err.message);
    return ok;
}

/* A disc with no showroom photo of a car leaves New car's empty box as its card: the card is drawn from the piece's own model. A model that cannot be drawn keeps the box. */
static void card_from_model(const char *piece)
{
    char card[PATH], dir[PATH], cfm[PATH] = "", why[256];
    if (snprintf(card, sizeof card, "%s/card.png", piece) >= (int)sizeof card || !car_card_is_generic(card) ||
        snprintf(dir, sizeof dir, "%s/SIMDATA/CARFAMS", piece) >= (int)sizeof dir)
        return;
    DIR *d = opendir(dir);
    if (d == NULL) return;
    for (const struct dirent *e; (e = readdir(d)) != NULL;) {
        const char *dot = strrchr(e->d_name, '.');
        if (dot != NULL && strcmp(dot, ".CFM") == 0 && snprintf(cfm, sizeof cfm, "%s/%s", dir, e->d_name) >= (int)sizeof cfm) cfm[0] = '\0';
    }
    closedir(d);
    ModelScene *scene = cfm[0] != '\0' ? model_scene_open(cfm, why, sizeof why) : NULL;
    uint8_t *backdrop = scene != NULL ? malloc((size_t)CARD_PHOTO_W * CARD_PHOTO_H * 4) : NULL;
    const CardBackdrop plain = card_backdrop_default();
    if (backdrop != NULL && card_backdrop_fill(&plain, CARD_PHOTO_W, CARD_PHOTO_H, backdrop, why, sizeof why)) {
        Orbit o;
        orbit_init(&o, model_scene_radius(scene));
        model_scene_frame(scene, &o, CARD_PHOTO_W, CARD_PHOTO_H, CARD_PHOTO_PERCENT);
        (void)card_photo_write(scene, &o, NULL, backdrop, 1, piece, why, sizeof why);
    }
    free(backdrop);
    model_scene_close(scene);
}

/* <cars_dir>/<id> from a car of a disc: `tnfs-studio <maker> import` into a piece (`command`, its own arguments after DISC COD PIECE), then `car kit` */
/* port: a car of a disc that keeps dashboards gets its own cockpit (`od1 dash`, when we have its measures; `nfs2 dash`; `nfs3 dash`, NFS III
 * and High Stakes); 1 with nothing done for any other, 0 when the disc's cannot be made (nothing written) */
static int own_cockpit(int (*maker)(int, char **, ExchangeError *), char *command, char *disc, char *code, char *piece, char *cd, ExchangeError *err)
{
    char upper[8] = "";
    for (size_t i = 0; i + 1 < sizeof upper && code[i] != '\0'; ++i) upper[i] = (char)toupper((unsigned char)code[i]);
    if (strcmp(command, "nfs2") != 0 && strcmp(command, "nfs3") != 0 && (strcmp(command, "od1") != 0 || od1_measures(upper) == NULL)) return 1;
    char dash[] = "dash", data[] = "--data", force[] = "--force";
    char *argv[] = { command, dash, disc, code, piece, data, cd, force };
    return maker((int)(sizeof argv / sizeof argv[0]), argv, err);
}

static int disc_car_kit(int (*maker)(int, char **, ExchangeError *), const char *command, const char *disc, const char *code, const char *cd, const char *port,
                        const char *cars_dir, const char *template_word, const char *id, int wheel_size, const CarInterior *interior, char *why,
                        size_t why_cap)
{
    char kit[PATH], piece[PATH], tmp[PATH];
    if (snprintf(kit, sizeof kit, "%s/%s", cars_dir, id) >= (int)sizeof kit || snprintf(piece, sizeof piece, "%s.piece", kit) >= (int)sizeof piece ||
        snprintf(tmp, sizeof tmp, "%s.making", kit) >= (int)sizeof tmp)
        return refuse(why, why_cap, "the path is too long", kit);
    struct stat st;
    if (lstat(kit, &st) == 0) return refuse(why, why_cap, id, "is already in your projects");
    char m[8], p[PATH], c[64], d[PATH], port_dir[PATH], t[64], i[64], size[16], o[PATH];
    snprintf(m, sizeof m, "%s", command);
    snprintf(p, sizeof p, "%s", disc), snprintf(c, sizeof c, "%s", code), snprintf(d, sizeof d, "%s", cd), snprintf(port_dir, sizeof port_dir, "%s", port);
    snprintf(t, sizeof t, "%s", template_word), snprintf(i, sizeof i, "%s", id), snprintf(o, sizeof o, "%s", piece);
    snprintf(size, sizeof size, "%d", wheel_size);
    char *argv[24] = { m, "import", p, c, o, "--donor", t, "--id", i, "--data", d, "--port-data", port_dir, "--force" };
    int argc = 14;
    if (wheel_size > 0) argv[argc++] = "--wheel-size", argv[argc++] = size;
    char glass[16] = "texture", png[PATH];
    if (interior != NULL && interior->keep) argv[argc++] = "--interior", argv[argc++] = "keep";
    else if (interior != NULL && interior->glass == CAR_GLASS_PICTURE && interior->png != NULL) {
        snprintf(png, sizeof png, "%s", interior->png);
        argv[argc++] = "--glass-png", argv[argc++] = png;
    } else if (interior != NULL) {
        const unsigned char *rgb = interior->colour;
        if (interior->glass != CAR_GLASS_TEXTURE && (rgb[0] | rgb[1] | rgb[2]) != 0) snprintf(glass, sizeof glass, "#%02x%02x%02x", rgb[0], rgb[1], rgb[2]);
        if (interior->glass == CAR_GLASS_TEXTURE || glass[0] == '#') argv[argc++] = "--glass", argv[argc++] = glass;
    }
    ExchangeError err = { { 0 } };
    int ok = maker(argc, argv, &err);
    if (ok) card_from_model(piece);
    ok = ok && car_kit_from_piece(piece, tmp, &err);
    ok = ok && car_kit_save_base(tmp, slot_stems(SLOT_CAR)[car_template_model(template_word)], &err);
    /* on the kit: the piece's folder does not carry it over. A dashboard that cannot be made (all its files or none) leaves the donor's */
    ExchangeError cockpit_err = { { 0 } };
    if (ok && !own_cockpit(maker, m, p, c, tmp, d, &cockpit_err)) fprintf(stderr, "studio: %s keeps the donor's cockpit: %s\n", id, cockpit_err.message);
    if (!ok) refuse(why, why_cap, "not imported", err.message);
    if (ok) car_kit_lock(tmp);
    if (ok && rename(tmp, kit) != 0) ok = refuse(why, why_cap, "cannot make the project", strerror(errno));
    fsio_remove_tree(piece);
    if (!ok) fsio_remove_tree(tmp);
    return ok;
}

int car_nfs3_kit(const char *disc, const char *code, const char *cd, const char *port, const char *cars_dir, const char *template_word, const char *id,
                 int wheel_size, const CarInterior *interior, char *why, size_t why_cap)
{
    return disc_car_kit(nfs3_command, "nfs3", disc, code, cd, port, cars_dir, template_word, id, wheel_size, interior, why, why_cap);
}

int car_nfs2_kit(const char *disc, const char *code, const char *cd, const char *port, const char *cars_dir, const char *template_word, const char *id,
                 int wheel_size, char *why, size_t why_cap)
{
    return disc_car_kit(nfs2_command, "nfs2", disc, code, cd, port, cars_dir, template_word, id, wheel_size, NULL, why, why_cap);
}

int car_gt2_kit(const char *disc, const char *code, const char *cd, const char *port, const char *cars_dir, const char *template_word, const char *id,
                int wheel_size, char *why, size_t why_cap)
{
    return disc_car_kit(gt2_command, "gt2", disc, code, cd, port, cars_dir, template_word, id, wheel_size, NULL, why, why_cap);
}

int car_od1_kit(const char *disc, const char *code, const char *cd, const char *port, const char *cars_dir, const char *template_word, const char *id, char *why,
                size_t why_cap)
{
    return disc_car_kit(od1_command, "od1", disc, code, cd, port, cars_dir, template_word, id, 0, NULL, why, why_cap);
}

/* the empty car: <port>/empty_car (port: the folder art_empty_car_find() names) as it is, its card under the new id, name and stem */
static int copy_empty(const char *port, const char *name, const char *id, const char *stem, const char *out, char *why, size_t cap)
{
    char from[PATH], card[PATH];
    if (snprintf(from, sizeof from, "%s/empty_car", port) >= (int)sizeof from || snprintf(card, sizeof card, "%s/mod.ini", out) >= (int)sizeof card)
        return refuse(why, cap, "the path is too long", out);
    ExchangeError err = { { 0 } };
    FileSet set = { 0 };
    int ok = port[0] != '\0' && fsio_exists(from) && fsio_read_tree(from, &set, &err);
    FileSet car = { 0 };   /* all but model/: a zip extracted over an older Studio leaves it there, and it is no part of the car */
    for (size_t i = 0; ok && i < set.count; ++i) {
        if (strncmp(set.file[i].name, "model/", 6) == 0) continue;
        ok = fileset_add_owned(&car, set.file[i].name, set.file[i].data, set.file[i].size);
        if (ok) set.file[i].data = NULL;
    }
    ok = ok && fsio_write_tree(out, &car, 0, &err);
    fileset_free(&car);
    fileset_free(&set);
    if (!ok) return refuse(why, cap, "the empty car is not found beside Studio: install Studio again", err.message);
    const char *const set_keys[][2] = { { "id", id }, { "name", name[0] != '\0' ? name : id }, { "stem", stem }, { "short_name", stem } };
    for (size_t k = 0; ok && k < sizeof set_keys / sizeof *set_keys; ++k) {
        size_t size = 0, len = 0;
        char text[MOD_INI_MAX_SIZE + 1];
        uint8_t *now = fsio_read_file(card, &size, &err);
        ok = now != NULL && mod_ini_set((const char *)now, size, set_keys[k][0], set_keys[k][1], text, sizeof text, &len, NULL, why, cap) &&
             fsio_write_atomic(card, (const uint8_t *)text, len, &err);
        free(now);
    }
    if (!ok && why[0] == '\0') refuse(why, cap, "mod.ini", err.message);
    return ok;
}

int car_new_kit(const char *cd, const char *port, const char *cars_dir, const char *template_word, const char *name, const char *id, char *kit, size_t kit_cap, char *why, size_t why_cap)
{
    why[0] = '\0';
    const int empty = strcmp(template_word, CAR_NEW_EMPTY) == 0;
    if (!empty && car_template_model(template_word) < 0) return refuse(why, why_cap, "not one of the eight cars you drive", template_word);
    if (!mod_ini_id_ok(id)) return refuse(why, why_cap, "the id may hold only a-z, 0-9 and '-' (not first)", "");
    char stem[MOD_INI_STEM_MAX + 1], piece[PATH], tmp[PATH];
    if (snprintf(kit, kit_cap, "%s/%s", cars_dir, id) >= (int)kit_cap || snprintf(piece, sizeof piece, "%s.piece", kit) >= (int)sizeof piece ||
        snprintf(tmp, sizeof tmp, "%s.making", kit) >= (int)sizeof tmp)
        return refuse(why, why_cap, "the path is too long", kit);
    struct stat st;
    if (lstat(kit, &st) == 0) return refuse(why, why_cap, id, "is already in the workspace's cars: choose another name or id");
    if (!empty && (cd[0] == '\0' || !fsio_exists(cd))) return refuse(why, why_cap, "the game's files are not found", "a cloned car is copied from one of its cars");
    if (!car_new_stem(cars_dir, id, stem, sizeof stem)) return refuse(why, why_cap, "no stem is free for", id);
    if (empty) {
        int made = copy_empty(port, name, id, stem, tmp, why, why_cap);
        if (made) car_kit_lock(tmp);
        if (made && rename(tmp, kit) != 0) made = refuse(why, why_cap, "cannot make the kit", strerror(errno));
        if (!made) fsio_remove_tree(tmp);
        return made;
    }
    ExchangeError err = { { 0 } };
    int ok = run_car_new(cd, port, template_word, name, id, stem, piece, why, why_cap);
    ok = ok && car_kit_from_piece(piece, tmp, &err);
    ok = ok && car_kit_save_base(tmp, slot_stems(SLOT_CAR)[car_template_model(template_word)], &err);
    ok = ok && donor_look(tmp, cd, cars_dir, car_template_model(template_word), why, why_cap);
    if (!ok && why[0] == '\0') refuse(why, why_cap, "car kit", err.message);
    if (ok) car_kit_lock(tmp);
    if (ok && rename(tmp, kit) != 0) ok = refuse(why, why_cap, "cannot make the kit", strerror(errno));
    fsio_remove_tree(piece);
    if (!ok) fsio_remove_tree(tmp);
    return ok;
}
