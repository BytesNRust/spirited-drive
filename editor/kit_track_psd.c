/* kit_track_psd.h */
#include "kit_track_psd.h"
#include "formats/psd_mask.h"
#include "track_mask_make_psd.h"
#include "track_masks.h"

#include "formats/kit_textures.h"
#include "formats/png.h"
#include "formats/track_kit_paths.h"
#include "kit_art_internal.h"
#include "kit_unsaved.h"
#include "studio/fsio.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

enum { SLOTS = ROAD_GROUPS * LETTERS, BOARDS = 64, VARIANTS = KIT_TRACK_FAR + 1, EN = 0, DE, LANGUAGES };
static const char *const DAY_BANKS[LANGUAGES] = { "art/day-english", "art/day-german" };

static int bank_dir(const char *kit, int stage, int language, char *out, size_t cap)
{
    for (int p = 0; p < TRACK_KIT_PART_COUNT; ++p)
        if (strcmp(TRACK_KIT_PARTS[p].kit, DAY_BANKS[language]) == 0) return kit_art_bank_dir(kit, stage, p, out, cap);
    return 0;
}

/* the pictures of every slot's variants and every board, "" where the track has none */
typedef struct {
    char slot[SLOTS][VARIANTS][KIT_ART_NAME];
    char board[BOARDS][KIT_ART_NAME];
    int circuit;   /* the road's labels are numbered: one bank holds every slot, and one every board */
} Found;

static int digit(char c) { return c >= '0' && c <= '9' ? c - '0' : -1; }

static void row_found(Found *f, int board, int group, const char *label, const char *picture)
{
    if (strlen(label) != 4) return;
    if (board) {
        const int id = f->circuit ? digit(label[0]) * 10 + digit(label[1]) : group;
        if (strcmp(label + 2, "00") != 0 || id < 0 || id >= BOARDS || f->board[id][0] != '\0') return;
        snprintf(f->board[id], KIT_ART_NAME, "%s", picture);
        return;
    }
    const int numbered = digit(label[0]) >= 0;
    const int id = numbered ? digit(label[0]) * 10 + digit(label[1]) : group;
    const int letter = toupper((unsigned char)label[numbered ? 2 : 0]) - 'A', variant = digit(label[3]);
    if (!numbered && (label[1] != '0' || label[2] != '0')) return;
    if (id < 0 || id >= ROAD_GROUPS || letter < 0 || letter >= LETTERS || variant < 0 || variant >= VARIANTS) return;
    if (numbered) f->circuit = 1;
    if (f->slot[id * LETTERS + letter][variant][0] == '\0') snprintf(f->slot[id * LETTERS + letter][variant], KIT_ART_NAME, "%s", picture);
}

/* the rows of the bank `container`/c<group>; 0 when there is no such bank */
static int bank_rows(Found *f, const char *dir, int board, int group)
{
    char path[1100];
    const char *const container = board ? SCENERY : TERRAIN;
    snprintf(path, sizeof path, "%s/%s/c%d/entries.tsv", dir, container, group);
    ExchangeError err = { { 0 } };
    size_t size = 0, i = 0, n = 0;
    char *const text = (char *)fsio_read_file(path, &size, &err);
    if (text == NULL) return 0;
    for (const char *row; (row = kit_art_next_row(text, size, &i, &n)) != NULL;) {
        char label[8], file[64], picture[KIT_ART_NAME];
        kit_art_cell(row, n, TSV_LABEL, label, sizeof label);
        kit_art_cell(row, n, TSV_FILE, file, sizeof file);
        const size_t len = strlen(file);
        if (len < 4 || strcmp(file + len - 4, ".png") != 0) continue;
        snprintf(picture, sizeof picture, "%s/c%d/%s", container, group, file);
        row_found(f, board, group, label, picture);
    }
    free(text);
    return 1;
}

