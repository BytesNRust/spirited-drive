/* Where each file of a mod's build comes from (Studio M4): the player's own work, a file of the CD as it is, or a CD file changed. The project says which
 * CD file each one starts from; a file with no base is the player's own. The CD is the player's own copy: nothing of it is kept in the repository. */
#ifndef TNFS_EDITOR_PROVENANCE_H
#define TNFS_EDITOR_PROVENANCE_H

#include "formats/exchange.h"
#include "formats/track_kit_paths.h"
#include "formats/track_piece.h"

#define PROVENANCE_PATH 200

/* MISSING: the file has a base and the CD does not have it */
enum { PROVENANCE_OWN, PROVENANCE_CD, PROVENANCE_PATCHED, PROVENANCE_MISSING };

enum { PROVENANCE_TRACK_BASES_MAX = TRACK_PIECE_SEGMENTS_MAX * TRACK_KIT_PART_COUNT };

/* the file `path` of the mod starts from the CD's `cd_path` (relative to the CD's root) */
typedef struct {
    char path[PROVENANCE_PATH];
    char cd_path[PROVENANCE_PATH];
} ProvenanceBase;

typedef struct {
    const char *path;       /* the FileSet's name: lives as long as it */
    char cd_path[PROVENANCE_PATH];   /* "" for the player's own */
    size_t size;
    int kind;
    char sha[65];           /* of the mod's file */
    char cd_sha[65];        /* of the CD's, "" when there is none */
} ProvenanceRow;

typedef struct {
    ProvenanceRow *row;     /* one per file of the set, in its order */
    size_t count;
    int problems;           /* rows that are MISSING: no Zip with any */
} ProvenanceTable;

/* The bases of a car made from the CD car `from`, built under `stem`: its CFM, PDN and PBS. Writes CAR_PIECE_FILES entries and returns that number. */
int provenance_car_bases(const char *stem, const char *from, ProvenanceBase *out);

/* The bases of a track kit's build made from the CD track `from` ("AL", "CL", "CY" or a circuit, "TR1".."TR7": one stage) under `stem`: each stage's files of the CD (not the port's).
 * Writes at most PROVENANCE_TRACK_BASES_MAX entries and returns their number. */
int provenance_track_bases(const char *stem, const char *from, int stages, ProvenanceBase *out);

/* The table of `files`, built from the CD at `cd`. The CD's hashes are kept in `cache` (NULL for none) and reused while the CD file keeps its size and time.
 * 0 with `why` on no memory; the caller frees the table. */
int provenance_table(const FileSet *files, const ProvenanceBase *base, int bases, const char *cd, const char *cache, ProvenanceTable *out, char *why, size_t why_cap);
void provenance_free(ProvenanceTable *t);

#endif
