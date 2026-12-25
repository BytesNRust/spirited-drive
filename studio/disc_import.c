/* SPDX-License-Identifier: GPL-3.0-or-later */
/* See disc_import.h. */
#include "studio/disc_import.h"

#include "formats/car_box.h"
#include "formats/car_piece.h"
#include "formats/car_texture.h"
#include "formats/mod_ini.h"
#include "formats/nfs3_fedata.h"
#include "formats/png.h"
#include "formats/qfs.h"
#include "studio/car_card.h"
#include "studio/car_import.h"
#include "studio/fsio.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int disc_physics(const char *piece, const char *stem, DiscPhysics apply, const void *source, ExchangeError *err)
{
    char rel[CAR_PIECE_FILES][CAR_PIECE_PATH], pdn_path[PATH_MAX], pbs_path[PATH_MAX];
    car_piece_paths(stem, rel);
    snprintf(pdn_path, sizeof pdn_path, "%s/%s", piece, rel[1]);
    snprintf(pbs_path, sizeof pbs_path, "%s/%s", piece, rel[2]);

    uint8_t pbs[PBS_SIZE], pdn[PDN_SIZE], packed[2 * PBS_SIZE];
    size_t pbs_size = 0, pdn_size = 0, len = 0;
    uint8_t *pbs_file = fsio_read_file(pbs_path, &pbs_size, err);
    uint8_t *pdn_file = pbs_file != NULL ? fsio_read_file(pdn_path, &pdn_size, err) : NULL;
    int ok = pdn_file != NULL;
    if (ok && !(pbs_read(pbs, pbs_file, pbs_size) && pdn_read(pdn, pdn_file, pdn_size))) ok = 0, exchange_fail(err, "%s: the donor's PBS or PDN cannot be read", piece);
    free(pbs_file);
    free(pdn_file);
    ok = ok && apply(source, pbs, pdn, err);
    if (ok && pbs_pack(pbs, packed, sizeof packed, &len) != QFS_OK) ok = 0, exchange_fail(err, "%s: cannot pack the PBS", piece);
    ok = ok && fsio_write_atomic(pbs_path, packed, len, err);
    if (ok && pdn_pack(pdn, packed, sizeof packed, &len) != QFS_OK) ok = 0, exchange_fail(err, "%s: cannot pack the PDN", piece);
    return ok && fsio_write_atomic(pdn_path, packed, len, err);
}

/* one key of the piece's mod.ini set */
int disc_card_set(const char *piece, const char *key, const char *value, ExchangeError *err)
{
    char path[PATH_MAX], out[MOD_INI_MAX_SIZE + 1], why[160];
    snprintf(path, sizeof path, "%s/mod.ini", piece);
    size_t size = 0, len = 0;
    uint8_t *text = fsio_read_file(path, &size, err);
    if (text == NULL) return 0;
    const int ok = mod_ini_set((const char *)text, size, key, value, out, sizeof out, &len, NULL, why, sizeof why);
    free(text);
    if (!ok) { exchange_fail(err, "%s: %s", path, why); return 0; }
    return fsio_write_atomic(path, (const uint8_t *)out, len, err);
}

/* the car mask of the body's or the glass's texture, near and far (the same), into the piece */
static int mask_write(const char *piece, const char *stem, const char *material, const uint8_t *png, size_t len, ExchangeError *err)
{
    char texture[4], dir[PATH_MAX], near[32], far[32];
    car_texture_entry_name(material, NULL, 0, texture);
    snprintf(dir, sizeof dir, "%s/car_masks/%s", piece, stem);
    snprintf(near, sizeof near, "%.4s_mask.png", texture);
    snprintf(far, sizeof far, "%.4s_lo_mask.png", texture);
    FileSet set;
    fileset_init(&set);
    int ok = fileset_add(&set, near, png, len) && fileset_add(&set, far, png, len);
    if (!ok) exchange_fail(err, "out of memory");
    ok = ok && fsio_write_tree(dir, &set, 1, err);
    fileset_free(&set);
    return ok;
}

static int put_bytes(const char *piece, const char *rel, const uint8_t *bytes, size_t size, ExchangeError *err)
{
    char path[PATH_MAX];
    snprintf(path, sizeof path, "%s/%s", piece, rel);
    return fsio_write_file(path, bytes, size, 1, err);
}

static void put_le(uint8_t *p, uint32_t v, int bytes)
{
    for (int i = 0; i < bytes; i++) p[i] = (uint8_t)(v >> (8 * i));
}