int kit_track_psd_list(const char *kit, int stage, KitTrackTexture *out, int cap, char *why, size_t why_cap)
{
    char dir[1024];
    Found *const f = calloc(1, sizeof *f);
    int banks = 0, count = 0;
    if (f != NULL && bank_dir(kit, stage, EN, dir, sizeof dir)) {
        for (int g = 0; g < ROAD_GROUPS; ++g) banks += bank_rows(f, dir, 0, g);
        for (int g = 0; g < BOARDS; ++g) banks += bank_rows(f, dir, 1, g);
    }
    if (banks == 0) {
        free(f);
        snprintf(why, why_cap, "stage %d of the kit has no day pictures", stage);
        return -1;
    }
    for (int s = 0; s < SLOTS + BOARDS && count < cap; ++s) {
        const int board = s >= SLOTS, id = board ? s - SLOTS : s;
        const char *const near_picture = board ? f->board[id] : f->slot[id][0];
        if (near_picture[0] == '\0') continue;
        KitTrackTexture *const t = &out[count++];
        memset(t, 0, sizeof *t);
        snprintf(t->name, sizeof t->name, "%s_%02d", board ? "scenery" : "slot", id);
        snprintf(t->near_picture, sizeof t->near_picture, "%s", near_picture);
        for (int v = 1; !board && v < VARIANTS; ++v)
            if (f->slot[id][v][0] != '\0') snprintf(t->far_picture[t->far_count++], KIT_ART_NAME, "%s", f->slot[id][v]);
    }
    free(f);
    return count;
}

int kit_track_psd_path(const char *kit, int stage, const char *name, char *out, size_t cap)
{
    return kit_art_fits(snprintf(out, cap, "%s/stage%d/art-source/textures/%s.psd", kit, stage, name), cap);
}

int kit_track_psd_carry_old(const char *kit, int stage, int *made, char *why, size_t why_cap)
{
    *made = 0;
    KitTrackTexture *const all = calloc(KIT_TRACK_TEXTURES, sizeof *all);
    if (all == NULL) return snprintf(why, why_cap, "out of memory"), 0;
    const int count = kit_track_psd_list(kit, stage, all, KIT_TRACK_TEXTURES, why, why_cap);
    int ok = count >= 0;
    for (int i = 0; ok && i < count; ++i) {
        char old[1100], new_one[1024];
        struct stat st;
        snprintf(old, sizeof old, "%s/stage%d/" TRACK_KIT_MASKS_PSD_OLD "/%s.psd", kit, stage, all[i].name);
        if (stat(old, &st) != 0 || !kit_track_psd_path(kit, stage, all[i].name, new_one, sizeof new_one) || stat(new_one, &st) == 0) continue;
        ok = kit_track_psd_make(kit, stage, &all[i], why, why_cap);
        *made += ok;
    }
    free(all);
    return ok;
}

/* one picture of a bank, as it is and as it is to be */
typedef struct {
    char path[1100];
    PngImage img;
    uint8_t *now;   /* the indices to write, NULL when it stays */
} Picture;

/* 1 with the picture read; 0 when there is none (`why` untouched) or it is no indexed PNG (`why` set) */
static int picture_read(const char *kit, int stage, int language, const char *name, Picture *p, char *why, size_t why_cap)
{
    char dir[1024];
    ExchangeError err = { { 0 } };
    size_t size = 0;
    memset(p, 0, sizeof *p);
    if (!bank_dir(kit, stage, language, dir, sizeof dir) || !kit_art_fits(snprintf(p->path, sizeof p->path, "%s/%s", dir, name), sizeof p->path)) return 0;
    uint8_t *const data = fsio_read_file(p->path, &size, &err);
    if (data == NULL) return 0;
    const int ok = png_read(data, size, &p->img) == PNG_OK && p->img.indexed;
    if (!ok) snprintf(why, why_cap, "%s is no picture with a palette", p->path);
    free(data);
    return ok;
}

static void picture_free(Picture *p)
{
    png_free(p->img.pixels);
    free(p->now);
}

/* the RGBA that indices show: index 255 is see-through */
static uint8_t *shown(const uint8_t *indices, size_t n, const uint8_t pal[768])
{
    uint8_t *const rgba = malloc(n * 4);
    for (size_t i = 0; rgba != NULL && i < n; ++i) {
        memcpy(rgba + 4 * i, pal + 3 * indices[i], 3);
        rgba[4 * i + 3] = indices[i] == 255 ? 0 : 255;
    }
    return rgba;
}

