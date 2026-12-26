/* port: pop-up headlights drawn on a car that has none: which faces of its mesh (the high level's polygons) are the lid, how far it opens and where its hinge is. The
 * value is `ANGLE,HINGE;FACES`: ANGLE in degrees (5 to 60), HINGE from 0 (the lid's rear edge) to 100 (its front edge), FACES polygon numbers and ranges between
 * commas, up to 64. After them, optionally, `;U0-U1,V0-V1` (has_box): the lid is that part of each face (a quad), which stays as it is, and grows
 * out of the part's rear edge as a closed pod: top, front and two sides; then `;NAME,U0,V0,U1,V1`, the lamp on its front. An added car's is the key `popup=` of its mod.ini, another's the line `popup=` of car_popup/<STEM>.txt. */
#ifndef TNFS_CAR_POPUP_H
#define TNFS_CAR_POPUP_H

#include "formats/fsh.h"
#include "formats/mesh_build.h"

#include <stddef.h>
#include <stdint.h>

enum { CAR_POPUP_FACES_MAX = 64, CAR_POPUP_TEXT_MAX = 384, CAR_POPUP_FILE_MAX = 2048, CAR_POPUP_ANGLE_MIN = 5, CAR_POPUP_ANGLE_MAX = 60 };

typedef struct {
    int angle, hinge, count;
    uint16_t face[CAR_POPUP_FACES_MAX];
    int has_box, box[4];   /* a lid cut inside each face, U0-U1,V0-V1 in hundredths: U from its side nearer the car's middle outwards, V from its rear to its front */
    char lamp_name[5];     /* the texture of the lamp on the lid's front ("" none) and its texels U0,V0 (inner top) to U1,V1 (outer bottom) */
    int lamp[4];
} CarPopup;

/* 1 and *out when `value` is a value; 0 and *out untouched when not */
int car_popup_parse(const char *value, CarPopup *out);
/* the value's text, runs of numbers as ranges; 0 when it does not fit */
int car_popup_format(const CarPopup *popup, char *out, size_t size);
/* a car_popup file's `size` bytes: its `popup=` line ('#' starts a comment line); 0 when there is none or it is no value */
int car_popup_file(const char *text, size_t size, CarPopup *out);

/* Gives `mesh` the part "popup" the race raises (object3d_morph_part): the marked faces turn on the hinge, a face that is nothing while the lid is down darkens the
 * hole under it, and walls close the raised lid's sides. `dark` is the texture of the hole and (u, v) a dark point of it; -1 keeps each face's own. 0 with `err`,
 * and the mesh as it was, when a face is not there, the mesh has lids already or there is no memory. */
int car_popup_apply(MeshDesc *mesh, const CarPopup *popup, int dark, int u, int v, ExchangeError *err);
/* car_popup_apply on a loaded mesh: `out` is the car's mesh with the lids, opened over `*bytes` (malloc'd, the caller's to free). The holes under the lids take the
 * dark `shad` picture of `bank` (NULL, or a bank with none: the faces' own). 0 with the reason in `err`, nothing made. */
int car_popup_mesh(const Mesh *mesh, const Fsh *bank, const CarPopup *popup, Mesh *out, uint8_t **bytes, ExchangeError *err);

#endif