int disc_put_wav(const char *piece, const char *rel, const PsxVag *v, int loop, ExchangeError *err)
{
    enum { HEAD = 44 };
    const size_t most = v->size / 16 * 28;
    int16_t *pcm = malloc(most * sizeof *pcm + 1);
    uint8_t *wav = malloc(HEAD + most * 2 + 1);
    int ok = 0;
    if (pcm == NULL || wav == NULL) exchange_fail(err, "out of memory");
    else {
        size_t n = psx_vag_decode(v->data, v->size, pcm, most), from = 0;
        while (loop && from < n && pcm[from] == 0) from++;   /* the silence the samples start with would be heard at every turn of the loop */
        n -= from;
        if (loop) n = psx_vag_loop(pcm + from, n);
        memcpy(wav, "RIFF", 4), put_le(wav + 4, (uint32_t)(HEAD - 8 + n * 2), 4), memcpy(wav + 8, "WAVEfmt ", 8);
        put_le(wav + 16, 16, 4), put_le(wav + 20, 1, 2), put_le(wav + 22, 1, 2), put_le(wav + 24, (uint32_t)v->rate, 4);
        put_le(wav + 28, (uint32_t)v->rate * 2, 4), put_le(wav + 32, 2, 2), put_le(wav + 34, 16, 2), memcpy(wav + 36, "data", 4);
        put_le(wav + 40, (uint32_t)(n * 2), 4);
        for (size_t i = 0; i < n; i++) put_le(wav + HEAD + 2 * i, (uint16_t)pcm[from + i], 2);
        ok = put_bytes(piece, rel, wav, HEAD + n * 2, err);
    }
    free(pcm);
    free(wav);
    return ok;
}

/* the disc's colours as the card's Color choices: the masks say which texels of the body's one texture they paint, and which are
 * lamps. The body's and a glass of its own are written with or without colours */
int disc_apply_paints(const char *piece, const char *stem, const Nfs3Model *m, ExchangeError *err)
{
    if (m->glass != NULL && !mask_write(piece, stem, NFS3_GLASS_MATERIAL, m->glass_mask, m->glass_mask_len, err)) return 0;
    if (m->mask != NULL && !mask_write(piece, stem, NFS3_MODEL_MATERIAL, m->mask, m->mask_len, err)) return 0;
    return m->paints[0] == '\0' || disc_card_set(piece, "paints", m->paints, err);
}

static const char *const SOURCE_FILES[] = { "high.obj", "low.obj", "body.mtl", NFS3_MODEL_PICTURE, "wheel.png", NFS3_GLASS_PICTURE };
enum { SOURCE_COUNT = 6, WHEEL_FILE = 4 };

/* the converted model in PIECE/disc_source, put into the piece by car import and removed */
/* this car's own length and width over the donor's, measured on the mesh just made */
static int apply_box(const void *source, uint8_t pbs[PBS_SIZE], uint8_t pdn[PDN_SIZE], ExchangeError *err)
{
    (void)err;
    car_box_apply(source, pbs, pdn);
    return 1;
}

static int fit_box(const char *piece, const char *stem, ExchangeError *err)
{
    char rel[CAR_PIECE_FILES][CAR_PIECE_PATH], path[PATH_MAX];
    car_piece_paths(stem, rel);
    snprintf(path, sizeof path, "%s/%s", piece, rel[0]);
    size_t size = 0;
    uint8_t *cfm = fsio_read_file(path, &size, err);
    if (cfm == NULL) return 0;
    int32_t half[3];
    const int ok = car_box_measure(cfm, size, half);
    free(cfm);
    if (!ok) { exchange_fail(err, "%s: the model's size cannot be read", path); return 0; }
    return disc_physics(piece, stem, apply_box, half, err);
}