int kit_track_psd_make(const char *kit, int stage, const KitTrackTexture *t, char *why, size_t why_cap)
{
    char path[1024], dir[1024];
    struct stat st;
    if (!kit_track_psd_path(kit, stage, t->name, path, sizeof path)) return snprintf(why, why_cap, "%s: the path is too long", t->name), 0;
    if (stat(path, &st) == 0) return snprintf(why, why_cap, "%s is there already", path), 0;
    Picture p;
    why[0] = '\0';
    if (!picture_read(kit, stage, EN, t->near_picture, &p, why, why_cap)) {
        if (why[0] == '\0') snprintf(why, why_cap, "%s: no picture", t->near_picture);
        return picture_free(&p), 0;
    }
    snprintf(dir, sizeof dir, "%s/stage%d/art-source", kit, stage);
    mkdir(dir, 0755);
    snprintf(dir, sizeof dir, "%s/stage%d/art-source/textures", kit, stage);
    mkdir(dir, 0755);
    size_t len = 0;
    char old[1100], png[1100];
    snprintf(old, sizeof old, "%s/stage%d/" TRACK_KIT_MASKS_PSD_OLD "/%s.psd", kit, stage, t->name);
    snprintf(png, sizeof png, "%s/stage%d/" TRACK_KIT_MASKS "/%s.png", kit, stage, t->name);
    uint32_t mw = 0, mh = 0;
    uint8_t *const marks = track_mask_old_marks(old, png, &mw, &mh);
    uint8_t *psd = NULL;
    if (marks == NULL) psd = kit_texture_psd(p.img.pixels, p.img.width, p.img.height, p.img.palette, 1, NULL, &len);
    else {
        uint8_t *const rgba = shown(p.img.pixels, (size_t)p.img.width * p.img.height, p.img.palette);
        if (rgba != NULL) psd = track_mask_psd_marked(rgba, (int)p.img.width, (int)p.img.height, marks, NULL, mw, mh, TRACK_MASK_TEXTURE_LAYER, &len);
        free(rgba), free(marks);
    }
    ExchangeError err = { { 0 } };
    const int ok = psd != NULL && kit_unsaved_write_atomic(path, psd, len, &err);
    if (!ok) snprintf(why, why_cap, "%s", psd == NULL ? "out of memory" : err.message);
    free(psd);
    picture_free(&p);
    return ok;
}

/* the texel (x, y) of `rgba` shrunk to sw x sh: the mean of what it covers, see-through when most of that is */
static void shrunk(const uint8_t *rgba, uint32_t w, uint32_t h, uint32_t sw, uint32_t sh, uint32_t x, uint32_t y, uint8_t out[4])
{
    const uint32_t x0 = x * w / sw, y0 = y * h / sh;
    uint32_t x1 = (x + 1) * w / sw, y1 = (y + 1) * h / sh, solid = 0, all = 0, sum[3] = { 0 };
    if (x1 <= x0) x1 = x0 + 1;
    if (y1 <= y0) y1 = y0 + 1;
    for (uint32_t j = y0; j < y1; ++j)
        for (uint32_t i = x0; i < x1; ++i) {
            const uint8_t *const px = rgba + 4 * ((size_t)j * w + i);
            ++all;
            if (px[3] < 128) continue;
            ++solid;
            for (int c = 0; c < 3; ++c) sum[c] += px[c];
        }
    for (int c = 0; c < 3; ++c) out[c] = (uint8_t)(solid != 0 ? (sum[c] + solid / 2) / solid : 0);
    out[3] = solid * 2 >= all && solid != 0 ? 255 : 0;
}

/* `far_picture` takes what changed between `was` and `is` (the near one, w x h), where the shrunk pictures differ; the rest stays the track's own */
static int take_change(Picture *far_picture, const uint8_t *was, const uint8_t *is, uint32_t w, uint32_t h)
{
    const uint32_t sw = far_picture->img.width, sh = far_picture->img.height;
    const size_t n = (size_t)sw * sh;
    uint8_t *const out = malloc(n);
    if (out == NULL) return 0;
    memcpy(out, far_picture->img.pixels, n);
    for (uint32_t y = 0; y < sh; ++y)
        for (uint32_t x = 0; x < sw; ++x) {
            uint8_t before[4], after[4];
            shrunk(was, w, h, sw, sh, x, y, before);
            shrunk(is, w, h, sw, sh, x, y, after);
            const size_t k = (size_t)y * sw + x;
            if (memcmp(before, after, 4) != 0) kit_texture_indices(after, 1, far_picture->img.palette, far_picture->img.pixels + k, out + k);
        }
    if (memcmp(out, far_picture->img.pixels, n) != 0) far_picture->now = out;
    else free(out);
    return 1;
}

