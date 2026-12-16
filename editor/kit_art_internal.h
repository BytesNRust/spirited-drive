/* What kit_art.c (the banks, their tables and replacing pictures) and kit_art_add.c (adding and removing textures) share; nothing else includes it. */
#ifndef TNFS_EDITOR_KIT_ART_INTERNAL_H
#define TNFS_EDITOR_KIT_ART_INTERNAL_H
#include "kit_art.h"
#include "formats/resource_exchange.h"

enum { TSV_NAME = 1, TSV_LABEL = 2, TSV_TYPE = 3, TSV_BLOCK = 4, TSV_WIDTH = 5, TSV_HEIGHT = 6, TSV_MISC = 7, TSV_FILE = 11, TSV_TAIL = 12 };
/* A FAM's containers of picture banks, as the kit's folders */
static const char TERRAIN[] = "c0", SCENERY[] = "c1";
enum { ROAD_GROUPS = 48, LETTERS = 3 };   /* game/race/track_art.h: a road texture slot is 3 x group + letter */

int kit_art_fits(int n, size_t cap);
/* 1 when `part` is a part of the kit that holds pictures */
int kit_art_is_bank(int part);
int kit_art_bank_dir(const char *kit, int stage, int part, char *out, size_t cap);
/* The tables and pictures the bank was made with: the export of its base file */
int kit_art_made_with(const char *kit, int stage, int part, FileSet *out, ExchangeError *err);
int kit_art_is_picture(const char *name);
/* The row of entries.tsv `text` whose file is `file`: its start and length (no newline). 0 when there is none. */
int kit_art_find_row(const char *text, size_t len, const char *file, size_t *at, size_t *n);
/* The `col`th column (from 0) of the row */
int kit_art_column(const char *row, size_t n, int col, size_t *at, size_t *len);
/* The next row of a table (comment and empty lines skipped) from `*i`: its start, `*n` its length. NULL at the end. */
const char *kit_art_next_row(const char *text, size_t len, size_t *i, size_t *n);
/* column `col` of the row as text; "" when the row is short */
const char *kit_art_cell(const char *row, size_t n, int col, char *out, size_t cap);
int kit_art_number(const char *row, size_t n, int col);
/* The banks of `container` in the kit's folder: c1/c0, c1/c1... each with its table */
int kit_art_banks_in(const char *kit, int stage, int part, const char *container);
int kit_art_scenery_banks(const char *kit, int stage, int part);
/* The pictures the banks of `container` list that the kit was not made with, one at a time: `bank` and `at` are the walk's place (start 0) */
int kit_art_next_added(const char *kit, int stage, int part, const char *container, const FileSet *made, int *bank, size_t *at, char name[KIT_ART_NAME]);
/* The bank's entries.tsv beside the picture `name` */
int kit_art_table_path(const char *kit, int stage, int part, const char *name, char *out, size_t cap, char *dir_name, size_t dir_cap);
/* `row` with the size w x h and an automatic block size (malloc'd) */
char *kit_art_sized_row(const char *row, size_t n, int w, int h);
/* The PNG `source` at w x h in `palette`'s colours, as an indexed PNG (malloc'd) */
int kit_art_fitted_png(const uint8_t *source, size_t source_n, const uint8_t *palette, int w, int h, uint8_t **out, size_t *out_n, ExchangeError *err);
int kit_art_remove_added(const char *kit, int stage, const FileSet *made, const char *name, ExchangeError *err);
/* The added road texture that `name` is a picture of, out of every bank */
int kit_art_remove_added_road(const char *kit, int stage, const char *name, ExchangeError *err);

#endif