int disc_import_model(const char *piece, const char *stem, const char *donor, const char *data, const char *wheel_size, const Nfs3Model *m,
                        ExchangeError *err)
{
    char dir[PATH_MAX], high[PATH_MAX], low[PATH_MAX], scale[32];
    snprintf(dir, sizeof dir, "%s/disc_source", piece);
    snprintf(high, sizeof high, "%s/%s", dir, SOURCE_FILES[0]);
    snprintf(low, sizeof low, "%s/%s", dir, SOURCE_FILES[1]);
    snprintf(scale, sizeof scale, "%.4f", m->scale);

    const char *mtl = m->glass != NULL ? NFS3_MODEL_MTL NFS3_MODEL_GLASS_MTL : NFS3_MODEL_MTL;
    const void *const bytes[SOURCE_COUNT] = { m->high, m->low, mtl, m->png, m->wheel, m->glass };
    const size_t sizes[SOURCE_COUNT] = { strlen(m->high), strlen(m->low), strlen(mtl), m->png_len, m->wheel_len, m->glass_len };
    const int sources = m->glass != NULL ? SOURCE_COUNT : SOURCE_COUNT - 1;
    FileSet set;
    fileset_init(&set);
    int ok = 1;
    for (int i = 0; ok && i < sources; i++) ok = fileset_add(&set, SOURCE_FILES[i], bytes[i], sizes[i]);
    if (!ok) exchange_fail(err, "out of memory");
    ok = ok && fsio_write_tree(dir, &set, 1, err);
    fileset_free(&set);

    char wheel[PATH_MAX];
    snprintf(wheel, sizeof wheel, "%s/%s", dir, SOURCE_FILES[WHEEL_FILE]);
    char stretch[96];
    snprintf(stretch, sizeof stretch, "%.5f,%.5f,%.5f", m->stretch[0], m->stretch[1], m->stretch[2]);
    char *argv[] = { "car", "import", (char *)piece, "--obj", high, "--low", low, "--wheel", wheel, "--scale", scale, "--donor", (char *)donor,
                     "--data", (char *)data, "--force", "--wheel-size", (char *)wheel_size, "--stretch", stretch };
    ok = ok && car_import_run((int)(sizeof argv / sizeof argv[0]) - (m->stretch[0] > 0 ? 0 : 2), argv, m->ramp, err);

    for (int i = 0; i < SOURCE_COUNT; i++) {
        char path[PATH_MAX];
        snprintf(path, sizeof path, "%s/%s", dir, SOURCE_FILES[i]);
        if (fsio_exists(path)) fsio_remove(path);
    }
    fsio_prune_empty(dir, piece);
    return ok && fit_box(piece, stem, err);
}

enum { PHOTO_W = 320 /* the showroom page draws the big one 221 wide */, PHOTO_MIN_H = CAR_PIECE_PHOTO_MIN_H };

int disc_picture_add(FileSet *set, const char *name, const uint8_t *rgb, int rgb_w, int rgb_h, int w, int h)
{
    uint8_t *cover = malloc((size_t)w * h * 3), *rgba = malloc((size_t)w * h * 4), *png = NULL;
    size_t len = 0;
    int ok = cover != NULL && rgba != NULL;
    if (ok) {
        nfs3_picture_cover(rgb, rgb_w, rgb_h, cover, w, h);
        for (size_t i = 0; i < (size_t)w * h; i++) memcpy(rgba + 4 * i, cover + 3 * i, 3), rgba[4 * i + 3] = 255;
        ok = png_write_rgba(rgba, (uint32_t)w, (uint32_t)h, &png, &len) == PNG_OK && fileset_add(set, name, png, len);
    }
    free(cover), free(rgba), png_free(png);
    return ok;
}

int disc_photo_add(DiscPhotos *p, const uint8_t *rgb, int w, int h, ExchangeError *err)
{
    const int photo_h = (h * PHOTO_W + w / 2) / w;
    char name[32];
    snprintf(name, sizeof name, "photo%d.png", p->count + 1);
    if (!disc_picture_add(&p->set, name, rgb, w, h, PHOTO_W, photo_h < PHOTO_MIN_H ? PHOTO_MIN_H : photo_h)) return exchange_fail(err, "out of memory"), 0;
    const size_t listed = strlen(p->list);
    snprintf(p->list + listed, sizeof p->list - listed, "%s%s", p->count++ > 0 ? "," : "", name);
    return 1;
}

int disc_photos_write(DiscPhotos *p, const char *piece, int ok, ExchangeError *err)
{
    ok = ok && (p->count == 0 || (fsio_write_tree(piece, &p->set, 1, err) && disc_card_set(piece, "photos", p->list, err)));
    fileset_free(&p->set);
    return ok;
}

uint8_t *disc_card_keep(const char *piece, size_t *size)
{
    char path[PATH_MAX];
    snprintf(path, sizeof path, "%s/card.png", piece);
    ExchangeError none = { { 0 } };
    return car_card_is_generic(path) ? NULL : fsio_read_file(path, size, &none);
}

int disc_card_restore(const char *piece, uint8_t *kept, size_t size, ExchangeError *err)
{
    char path[PATH_MAX];
    snprintf(path, sizeof path, "%s/card.png", piece);
    const int ok = kept == NULL || fsio_write_atomic(path, kept, size, err);
    free(kept);
    return ok;
}
