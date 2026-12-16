/* SPDX-License-Identifier: GPL-3.0-or-later */
/* tnfs-studio car wheel (studio/car_wheel.h). */
#include "studio/car_wheel.h"

#include "formats/car_piece.h"
#include "formats/car_wheel_set.h"
#include "studio/car_import.h"
#include "studio/fsio.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define USAGE "usage: tnfs-studio car wheel PIECE_DIR [FILE.png] [--size PERCENT]"

int car_wheel_command(int argc, char **argv, ExchangeError *err)
{
    const char *piece = NULL, *picture = NULL;
    long percent = 100;
    for (int i = 2; i < argc; ++i) {
        if (strcmp(argv[i], "--size") == 0 && i + 1 < argc) {
            char *end = NULL;
            percent = strtol(argv[++i], &end, 10);
            if (end == argv[i] || *end != '\0' || percent < CAR_IMPORT_WHEEL_SIZE_MIN || percent > CAR_IMPORT_WHEEL_SIZE_MAX) {
                exchange_fail(err, "--size '%s' is not a percent between %d and %d", argv[i], CAR_IMPORT_WHEEL_SIZE_MIN, CAR_IMPORT_WHEEL_SIZE_MAX);
                return 0;
            }
        } else if (argv[i][0] != '-' && piece == NULL) piece = argv[i];
        else if (argv[i][0] != '-' && picture == NULL) picture = argv[i];
        else { exchange_fail(err, "unexpected argument '%s'; %s", argv[i], USAGE); return 0; }
    }
    if (piece == NULL) { exchange_fail(err, USAGE); return 0; }
    if (picture == NULL && percent == 100) { exchange_fail(err, "give a picture of a wheel, a --size, or both; %s", USAGE); return 0; }
    ModInfo info;
    char paths[CAR_PIECE_FILES][CAR_PIECE_PATH], cfm_path[PATH_MAX];
    if (!car_piece_card(piece, &info, err)) return 0;
    car_piece_paths(info.stem, paths);
    if (!fsio_find_ci(piece, paths[0], cfm_path, sizeof cfm_path)) { exchange_fail(err, "%s has no %s", piece, paths[0]); return 0; }
    size_t len = 0, png_len = 0, out_len = 0;
    uint8_t *cfm = fsio_read_file(cfm_path, &len, err), *png = NULL, *out = NULL;
    int ok = cfm != NULL && (picture == NULL || (png = fsio_read_file(picture, &png_len, err)) != NULL) &&
             car_wheel_set(cfm, len, png, png_len, (int)percent, &out, &out_len, err) && fsio_write_atomic(cfm_path, out, out_len, err);
    if (ok) printf("car wheel: %s: %s%s, the wheels at %ld%% of their size\n", cfm_path, picture != NULL ? "tyre frames made from " : "pictures kept",
                   picture != NULL ? picture : "", percent);
    free(cfm), free(png), free(out);
    return ok;
}