int kit_track_psd_apply(const char *kit, int stage, const KitTrackTexture *t, int *written, char *why, size_t why_cap)
{
    char path[1024];
    ExchangeError err = { { 0 } };
    size_t size = 0;
    Picture near_one[LANGUAGES], far_one[LANGUAGES][KIT_TRACK_FAR];
    KitPsd psd = { 0 };
    memset(near_one, 0, sizeof near_one);
    memset(far_one, 0, sizeof far_one);
    *written = 0;
    why[0] = '\0';
    uint8_t *bytes = kit_track_psd_path(kit, stage, t->name, path, sizeof path) ? fsio_read_file(path, &size, &err) : NULL;
    int ok = bytes != NULL && picture_read(kit, stage, EN, t->near_picture, &near_one[EN], why, why_cap);
    ok = ok && kit_psd_read_track(bytes, size, near_one[EN].img.width, near_one[EN].img.height, &psd, why, why_cap);
    const uint32_t w = near_one[EN].img.width, h = near_one[EN].img.height;
    const size_t n = (size_t)w * h;
    int changed = 0;
    if (ok) {
        uint8_t *const now = malloc(n);
        ok = now != NULL;
        if (ok) kit_texture_indices(psd.rgba, n, near_one[EN].img.palette, near_one[EN].img.pixels, now);
        changed = ok && memcmp(now, near_one[EN].img.pixels, n) != 0;
        if (changed) near_one[EN].now = now;
        else free(now);
    }
    if (changed && picture_read(kit, stage, DE, t->near_picture, &near_one[DE], why, why_cap)) {
        Picture *const de = &near_one[DE];
        if (de->img.width != w || de->img.height != h) snprintf(why, why_cap, "%s: the German picture is of another size", t->name), ok = 0;
        else if ((de->now = malloc(n)) == NULL) ok = 0;
        else kit_texture_indices(psd.rgba, n, de->img.palette, de->img.pixels, de->now);
    }
    ok = ok && why[0] == '\0';
    for (int l = 0; ok && changed && l < LANGUAGES; ++l) {
        if (near_one[l].now == NULL) continue;
        uint8_t *const was = shown(near_one[l].img.pixels, n, near_one[l].img.palette), *const is = shown(near_one[l].now, n, near_one[l].img.palette);
        ok = was != NULL && is != NULL;
        for (int i = 0; ok && i < t->far_count; ++i)
            if (picture_read(kit, stage, l, t->far_picture[i], &far_one[l][i], why, why_cap)) ok = take_change(&far_one[l][i], was, is, w, h);
        free(was), free(is);
        ok = ok && why[0] == '\0';
    }
    for (int l = 0; ok && l < LANGUAGES; ++l)
        for (int i = -1; ok && i < t->far_count; ++i) {
            const Picture *const p = i < 0 ? &near_one[l] : &far_one[l][i];
            if (p->now == NULL) continue;
            uint8_t *png = NULL;
            size_t png_n = 0;
            ok = png_write_indexed(p->now, p->img.width, p->img.height, p->img.palette, &png, &png_n) == PNG_OK && kit_unsaved_write_atomic(p->path, png, png_n, &err);
            if (ok) ++*written;
            free(png);
        }
    if (!ok && why[0] == '\0') snprintf(why, why_cap, "%s: %s", t->name, err.message[0] != '\0' ? err.message : "the texture cannot be made");
    for (int l = 0; l < LANGUAGES; ++l) {
        picture_free(&near_one[l]);
        for (int i = 0; i < KIT_TRACK_FAR; ++i) picture_free(&far_one[l][i]);
    }
    kit_psd_free(&psd);
    free(bytes);
    return ok;
}

/* 1 when `path` was written after `than` was (or in the same second) */
static int saved_after(const char *path, const char *than)
{
    struct stat a, b;
    return stat(path, &a) == 0 && stat(than, &b) == 0 && a.st_mtime >= b.st_mtime;
}

