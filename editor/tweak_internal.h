/* What tweak.c and tweak_skip.c share and tweak.h does not offer. */
#ifndef TNFS_TRACK_EDITOR_TWEAK_INTERNAL_H
#define TNFS_TRACK_EDITOR_TWEAK_INTERNAL_H

#include "tweak.h"

enum { PATH = 4096, LINE = 1024 };

/* the card's lines a tweak carries as files of their own, <sub>/<STEM>.txt with `key`=value */
typedef struct {
    const char *sub, *key;
    int (*read)(const char *path, char *out, size_t cap);
} CarFile;
enum { CAR_FILES = 2 };
extern const CarFile TWEAK_CAR_FILE[CAR_FILES];

int tweak_say(char *why, size_t cap, const char *fmt, const char *a, const char *b);
int tweak_has_extension(const char *name, const char *ext);
int tweak_write_text(const char *path, const char *text);
char *tweak_read_text(const char *path);
/* core/formats/car_paint.c beside the repo's data/ */
void tweak_table_path(const char *repo_data, char *out, size_t cap);
/* marks the items of `s` the repo has changes of its own in (tweak_skip.c) */
void tweak_mark_own(const char *dir, const char *repo_data, TweakStatus *s);
int tweak_copy_one(const char *from, const char *to);

#endif
