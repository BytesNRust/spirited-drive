/* A model of another shape for a car kit (M6 PR2): an OBJ goes through car import's work on the kit's built piece, and the result replaces the kit's model
 * (art-source/mesh, the banks, the tables, the PDN's body size). The car masks go: they paint the old textures. A copy of what is replaced is kept in
 * build/import-undo/ for Undo. No window. */
#ifndef TNFS_TRACK_EDITOR_CAR_MODEL_IMPORT_H
#define TNFS_TRACK_EDITOR_CAR_MODEL_IMPORT_H

#include <stddef.h>

typedef struct {
    const char *obj;        /* the near model */
    const char *low;        /* the far one, NULL or "" for none */
    const char *textures;   /* the folder of the MTL's textures, NULL or "" for the MTL's own */
    int keep_size;          /* 1: the PDN keeps its body size */
} CarModelImport;

/* `cd` is the game's files (the donor's CFM comes from there). 0 with `why`; a refusal leaves the kit as it was */
int car_model_import(const char *kit, const char *cd, const CarModelImport *in, char *why, size_t why_cap);
/* 1 when the last import can be taken back */
int car_model_import_can_undo(const char *kit);
/* the kit's files as they were before the last import; 0 with `why` */
int car_model_import_undo(const char *kit, char *why, size_t why_cap);

#endif
