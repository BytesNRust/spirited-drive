/* A Studio project made from one track of the player's Action Ware 6 folder (aw6_scan.h): sealed, its road as the disc's author left it, converted to
 * the CD's TRI, over the CD track it is named after. The project is
 *
 *   project.ini   source=aw6, base (the CD track it is made over), and the card's keys (id, name, author, description, stem, kind, segments, laps or traits_from, times)
 *   piece/        the package's files, as the game installs them: they are packed as they are
 *   build/        the zip
 *
 * and no trace.json: the road cannot be edited. A track of the Need for Speed III or II SE disc (nfs_import.h) is laid out the same, with source=nfs3 or nfs2. */
#ifndef TNFS_EDITOR_AW6_IMPORT_H
#define TNFS_EDITOR_AW6_IMPORT_H

#include "aw6_scan.h"
#include "formats/exchange.h"
#include "formats/mod_ini.h"
#include "formats/tri.h"

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* where an import reads: the Action Ware 6 folder, the CD's files and the port's data (its light and masks) */
typedef struct {
    const char *aw6, *cd, *port;
} Aw6From;

/* what the conversion left different from the disc's road */
typedef struct {
    int clamped;           /* terrain points moved to fit the CD's format */
    uint32_t ring_gap_m;   /* a circuit that does not close by this many metres, 0 when it does */
} Aw6Report;

/* Makes <tracks_dir>/<id> from the TRI `tri` of `entry`; a stage takes the entry's other stages of the same CD track too, and the CD's for those
 * it has not. `dir` gets the project's path. 0 with `why`, and nothing left, on failure. */
int aw6_import(const Aw6From *from, const Aw6Entry *entry, int tri, const char *tracks_dir, char *dir, size_t dir_cap, Aw6Report *report, char *why, size_t why_cap);

/* an imported project as Studio shows it: the card its package gets and what the conversion changed */
typedef struct {
    ModInfo card;
    int clamped;
    uint32_t ring_gap_m;
    int dusk;   /* the piece has dusk art: it may take dawn and dusk */
} Aw6Project;

/* Reads the project in `dir`; 0 with `why`. Nothing is written. */
int aw6_project_open(const char *dir, Aw6Project *out, char *why, size_t why_cap);

/* The card's name and description and the times of day (of dawn, day and dusk; dawn and dusk only where the piece has dusk art) into project.ini, the
 * other lines kept. 0 with `why`, and nothing written. */
int aw6_project_save(const char *dir, const char *name, const char *description, const char *times, char *why, size_t why_cap);

/* card.png added to `set`: the road of `tri` seen from above, north up */
int aw6_card_picture(const Tri *tri, FileSet *set);

/* 1 when `dir` holds an imported project */
int aw6_project_present(const char *dir);

/* The package's files of the project in `dir` added to `out` (mod.ini made from project.ini, and piece/), checked the way the game checks a track piece;
 * `from` gets the CD track they are made over ("AL", "TR3"; "" for a project made before it was recorded). 0 with `why`. */
int aw6_project_files(const char *dir, FileSet *out, char *from, size_t from_cap, char *why, size_t why_cap);

/* The card's version into project.ini, which the package takes from then on (0.1 until one is written). 0 with `why`, and nothing written. */
int aw6_project_save_version(const char *dir, const char *version, char *why, size_t why_cap);

/* <dir>/build/<id>.zip from project.ini and piece/, checked the way the game checks a track piece; `zip` gets its path. 0 with `why`. */
int aw6_project_build(const char *dir, char *zip, size_t zip_cap, char *why, size_t why_cap);

#ifdef __cplusplus
}
#endif

#endif
