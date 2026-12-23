/* What the car importer's files share (formats/car_import.h). Not for other callers. */
#ifndef TNFS_CAR_IMPORT_INTERNAL_H
#define TNFS_CAR_IMPORT_INTERNAL_H

#include "formats/car_import.h"

void ci_note(const CarImportIn *in, const char *format, ...) __attribute__((format(printf, 2, 3)));
/* *p grown to `n` items of `size` (realloc); 0 with "out of memory" in `err` */
int ci_grow(void **p, size_t n, size_t size, ExchangeError *err);

/* the mesh of `level` from the author's OBJ (car_import_mesh.c), or from mesh_export's OBJ and tables (car_import_tables.c);
 * `bank` gets the entries the mesh's texture references name */
int ci_obj_mesh(const CarImportIn *in, int level, const MeshDesc *donor, const ShpiDescEntry *donor_bank, size_t donor_count,
                MeshDesc *out, CarImportBank *bank, ExchangeError *err);
int ci_raw_mesh(const CarImportIn *in, int level, const MeshDesc *donor, const ShpiDescEntry *donor_bank, size_t donor_count,
                MeshDesc *out, CarImportBank *bank, ExchangeError *err);

/* banks (car_import_bank.c): `entry` of the donor kept as it is, no tail, no gap */
int ci_bank_keep(CarImportBank *bank, const ShpiDescEntry *entry, ExchangeError *err);
/* a PNG fitted to the bank's !PAL (it must already be in the bank) as a bitmap named `name` */
int ci_bank_png(CarImportBank *bank, const char name[4], const uint8_t *png, size_t len, const CarImportIn *in, ExchangeError *err);
/* with the tyre frames in the bank: the inner disc and the wall across the axle ("circ", "shad") take the tyres' black */
int ci_bank_wheel_black(CarImportBank *bank, ExchangeError *err);
const ShpiDescEntry *ci_bank_find(const ShpiDescEntry *entries, size_t n, const char name[4]);
/* in->own_ramp (car_import_palette.c): !PAL and !xxx made from the pictures `obj`'s materials name in `pngs` and the bank's bitmaps (the tyres,
 * refitted); called before the pictures are added, so that they are fitted to it */
int ci_bank_own_palette(CarImportBank *bank, const CarImportIn *in, const ObjModel *obj, const FileSet *pngs, const FileSet *more,
                        ExchangeError *err);
/* With CarImportIn.wheel_png (car_import_wheels.c): the four tyre frames as `size` x `size` PNGs named tyr1..tyr4 in `out`; */
int ci_wheel_pictures(const CarImportIn *in, int size, FileSet *out, ExchangeError *err);
/* and the donor's dark disc by each wheel and wall across each axle, laid on the mesh's four wheels (`first`, `count`: each
 * wheel's vertices) as the donor has them by its own; their bitmaps (`circ`, `shad`) are in the bank already. `group` is per
 * polygon, `donor_group` per donor polygon (GROUP_NAMES index). A donor without them adds nothing. */
int ci_wheel_backs(const MeshDesc *donor, const uint8_t *donor_group, const uint32_t first[4], const uint32_t count[4],
                   MeshDesc *out, uint8_t **group, ExchangeError *err);
/* the bank's palette entries first (!PAL, then !xxx on the high bank), as the race needs them */
int ci_bank_start(CarImportBank *bank, int level, const ShpiDescEntry *donor_bank, size_t donor_count, ExchangeError *err);

#endif
