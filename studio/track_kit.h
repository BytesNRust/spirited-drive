/* tnfs-studio track kit and track build: the flat sources of a track piece made from one of the three point-to-point tracks of the CD, and
 * the piece made from them (formats/track_kit_paths.h).
 *
 *   tnfs-studio track kit --from AL|CL|CY --id ID --stem STEM --out DIR [--name NAME] [--data DIR] [--port-data DIR]
 *   tnfs-studio track build KIT_DIR
 *
 * track kit lays each stage's road tables, INFO, art banks (as PNG), and the port's light, places and masks files out under the new stem,
 * into a folder that has no files yet. track build makes build/piece/ (the piece as the game installs it) and build/<id>.zip from the kit
 * alone, and writes nothing else. */
#ifndef TNFS_STUDIO_TRACK_KIT_H
#define TNFS_STUDIO_TRACK_KIT_H

#include "formats/exchange.h"

#include <stddef.h>
#include <stdint.h>

/* track build, without the talk. 0 with `err` filled on failure. */
int track_kit_build_dir(const char *kit, ExchangeError *err);

/* The TRI the build makes of stage `stage`'s road tables, for the caller to free. 0 with `err` filled. */
/* The road the build makes of stage `stage`: track_kit_road's with the stage's reshape, cut, repeat and redraw lists applied (what the game drives), and
 * without the art or the package. 1 with `*tri` (the caller frees it), 0 with `err`. */
int track_kit_road_built(const char *kit, int stage, uint8_t **tri, size_t *size, ExchangeError *err);

int track_kit_road(const char *kit, int stage, uint8_t **tri, size_t *size, ExchangeError *err);

/* argv[0] is "track", argv[1] "kit" or "build". 0 with `err` filled on failure. */
int track_kit_command(int argc, char **argv, ExchangeError *err);

/* The PNGs of the folder `dir` into `set` under `prefix`/. 0 with `err`. */
int track_kit_add_pictures(const char *dir, FileSet *set, const char *prefix, ExchangeError *err);

/* A port text file of a track (light, places) into `set` as `name`, its "track <root>" line naming `root`: the game ignores one that names another. 0 with `err`. */
int track_kit_add_named_text(const char *path, FileSet *set, const char *name, const char *root, ExchangeError *err);

#endif
