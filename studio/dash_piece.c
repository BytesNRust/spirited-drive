/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "studio/dash_piece.h"

#include "formats/png.h"
#include "formats/car_piece.h"
#include "formats/slots.h"
#include "studio/car_card.h"
#include "studio/disc_import.h"
#include "studio/fsio.h"

#include <stdio.h>
#include <stdlib.h>

static uint8_t *donor_bank(const char *data, const char *stem, int kmh, size_t *size, ExchangeError *err)
{
    char dir[1200], file[CAR_PIECE_PATH], found[1400];
    snprintf(dir, sizeof dir, "%s/SIMDATA/%s", data, kmh ? "GDASH" : "DASH");
    snprintf(file, sizeof file, "%sDH.FSH", stem);
    if (!fsio_find_ci(dir, file, found, sizeof found)) return exchange_fail(err, "no %s in %s", file, dir), NULL;
    return fsio_read_file(found, size, err);
}

uint8_t *piece_dash_bank(const char *piece, const char *data, const char *stem, const char *dash_from, size_t *size, ExchangeError *err)
{
    char dir[1200], file[CAR_PIECE_PATH], found[1400];
    snprintf(dir, sizeof dir, "%s/SIMDATA/DASH", piece);
    snprintf(file, sizeof file, "%sDH.FSH", stem);
    if (stem[0] != '\0' && fsio_find_ci(dir, file, found, sizeof found)) return fsio_read_file(found, size, err);
    const int model = car_piece_model_of_word(dash_from);
    if (model < 0) return exchange_fail(err, "the car names no dashboard (dash_from)"), NULL;
    return donor_bank(data, slot_stems(SLOT_CAR)[model], 0, size, err);
}

int piece_dash_write(const char *piece, const char *data, int force, DashMake make, void *ctx, char *stem, size_t stem_cap, ExchangeError *err)
{
    ModInfo card;
    if (!car_card_read_info(piece, &card, err)) return 0;
    const int model = car_piece_model_of_word(card.dash_from);
    if (card.stem[0] == '\0' || model < 0)
        return exchange_fail(err, "%s is not a car piece with a stem and a dash_from", piece), 0;
    if (stem != NULL) snprintf(stem, stem_cap, "%s", card.stem);
    const char *donor = slot_stems(SLOT_CAR)[model];
    char paths[CAR_PIECE_DASH_FILES][CAR_PIECE_PATH];
    car_piece_dash_paths(card.stem, paths);
    for (int i = 0; !force && i < CAR_PIECE_DASH_FILES; i++) {
        char full[1400];
        snprintf(full, sizeof full, "%s/%s", piece, paths[i]);
        FILE *f = fopen(full, "rb");
        if (f != NULL) return fclose(f), exchange_fail(err, "%s is there already (--force overwrites it)", full), 0;
    }

    CockpitFiles made[2] = { { 0 } };
    int ok = 1;
    for (int kmh = 0; ok && kmh < 2; kmh++) {
        size_t size = 0;
        uint8_t *bank = data == NULL ? NULL : donor_bank(data, donor, kmh, &size, err);
        ok = (data == NULL || bank != NULL) && make(ctx, bank, size, kmh, &made[kmh], err);
        free(bank);
    }
    for (int i = 0; ok && i < CAR_PIECE_DASH_FILES; i++) {
        const CockpitFiles *c = &made[i / 2];
        char full[1400];
        snprintf(full, sizeof full, "%s/%s", piece, paths[i]);
        ok = fsio_write_file(full, i % 2 == 0 ? c->fsh : c->fmm, i % 2 == 0 ? c->fsh_size : c->fmm_size, 1, err);
    }
    cockpit_files_free(&made[0]), cockpit_files_free(&made[1]);
    /* a disc's dashboard has no detector of ours painted on it: our own radar on the sun visor (radar_box.h), not the donor's lights anywhere */
    /* nor our figures for the speed: an earlier digital dashboard's place for them goes */
    return ok && disc_card_set(piece, "radar_detector", "visor", err) && disc_card_set(piece, "speed_digits", "", err) && disc_card_set(piece, "rpm_bar", "", err);
}

int dash_art_write(const char *dir, const char *stem, uint8_t *rgba, int w, int h, ExchangeError *err)
{
    char path[1400];
    snprintf(path, sizeof path, "%s/%s.png", dir, stem);
    uint8_t *png = NULL;
    size_t n = 0;
    const int ok = rgba != NULL && png_write_rgba(rgba, w, h, &png, &n) == PNG_OK ? fsio_write_file(path, png, n, 1, err) : (exchange_fail(err, "out of memory"), 0);
    free(rgba), free(png);
    return ok;
}