int kit_track_psd_sync(const char *kit, int *written, char *why, size_t why_cap)
{
    *written = 0;
    why[0] = '\0';
    KitTrackTexture *const all = calloc(KIT_TRACK_TEXTURES, sizeof *all);
    TrackMasks *const masks = calloc(1, sizeof *masks);
    if (all == NULL || masks == NULL) return free(all), free(masks), snprintf(why, why_cap, "out of memory"), 0;
    int ok = 1;
    char text[300];
    for (int stage = 1; stage <= kit_art_stages(kit); ++stage) {
        int made = 0;
        if (!kit_track_psd_carry_old(kit, stage, &made, text, sizeof text) && ok) ok = 0, snprintf(why, why_cap, "%s", text);
        *written += made;
        const int count = kit_track_psd_list(kit, stage, all, KIT_TRACK_TEXTURES, text, sizeof text);
        int sources = 0;
        for (int i = 0; i < count; ++i) {
            char psd[1024], dir[1024], picture[1100];
            struct stat st;
            if (!kit_track_psd_path(kit, stage, all[i].name, psd, sizeof psd) || stat(psd, &st) != 0) continue;
            ++sources;
            if (!bank_dir(kit, stage, EN, dir, sizeof dir) || !kit_art_fits(snprintf(picture, sizeof picture, "%s/%s", dir, all[i].near_picture), sizeof picture) || !saved_after(psd, picture))
                continue;
            int here = 0;
            if (!kit_track_psd_apply(kit, stage, &all[i], &here, text, sizeof text) && ok) ok = 0, snprintf(why, why_cap, "stage %d, %s: %s", stage, all[i].name, text);
            *written += here;
        }
        if (sources == 0) continue;
        char root[1024];
        snprintf(root, sizeof root, "%s/stage%d", kit, stage);
        int pngs = 0;
        if (track_masks_scan(root, NULL, 0, masks, text, sizeof text) && !track_masks_generate(root, masks, &pngs, text, sizeof text) && ok) ok = 0, snprintf(why, why_cap, "stage %d, masks: %s", stage, text);
        *written += pngs;
    }
    free(all), free(masks);
    return ok;
}

int kit_track_psd_follow(const char *kit, int stage, const char *near_picture, char *why, size_t why_cap)
{
    why[0] = '\0';
    KitTrackTexture *const all = calloc(KIT_TRACK_TEXTURES, sizeof *all);
    if (all == NULL) return snprintf(why, why_cap, "out of memory"), 0;
    const int count = kit_track_psd_list(kit, stage, all, KIT_TRACK_TEXTURES, why, why_cap);
    int at = 0;
    while (at < count && strcmp(all[at].near_picture, near_picture) != 0) ++at;
    char name[KIT_TRACK_NAME] = "", path[1024], kept[1100];
    if (at < count) snprintf(name, sizeof name, "%s", all[at].name);
    const KitTrackTexture t = at < count ? all[at] : (KitTrackTexture){ 0 };
    free(all);
    struct stat st;
    if (name[0] == '\0' || !kit_track_psd_path(kit, stage, name, path, sizeof path) || stat(path, &st) != 0) return count >= 0;
    ExchangeError err = { { 0 } };
    size_t size = 0, len = 0;
    uint8_t *const old = fsio_read_file(path, &size, &err);
    uint8_t *marks = NULL;
    uint32_t mw = 0, mh = 0;
    int lamp = 0;
    char text[200];
    if (old != NULL && !psd_track_mask_bytes(old, size, &marks, &lamp, &mw, &mh, text, sizeof text)) marks = NULL;
    Picture p;
    if (old == NULL || !picture_read(kit, stage, EN, t.near_picture, &p, why, why_cap)) {
        if (why[0] == '\0') snprintf(why, why_cap, "%s: cannot read the PSD or its picture", name);
        return free(old), free(marks), 0;
    }
    uint8_t *const rgba = shown(p.img.pixels, (size_t)p.img.width * p.img.height, p.img.palette);
    uint32_t cw = 0, ch = 0;
    uint8_t *night = old != NULL ? psd_track_color_bytes(old, size, &cw, &ch) : NULL;
    uint8_t *const psd = rgba != NULL ? track_mask_psd_marked(rgba, (int)p.img.width, (int)p.img.height, marks, cw == mw && ch == mh ? night : NULL, mw, mh, TRACK_MASK_TEXTURE_LAYER, &len) : NULL;
    free(night);
    snprintf(kept, sizeof kept, "%.*s.before-picture.psd", (int)strlen(path) - 4, path);
    for (int i = 2; stat(kept, &st) == 0 && i < 100; ++i) snprintf(kept, sizeof kept, "%.*s.before-picture-%d.psd", (int)strlen(path) - 4, path, i);
    const int ok = psd != NULL && kit_unsaved_write_atomic(kept, old, size, &err) && kit_unsaved_write_atomic(path, psd, len, &err);
    if (!ok) snprintf(why, why_cap, "%s: %s", name, psd == NULL ? "out of memory" : err.message);
    free(psd), free(rgba), free(marks), free(old);
    picture_free(&p);
    return ok;
}
