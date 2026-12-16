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

/* Add texture and Resize (M6 PR3): car texture add / car resize on the kit's built piece, the banks, tables and Blender files made from it replacing the kit's. The car
 * masks stay (the game scales them). Undo is car_model_import_undo, as for an import. */
typedef struct {
    int resize;          /* 0: a texture added (name, png); 1: a texture given another size (name, size and/or png) */
    const char *name;    /* the bank entry's four characters */
    const char *png;     /* the picture; NULL or "" for none (resize) */
    const char *size;    /* "WxH", NULL or "" to take the picture's (resize) */
    int far_model;       /* the far model's bank */
} CarTextureChange;
int car_model_texture(const char *kit, const CarTextureChange *c, char *why, size_t why_cap);

/* The four tyre frames made from one picture of a wheel (NULL or "": the pictures stay) and the wheels `percent` of their present size
 * (0 or 100: as they are; car wheel). Undo is car_model_import_undo. */
int car_model_wheels(const char *kit, const char *picture, int percent, char *why, size_t why_cap);

#endif
