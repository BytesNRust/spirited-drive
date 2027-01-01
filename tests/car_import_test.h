/* What the files of test_car_import share. */
#ifndef TNFS_TESTS_CAR_IMPORT_TEST_H
#define TNFS_TESTS_CAR_IMPORT_TEST_H

#include "formats/car_import.h"
#include "formats/car_import_internal.h"
#include "formats/car_piece.h"
#include "formats/car_resize.h"
#include "formats/car_texture_add.h"
#include "formats/cfm_build.h"
#include "formats/chunk.h"
#include "formats/mesh.h"
#include "formats/mesh_exchange.h"
#include "formats/obj_read.h"
#include "formats/pdn.h"
#include "formats/png.h"
#include "test.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { char *data; size_t len, cap; } Buf;

void put(Buf *b, const char *format, ...);

void box(Buf *b, int *v, double x0, double x1, double y0, double y1, double z0, double z1);

void wheel(Buf *b, int *v, const char *name, double x0, double x1, double z);

char *car_obj(int extra, int no_fr, int twins);

extern const char CAR_MTL[];

uint8_t *read_cd(const char *file, size_t *size);

void add_png(FileSet *set, const char *name, int w, int h, uint8_t r, uint8_t g, uint8_t b, uint8_t alpha);

extern int made_notes;
void count_note(void *ctx, const char *text);

CarImportIn input(const uint8_t *donor, size_t donor_len, const ObjModel *high, const FileSet *pngs);

/* the donor's mesh and bank of level 0 */
typedef struct { MeshDesc mesh; ShpiDescEntry bank[64]; size_t bank_n; } Donor;

int donor_of(const uint8_t *cfm, size_t size, Donor *d);

int group_index(const MeshDesc *d, const char *name);

void check_mesh(const MeshDesc *m, uint32_t obj_vertices);

void check_modes(const MeshDesc *m);

void check_piece(const uint8_t *cfm, size_t len, const int32_t half[3]);

/* a level's bank of a CFM (0 high, 1 low) */
size_t bank_of(const uint8_t *cfm, size_t len, int level, ShpiDescEntry *bank);
const ShpiDescEntry *entry_named(const ShpiDescEntry *bank, size_t n, const char *name);
/* how far (6 bits a channel) the colour of texel `k` of `bitmap` through `pal` (6-bit 0x22 or 8-bit 0x24) is from r g b */
int off(const ShpiDescEntry *pal, const ShpiDescEntry *bitmap, size_t k, int r, int g, int b);

/* the tests main() runs, by file */
void test_exporter_obj(const uint8_t *donor, size_t n, const FileSet *pngs);
void test_obj(const uint8_t *donor, size_t donor_len, const FileSet *pngs);
void test_uvs_inside(const uint8_t *donor, size_t donor_len, const FileSet *pngs);
void refused_obj(const uint8_t *donor, size_t n, const FileSet *pngs, int extra, int no_fr, const char *word);
void test_twins(const uint8_t *donor, size_t n, const FileSet *pngs);
void test_raw(const uint8_t *donor, size_t n);
void test_blender(const uint8_t *donor, size_t n);
void test_raw_keeps_the_banks(const uint8_t *viper, size_t viper_len);
void test_raw_keeps_a_resize(const uint8_t *viper, size_t viper_len);
void test_raw_takes_an_added_bitmap(const uint8_t *viper, size_t viper_len);
void test_own_palette(const uint8_t *donor, size_t donor_len, const FileSet *pngs);
void test_wheel_backs_black(const uint8_t *donor, size_t donor_len, const FileSet *pngs);
void test_wheel_picture(const uint8_t *donor, size_t donor_len, const FileSet *pngs);
void test_stretch(const uint8_t *donor, size_t donor_len, const FileSet *pngs);
void test_own_palette_wild_donor(const uint8_t *donor, size_t donor_len, const FileSet *pngs);
void test_popup(const uint8_t *donor, size_t donor_len, const FileSet *pngs);

/* each file counts its own checks: it adds them to the run's */
void car_import_fixtures_tally(int *checks, int *failures);
void car_import_obj_tally(int *checks, int *failures);
void car_import_raw_tally(int *checks, int *failures);
void car_import_paint_tally(int *checks, int *failures);

#endif
