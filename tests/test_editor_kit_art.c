/* The pictures of a track kit (editor/kit_art.h): the banks of a stage, which pictures differ from the kit's base, and putting one back.
 * usage: test_editor_kit_art KIT RED.png   (a kit as tnfs-studio track kit made it, and any other PNG: tests/editor_kit_art.sh)
 *        test_editor_kit_art --add KIT RED.png single|many   (adds pictures and takes them out again; the stage's scenery banks)
 *        test_editor_kit_art --keep KIT RED.png   (adds one picture and leaves it, printing its bank folder)
 *        test_editor_kit_art --oversize KIT   (stage 1's pictures at the largest size)
 *        test_editor_kit_art --size FAM NAME   (prints the size of a picture of a built FAM)
 *        test_editor_kit_art --paint-psd FILE   (writes a mask PSD with one painted texel, for the script) */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "formats/png.h"
#include "formats/resource_exchange.h"
#include "kit_art.h"
#include "kit_road.h"
#include "kit_unsaved.h"
#include "psd_fixture.h"

static int g_fail;
#define CHECK(c, ...) do { if (!(c)) { ++g_fail; fprintf(stderr, "FAIL line %d: ", __LINE__); fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); } } while (0)

static long size_of(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL) return -1;
    fseek(f, 0, SEEK_END);
    const long n = ftell(f);
    fclose(f);
    return n;
}

static uint8_t *read_all(const char *path, size_t *n)
{
    const long size = size_of(path);
    FILE *f = size >= 0 ? fopen(path, "rb") : NULL;
    uint8_t *data = f != NULL ? malloc((size_t)size + 1) : NULL;
    *n = data != NULL ? fread(data, 1, (size_t)size, f) : 0;
    if (data != NULL) data[*n] = '\0';
    if (f != NULL) fclose(f);
    return data;
}

/* 1 when the PNG `path` is w x h and indexed */
static int picture_is(const char *path, uint32_t w, uint32_t h)
{
    size_t n = 0;
    uint8_t *data = read_all(path, &n);
    PngImage img = { 0 };
    const int ok = data != NULL && png_read(data, n, &img) == PNG_OK && img.indexed && img.width == w && img.height == h;
    png_free(img.pixels);
    free(data);
    return ok;
}

/* 1 when the entries.tsv beside `path` has a row for that file saying w x h and an automatic block size */
static int row_is(const char *path, int w, int h)
{
    char tsv[1024], want[64], file[128];
    const char *slash = strrchr(path, '/');
    snprintf(tsv, sizeof tsv, "%.*s/entries.tsv", (int)(slash - path), path);
    snprintf(want, sizeof want, "\tauto\t%d\t%d\t", w, h);
    snprintf(file, sizeof file, "\t%s\t", slash + 1);
    size_t n = 0;
    char *text = (char *)read_all(tsv, &n);
    int ok = 0;
    for (char *line = text != NULL ? strtok(text, "\n") : NULL; line != NULL; line = strtok(NULL, "\n"))
        if (strstr(line, file) != NULL) ok = strstr(line, want) != NULL;
    free(text);
    return ok;
}

static int same_file(const char *path, const uint8_t *was, size_t was_n)
{
    size_t n = 0;
    uint8_t *data = read_all(path, &n);
    const int ok = data != NULL && n == was_n && memcmp(data, was, n) == 0;
    free(data);
    return ok;
}

/* "WxH" of the picture `name` in the FAM `path`, as its export has it */
static int fam_size(const char *path, const char *name)
{
    size_t n = 0;
    uint8_t *data = read_all(path, &n);
    FileSet files;
    fileset_init(&files);
    ExchangeError err = { { 0 } };
    const int ok = data != NULL && resource_export(data, n, "x.fam", NULL, &files, &err);
    const SetFile *f = ok ? fileset_find(&files, name) : NULL;
    uint32_t w = 0, h = 0;
    if (f != NULL) png_size(f->data, f->size, &w, &h);
    if (f != NULL) printf("%ux%u\n", w, h);
    fileset_free(&files);
    free(data);
    return f != NULL ? 0 : 1;
}

/* every picture but the horizon of stage 1's first bank at the largest size: far past what the game reads of a FAM */
static int oversize(const char *kit)
{
    int parts[KIT_ART_BANKS];
    char why[200] = "";
    KitArt art;
    if (kit_art_banks(kit, 1, parts, KIT_ART_BANKS) == 0 || !kit_art_scan(kit, 1, parts[0], &art, why, sizeof why)) return 1;
    int ok = art.count > 1;
    for (int i = 0; ok && i < art.count; ++i)
        if (strstr(art.item[i].name, "horz") == NULL) ok = kit_art_set(kit, 1, parts[0], art.item[i].name, NULL, KIT_ART_SIDE, KIT_ART_SIDE, why, sizeof why);
    if (!ok) fprintf(stderr, "oversize: %s\n", why);
    kit_art_free(&art);
    return ok ? 0 : 1;
}

/* Resize and Replace (kit_art_set): the picture and its row in entries.tsv, then Revert */
static void sizes(const char *kit, int part, const char *name, const char *red)
{
    char why[200] = "", path[1024], tsv[1024];
    if (!kit_art_path(kit, 1, part, name, path, sizeof path)) { CHECK(0, "path of %s", name); return; }
    snprintf(tsv, sizeof tsv, "%.*s/entries.tsv", (int)(strrchr(path, '/') - path), path);
    size_t png_n = 0, tsv_n = 0, n = 0;
    uint8_t *png = read_all(path, &png_n), *table = read_all(tsv, &tsv_n);
    uint32_t w = 0, h = 0;
    CHECK(png != NULL && table != NULL && png_size(png, png_n, &w, &h) == PNG_OK, "%s as made", path);

    CHECK(kit_art_set(kit, 1, part, name, NULL, 64, 48, why, sizeof why), "resize: %s", why);
    CHECK(picture_is(path, 64, 48) && row_is(path, 64, 48), "64 x 48, picture and table");
    KitArt art;
    CHECK(kit_art_scan(kit, 1, part, &art, why, sizeof why) && art.changed == 1, "a resized picture is changed: %d %s", art.changed, why);
    kit_art_free(&art);

    CHECK(kit_art_set(kit, 1, part, name, red, 0, 0, why, sizeof why), "replace: %s", why);
    CHECK(picture_is(path, 64, 48), "replacing keeps the entry's size");
    CHECK(kit_art_set(kit, 1, part, name, red, 40, 40, why, sizeof why), "resize with a picture: %s", why);
    CHECK(picture_is(path, 40, 40) && row_is(path, 40, 40), "40 x 40");

    uint8_t *edited = read_all(path, &n);
    why[0] = '\0';
    CHECK(!kit_art_set(kit, 1, part, name, NULL, 0, 16, why, sizeof why) && why[0] != '\0', "a height alone is refused");
    CHECK(!kit_art_set(kit, 1, part, name, NULL, KIT_ART_SIDE + 1, 16, why, sizeof why), "a side past the limit");
    CHECK(!kit_art_set(kit, 1, part, name, tsv, 0, 0, why, sizeof why), "a file that is no PNG");
    CHECK(!kit_art_set(kit, 1, part, "no/such.png", NULL, 8, 8, why, sizeof why), "a picture the bank has not");
    CHECK(edited != NULL && same_file(path, edited, n), "a refusal writes nothing");
    free(edited);

    CHECK(kit_art_revert(kit, 1, part, name, why, sizeof why), "revert: %s", why);
    CHECK(same_file(path, png, png_n), "the picture is the kit's again");
    CHECK(same_file(tsv, table, tsv_n), "and its table");
    free(png);
    free(table);
}

/* a picture sized in one bank only is listed, with the sizes; the same size in every bank, or put back, is not */
static void size_notes(const char *kit, int part, const char *name)
{
    char why[200] = "", text[400];
    KitSizeNote notes[8];
    CHECK(kit_art_size_notes(kit, notes, 8) == 0, "a new kit has no size to warn of");
    CHECK(kit_art_set(kit, 1, part, name, NULL, 64, 48, why, sizeof why), "resize: %s", why);
    const int n = kit_art_size_notes(kit, notes, 8);
    CHECK(n == 1, "one picture sized in one bank: %d notes", n);
    if (n == 1) {
        CHECK(notes[0].stage == 1 && strcmp(notes[0].name, name) == 0 && notes[0].count >= 2, "the picture: stage %d %s, %d banks", notes[0].stage, notes[0].name, notes[0].count);
        kit_art_size_text(&notes[0], text, sizeof text);
        CHECK(strstr(text, name) != NULL && strstr(text, "64 x 48") != NULL && strstr(text, "Day (English)") != NULL && strstr(text, "Stage 1") != NULL, "the line: %s", text);
    }
    int banks[KIT_ART_BANKS];
    const int count = kit_art_banks(kit, 1, banks, KIT_ART_BANKS);
    for (int i = 0; i < count; ++i) CHECK(banks[i] == part || kit_art_set(kit, 1, banks[i], name, NULL, 64, 48, why, sizeof why), "resize the others: %s", why);
    CHECK(kit_art_size_notes(kit, notes, 8) == 0, "the same size in every bank: nothing to warn of");
    for (int i = 0; i < count; ++i) CHECK(kit_art_revert(kit, 1, banks[i], name, why, sizeof why), "revert: %s", why);
    CHECK(kit_art_size_notes(kit, notes, 8) == 0, "put back: nothing");
}

/* the horizon: replaced at its own size, never resized */
static void horizon(const char *kit, int part, const char *red)
{
    char why[200] = "", path[1024];
    KitArt art;
    if (!kit_art_scan(kit, 1, part, &art, why, sizeof why)) { CHECK(0, "scan: %s", why); return; }
    const char *name = NULL;
    for (int i = 0; i < art.count; ++i)
        if (strstr(art.item[i].name, "horz") != NULL) name = art.item[i].name;
    CHECK(name != NULL && kit_art_path(kit, 1, part, name, path, sizeof path), "the bank has a horizon");
    if (name != NULL) {
        size_t n = 0, was_n = 0;
        uint8_t *data = read_all(path, &was_n);
        uint32_t w = 0, h = 0;
        CHECK(data != NULL && png_size(data, was_n, &w, &h) == PNG_OK, "%s", path);
        why[0] = '\0';
        CHECK(!kit_art_set(kit, 1, part, name, NULL, 64, 64, why, sizeof why) && strstr(why, "horizon") != NULL, "a resized horizon is refused: %s", why);
        uint8_t *after = read_all(path, &n);
        CHECK(after != NULL && n == was_n && memcmp(after, data, n) == 0, "and nothing written");
        free(after);
        CHECK(kit_art_set(kit, 1, part, name, red, 0, 0, why, sizeof why), "replace the horizon: %s", why);
        CHECK(picture_is(path, w, h), "at its own size");
        CHECK(kit_art_revert(kit, 1, part, name, why, sizeof why) && same_file(path, data, was_n), "revert: %s", why);
        free(data);
    }
    kit_art_free(&art);
}

/* "In every bank" (kit_art_set_all): the same picture of each bank of the stage replaced or resized, and all or none */
static void in_every_bank(const char *kit, const char *red)
{
    char why[200] = "", path[1024], horz[KIT_ART_NAME] = "";
    int parts[KIT_ART_BANKS], took = 0;
    const int banks = kit_art_banks(kit, 1, parts, KIT_ART_BANKS);
    KitArt art;
    CHECK(banks >= 2 && kit_art_scan(kit, 1, parts[0], &art, why, sizeof why), "banks %d %s", banks, why);
    char name[KIT_ART_NAME];
    snprintf(name, sizeof name, "%s", art.item[1].name);
    for (int i = 0; i < art.count; ++i)
        if (strstr(art.item[i].name, "horz") != NULL) snprintf(horz, sizeof horz, "%s", art.item[i].name);
    kit_art_free(&art);

    CHECK(kit_art_set_all(kit, 1, name, NULL, 64, 48, &took, why, sizeof why) && took == banks, "resize in every bank: %d of %d %s", took, banks, why);
    for (int b = 0; b < banks; ++b) {
        CHECK(kit_art_path(kit, 1, parts[b], name, path, sizeof path) && picture_is(path, 64, 48) && row_is(path, 64, 48), "bank %d: 64 x 48, picture and table", b);
        CHECK(kit_art_scan(kit, 1, parts[b], &art, why, sizeof why) && art.changed == 1, "bank %d has it changed: %d", b, art.changed);
        kit_art_free(&art);
    }
    CHECK(kit_art_set_all(kit, 1, name, red, 0, 0, &took, why, sizeof why) && took == banks, "replace in every bank: %s", why);
    for (int b = 0; b < banks; ++b) CHECK(kit_art_path(kit, 1, parts[b], name, path, sizeof path) && picture_is(path, 64, 48), "bank %d keeps its size", b);
    for (int b = 0; b < banks; ++b) CHECK(kit_art_revert(kit, 1, parts[b], name, why, sizeof why), "revert bank %d: %s", b, why);

    /* the horizon refuses a size in the first bank that is asked: no bank changes */
    CHECK(horz[0] != '\0', "a horizon");
    size_t was_n = 0;
    uint8_t *was = NULL;
    CHECK(kit_art_path(kit, 1, parts[banks - 1], horz, path, sizeof path), "path");
    was = read_all(path, &was_n);
    CHECK(!kit_art_set_all(kit, 1, horz, NULL, 64, 64, &took, why, sizeof why) && took == 0 && strstr(why, "horizon") != NULL, "a resized horizon is refused: %s", why);
    CHECK(was != NULL && same_file(path, was, was_n), "and no bank is written");
    free(was);

    /* the last bank refuses (its table has lost the picture's row): the banks before it go back as they were */
    char first[1024], tsv[1024];
    CHECK(kit_art_path(kit, 1, parts[0], name, first, sizeof first) && kit_art_path(kit, 1, parts[banks - 1], name, path, sizeof path), "paths");
    snprintf(tsv, sizeof tsv, "%.*s/entries.tsv", (int)(strrchr(path, '/') - path), path);
    size_t table_n = 0, first_n = 0;
    uint8_t *table = read_all(tsv, &table_n), *first_was = read_all(first, &first_n);
    FILE *f = fopen(tsv, "wb");
    CHECK(table != NULL && first_was != NULL && f != NULL, "the tables");
    if (f != NULL) fputs("", f), fclose(f);
    CHECK(!kit_art_set_all(kit, 1, name, red, 0, 0, &took, why, sizeof why) && took == 0 && strstr(why, kit_art_bank_name(parts[banks - 1])) != NULL, "the last bank refuses: %s", why);
    CHECK(first_was != NULL && same_file(first, first_was, first_n), "and the first bank is as it was");
    f = fopen(tsv, "wb");
    if (f != NULL && table != NULL) fwrite(table, 1, table_n, f), fclose(f);
    free(table), free(first_was);
    CHECK(!kit_art_set_all(kit, 1, "no/such.png", NULL, 0, 0, &took, why, sizeof why) && took == 0, "a picture no bank has: %s", why);
}

static int exists(const char *kit, const char *rel)
{
    char path[1024];
    snprintf(path, sizeof path, "%s/%s", kit, rel);
    return size_of(path) >= 0;
}

/* the named row of stage 1's descriptors.tsv: its type and resource_id */
static int descriptor_is(const char *kit, int row, int type, int resource)
{
    char path[1024], want[32];
    snprintf(path, sizeof path, "%s/stage1/road/descriptors.tsv", kit);
    size_t n = 0;
    char *text = (char *)read_all(path, &n);
    int ok = 0;
    snprintf(want, sizeof want, "%d\t0\t%d\t%d\t%d\t", row, type, resource, resource);
    for (char *line = text != NULL ? strtok(text, "\n") : NULL; line != NULL; line = strtok(NULL, "\n"))
        if (strncmp(line, want, strlen(want)) == 0) ok = 1;
    free(text);
    return ok;
}

static const KitPicture *added_one(const KitArt *art, const char *folder)
{
    for (int i = 0; i < art->count; ++i)
        if (art->item[i].added && strncmp(art->item[i].name, folder, strlen(folder)) == 0) return &art->item[i];
    return NULL;
}

/* 1 when an object of stage 1 is of kind `kind` (scenery.tsv: row, node, descriptor...) */
static int placed(const char *kit, int kind)
{
    char path[1024], line[256];
    snprintf(path, sizeof path, "%s/stage1/road/scenery.tsv", kit);
    FILE *f = fopen(path, "r");
    int found = 0, row = 0, node = 0, descriptor = 0;
    while (f != NULL && fgets(line, sizeof line, f) != NULL)
        if (line[0] != '#' && sscanf(line, "%d %d %d", &row, &node, &descriptor) == 3 && descriptor == kind) found = 1;
    if (f != NULL) fclose(f);
    return found;
}

/* The table's line that holds `what` taken out */
static void strip(const char *table, const char *what)
{
    size_t n = 0;
    char *text = (char *)read_all(table, &n), *at = text != NULL ? strstr(text, what) : NULL;
    FILE *f = at != NULL ? fopen(table, "wb") : NULL;
    CHECK(f != NULL, "no line with a palette in %s", table);
    if (f != NULL) {
        while (at > text && at[-1] != '\n') --at;
        const char *end = strchr(at, '\n');
        fwrite(text, 1, (size_t)(at - text), f);
        if (end != NULL) fputs(end + 1, f);
        fclose(f);
    }
    free(text);
}

/* Row `row` of the descriptors made a board of texture `id`, which no bank has */
static void refer(const char *table, int row, int id)
{
    size_t n = 0;
    char *text = (char *)read_all(table, &n), want[16];
    snprintf(want, sizeof want, "\n%d\t", row);
    char *at = text != NULL ? strstr(text, want) : NULL, *end = at != NULL ? strchr(at + 1, '\n') : NULL;
    FILE *f = end != NULL ? fopen(table, "wb") : NULL;
    CHECK(f != NULL, "row %d of %s", row, table);
    if (f != NULL) {
        fwrite(text, 1, (size_t)(at - text), f);
        fprintf(f, "\n%d\t0\t4\t%d\t%d\t32768\t1\t32768\t1\t0\t3", row, id * 4, id * 4);
        fputs(end, f);
        fclose(f);
    }
    free(text);
}

/* `bank.tsv`'s size word made a number, as on the CD's banks whose word stops short of their length; `*was` (to free) gets the file */
static void short_word(const char *path, uint8_t **was, size_t *was_n)
{
    *was = read_all(path, was_n);
    char *text = (char *)*was, *at = text != NULL ? strstr(text, "size_word\tauto") : NULL;
    FILE *f = at != NULL ? fopen(path, "wb") : NULL;
    CHECK(f != NULL, "no size_word in %s", path);
    if (f != NULL) {
        fwrite(text, 1, (size_t)(at - text), f);
        fprintf(f, "size_word\t1%s", at + strlen("size_word\tauto"));
        fclose(f);
    }
}

/* "Add": a picture into every bank of the stage as a new scenery texture, a free descriptor made a board of it; Revert takes it out again.
 * `single`: the stage has one scenery bank (a circuit), which takes a new entry; otherwise each new texture is its own bank. */
static void add(const char *kit, const char *red, int single)
{
    char why[200] = "", table[1024], folder[32], rel[1024];
    snprintf(table, sizeof table, "%s/stage1/road/descriptors.tsv", kit);
    size_t kept_n = 0;
    uint8_t *kept = read_all(table, &kept_n);
    if (single) refer(table, 63, 1);
    char bare[1024];   /* as some of the CD's mirror banks: the first one has no palette of its own */
    snprintf(bare, sizeof bare, "%s/stage1/art/dusk/c1/c0/entries.tsv", kit);
    size_t bare_n = 0;
    uint8_t *first = read_all(bare, &bare_n);
    if (!single) strip(bare, "\t2170616c\t");   /* as some of the CD's tracks: a kind shows a texture the bank has not got */
    size_t table_n = 0;
    uint8_t *descriptors = read_all(table, &table_n);
    int parts[KIT_ART_BANKS];
    const int banks = kit_art_banks(kit, 1, parts, KIT_ART_BANKS);
    uint8_t *words[KIT_ART_BANKS][2] = { { NULL } };
    size_t words_n[KIT_ART_BANKS][2] = { { 0 } };
    for (int b = 0; b < banks; ++b)
        for (int c = 0; c < (single ? 1 : 2); ++c) {
            char bank[32], path[1024];
            snprintf(bank, sizeof bank, "c1/c%d/bank.tsv", c);
            CHECK(kit_art_path(kit, 1, parts[b], bank, path, sizeof path), "%s", bank);
            short_word(path, &words[b][c], &words_n[b][c]);
        }
    KitArt art;
    CHECK(kit_art_scan(kit, 1, parts[0], &art, why, sizeof why), "scan: %s", why);
    const int before = art.count;
    kit_art_free(&art);

    int id = -1, kind = -1;
    why[0] = '\0';
    CHECK(!kit_art_add(kit, 1, red, KIT_ART_SIDE + 1, 8, &id, &kind, why, sizeof why) && why[0] != '\0', "a side past the limit");
    CHECK(!kit_art_add(kit, 1, table, 0, 0, &id, &kind, why, sizeof why), "a file that is no PNG");
    CHECK(kit_art_add(kit, 1, red, 0, 0, &id, &kind, why, sizeof why), "add: %s", why);
    CHECK(id == 2 && kind >= 0 && !placed(kit, kind), "texture %d, kind %d", id, kind);
    CHECK(descriptor_is(kit, kind, 4, id * 4), "row %d is a board of texture %d", kind, id);
    snprintf(folder, sizeof folder, "c1/c%d/", single ? 0 : id);
    CHECK(kit_art_scan(kit, 1, parts[0], &art, why, sizeof why) && art.count == before + 1 && art.changed == 1, "one more picture: %d, was %d, changed %d %s",
          art.count, before, art.changed, why);
    const KitPicture *p = added_one(&art, folder);
    CHECK(p != NULL, "it is listed as added, in %s", folder);
    if (!single) {
        char list[1024];
        snprintf(list, sizeof list, "%s/stage1/art/dusk/c1/c%d/entries.tsv", kit, id);
        size_t list_size = 0;
        char *rows = (char *)read_all(list, &list_size);
        CHECK(rows != NULL && strstr(rows, "\t2170616c\t") != NULL, "the new bank has a palette: %s", list);
        free(rows);
        FILE *again = fopen(bare, "wb");
        CHECK(again != NULL && first != NULL && fwrite(first, 1, bare_n, again) == bare_n, "%s as it was", bare);
        if (again != NULL) fclose(again);
    }
    free(first);
    char name[KIT_ART_NAME] = "";
    if (p != NULL) snprintf(name, sizeof name, "%s", p->name);
    kit_art_free(&art);
    for (int b = 0; b < banks; ++b) {
        char path[1024];
        CHECK(kit_art_path(kit, 1, parts[b], name, path, sizeof path) && picture_is(path, 32, 32), "bank %d has it: %s", b, path);
        char bank[32];
        size_t bank_size = 0;
        snprintf(bank, sizeof bank, "c1/c%d/bank.tsv", single ? 0 : id);
        CHECK(kit_art_path(kit, 1, parts[b], bank, path, sizeof path), "%s", bank);
        char *word = (char *)read_all(path, &bank_size);
        CHECK(word != NULL && strstr(word, "size_word\tauto") != NULL, "a bank that grew takes its own length: %s", path);
        free(word);
    }
    /* taken out after a Save: Discard brings it back */
    kit_unsaved_save(kit);
    CHECK(kit_art_revert(kit, 1, parts[0], name, why, sizeof why), "take it out: %s", why);
    CHECK(kit_unsaved_pending(kit), "the removal is not noted as unsaved");
    CHECK(kit_unsaved_discard(kit), "discard");
    for (int b = 0; b < banks; ++b) {
        char path[1024];
        CHECK(kit_art_path(kit, 1, parts[b], name, path, sizeof path) && picture_is(path, 32, 32), "Discard did not bring back %s", path);
    }
    CHECK(kit_art_set(kit, 1, parts[0], name, NULL, 16, 24, why, sizeof why), "resize an added one: %s", why);
    char path[1024];
    CHECK(kit_art_path(kit, 1, parts[0], name, path, sizeof path) && picture_is(path, 16, 24) && row_is(path, 16, 24), "16 x 24");

    int second = -1, second_kind = -1;
    CHECK(kit_art_add(kit, 1, red, 8, 16, &second, &second_kind, why, sizeof why), "add a second: %s", why);
    CHECK(second == id + 1 && second_kind != kind && second_kind >= 0 && !placed(kit, second_kind), "texture %d, kind %d", second, second_kind);
    why[0] = '\0';
    CHECK(!kit_art_revert(kit, 1, parts[0], name, why, sizeof why) && strstr(why, "later") != NULL, "the first may not go before the second: %s", why);
    CHECK(kit_art_scan(kit, 1, parts[0], &art, why, sizeof why) && art.count == before + 2, "both listed: %s", why);
    char newest[KIT_ART_NAME] = "";
    for (int i = 0; i < art.count; ++i)
        if (art.item[i].added && strcmp(art.item[i].name, name) != 0) snprintf(newest, sizeof newest, "%s", art.item[i].name);
    kit_art_free(&art);
    CHECK(kit_art_revert(kit, 1, parts[0], newest, why, sizeof why), "take the second out: %s", why);

    /* an object of the new kind keeps the picture in */
    snprintf(rel, sizeof rel, "%s/stage1/road/scenery.tsv", kit);
    size_t list_n = 0;
    uint8_t *list = read_all(rel, &list_n);
    FILE *f = fopen(rel, "ab");
    CHECK(f != NULL && list != NULL, "open %s", rel);
    if (f != NULL) fprintf(f, "0\t4\t%d\t0\t0\t0\t0\t0\n", kind), fclose(f);
    why[0] = '\0';
    CHECK(!kit_art_revert(kit, 1, parts[0], name, why, sizeof why) && strstr(why, "object") != NULL, "an object uses it: %s", why);
    f = fopen(rel, "wb");
    if (f != NULL) fwrite(list, 1, list_n, f), fclose(f);
    free(list);

    CHECK(kit_art_revert(kit, 1, parts[0], name, why, sizeof why), "take it out: %s", why);
    CHECK(kit_art_scan(kit, 1, parts[0], &art, why, sizeof why) && art.count == before && art.changed == 0, "as made: %d pictures, %d changed %s",
          art.count, art.changed, why);
    kit_art_free(&art);
    CHECK(same_file(table, descriptors, table_n), "the descriptors are the kit's again");
    if (!single) CHECK(!exists(kit, "stage1/art/day-english/c1/c2/entries.tsv"), "no bank left behind");
    free(descriptors);
    snprintf(rel, sizeof rel, "stage1/art/dusk/%s", name);
    CHECK(!exists(kit, rel), "gone from every bank: %s", rel);
    for (int b = 0; b < banks; ++b)
        for (int c = 0; c < (single ? 1 : 2); ++c) {
            char bank[32], path[1024];
            snprintf(bank, sizeof bank, "c1/c%d/bank.tsv", c);
            FILE *old = words[b][c] != NULL && kit_art_path(kit, 1, parts[b], bank, path, sizeof path) ? fopen(path, "wb") : NULL;
            if (old != NULL) fwrite(words[b][c], 1, words_n[b][c], old), fclose(old);
            free(words[b][c]);
        }
    FILE *back = fopen(table, "wb");
    CHECK(back != NULL && kept != NULL && fwrite(kept, 1, kept_n, back) == kept_n, "%s as the fixture made it", table);
    if (back != NULL) fclose(back);
    free(kept);
}

/* A single bank where the second added picture gets a lower id than the first (the first took over a kind that named a texture the
 * bank does not have): the rows stay numbered, so only the last added one goes first */
static void lower_id(const char *kit, const char *red)
{
    char why[200] = "", table[1024];
    snprintf(table, sizeof table, "%s/stage1/road/descriptors.tsv", kit);
    size_t kept_n = 0;
    uint8_t *kept = read_all(table, &kept_n);
    int id = -1, kind = -1, second = -1, second_kind = -1;
    CHECK(kit_art_add(kit, 1, red, 0, 0, &id, &kind, why, sizeof why), "add: %s", why);
    int parts[KIT_ART_BANKS];
    CHECK(kit_art_banks(kit, 1, parts, KIT_ART_BANKS) > 0, "banks");
    KitArt art;
    CHECK(kit_art_scan(kit, 1, parts[0], &art, why, sizeof why), "scan: %s", why);
    char first[KIT_ART_NAME] = "", last[KIT_ART_NAME] = "";
    const KitPicture *p = added_one(&art, "c1/c0/");
    if (p != NULL) snprintf(first, sizeof first, "%s", p->name);
    kit_art_free(&art);
    CHECK(p != NULL && kit_art_revert(kit, 1, parts[0], first, why, sizeof why), "out again: %s", why);
    refer(table, kind, id);
    CHECK(kit_art_add(kit, 1, red, 0, 0, &id, &kind, why, sizeof why), "add: %s", why);
    CHECK(kit_art_add(kit, 1, red, 0, 0, &second, &second_kind, why, sizeof why) && second < id, "a second one with a lower id: %d, the first %d %s", second, id, why);
    CHECK(kit_art_scan(kit, 1, parts[0], &art, why, sizeof why), "scan: %s", why);
    first[0] = '\0';
    for (int i = 0; i < art.count; ++i)
        if (art.item[i].added) snprintf(first[0] == '\0' ? first : last, KIT_ART_NAME, "%s", art.item[i].name);
    kit_art_free(&art);
    why[0] = '\0';
    CHECK(!kit_art_revert(kit, 1, parts[0], first, why, sizeof why) && strstr(why, "later") != NULL, "not the last row: %s", why);
    CHECK(kit_art_revert(kit, 1, parts[0], last, why, sizeof why), "the last added: %s", why);
    CHECK(kit_art_revert(kit, 1, parts[0], first, why, sizeof why), "then the first: %s", why);
    CHECK(kit_art_scan(kit, 1, parts[0], &art, why, sizeof why) && art.changed == 0, "as made: %d changed %s", art.changed, why);
    kit_art_free(&art);
    FILE *back = fopen(table, "wb");
    CHECK(back != NULL && kept != NULL && fwrite(kept, 1, kept_n, back) == kept_n, "%s as it was", table);
    if (back != NULL) fclose(back);
    free(kept);
}

static int paint_psd(const char *path)
{
    static const uint8_t PAINT[16] = { 255, 255, 255, 255 };
    FxLayer l[1] = { { "mask", NULL, 0, 0, 0, 4, 1, PAINT, 0, 1, 0 } };
    FxBuf psd = fx_psd(4, 1, l, 1, 8, 3, 1);
    FILE *f = fopen(path, "wb");
    const int ok = f != NULL && fwrite(psd.p, 1, psd.n, f) == psd.n;
    if (f != NULL) fclose(f);
    free(psd.p);
    return ok ? 0 : 1;
}

/* the pictures of stage 1's first bank below `folder`, the first one's name into `name`; returns how many, `added` how many of them are */
static int pictures_in(const char *kit, int part, const char *folder, char *name, int *added)
{
    char why[200] = "";
    KitArt art;
    CHECK(kit_art_scan(kit, 1, part, &art, why, sizeof why), "scan: %s", why);
    int n = 0;
    *added = 0;
    for (int i = 0; i < art.count; ++i)
        if (strncmp(art.item[i].name, folder, strlen(folder)) == 0) {
            if (n++ == 0 && name != NULL) snprintf(name, KIT_ART_NAME, "%s", art.item[i].name);
            *added += art.item[i].added;
        }
    kit_art_free(&art);
    return n;
}

/* "Add road texture": a new texture group, id 11 after the fixture's 11, in every bank of the stage: the picked group's pictures, at their
 * sizes, from one PNG. The road can name it; it goes out again when no segment does. */
static void add_road(const char *kit, const char *red)
{
    char why[200] = "", like[KIT_ART_NAME] = "", made[KIT_ART_NAME] = "", path[1024], from[1024];
    int parts[KIT_ART_BANKS], added = 0, id = -1;
    const int banks = kit_art_banks(kit, 1, parts, KIT_ART_BANKS);
    const int group = pictures_in(kit, parts[0], "c0/c1/", like, &added);
    CHECK(group > 0 && added == 0, "the fixture's group 1: %d pictures, %d added", group, added);

    CHECK(!kit_art_add_road(kit, 1, "c1/c0/no.png", red, &id, why, sizeof why) && why[0] != '\0', "a scenery picture is no road texture");
    CHECK(!kit_art_add_road(kit, 1, "c0/c40/no.png", red, &id, why, sizeof why), "a group the stage has not got");
    snprintf(path, sizeof path, "%s/stage1/road/descriptors.tsv", kit);
    CHECK(!kit_art_add_road(kit, 1, like, path, &id, why, sizeof why), "a file that is no PNG");
    CHECK(pictures_in(kit, parts[0], "c0/c11/", NULL, &added) == 0, "a refusal writes nothing");

    CHECK(kit_art_add_road(kit, 1, like, red, &id, why, sizeof why), "add: %s", why);
    CHECK(id == 11, "the new group is %d", id);
    for (int b = 0; b < banks; ++b) {
        CHECK(pictures_in(kit, parts[b], "c0/c11/", made, &added) == group && added == group, "bank %d: %d new pictures of %d", parts[b], added, group);
        CHECK(kit_art_path(kit, 1, parts[b], like, from, sizeof from) && kit_art_path(kit, 1, parts[b], made, path, sizeof path), "paths");
        size_t n = 0, size = 0;
        uint8_t *was = read_all(from, &size), *now = read_all(path, &n);
        PngImage a = { 0 }, c = { 0 };
        CHECK(was != NULL && now != NULL && png_read(was, size, &a) == PNG_OK && png_read(now, n, &c) == PNG_OK && c.indexed && a.width == c.width && a.height == c.height,
              "%s: not the size of %s", made, like);
        CHECK(n != size || memcmp(was, now, n) != 0, "%s: still the picture it was made like", made);
        png_free(a.pixels), png_free(c.pixels);
        free(was), free(now);
    }

    /* taken out after a Save: Discard brings it back */
    kit_unsaved_save(kit);
    CHECK(kit_art_revert(kit, 1, parts[0], made, why, sizeof why), "take it out: %s", why);
    CHECK(kit_unsaved_pending(kit), "the removal is not noted as unsaved");
    CHECK(kit_unsaved_discard(kit), "discard");
    for (int b = 0; b < banks; ++b) CHECK(pictures_in(kit, parts[b], "c0/c11/", NULL, &added) == group, "bank %d: Discard did not bring the group back", parts[b]);
    /* added and then discarded: no empty folder is left to count as a group */
    CHECK(kit_art_revert(kit, 1, parts[0], made, why, sizeof why), "take it out again: %s", why);
    kit_unsaved_save(kit);
    CHECK(kit_art_add_road(kit, 1, like, red, &id, why, sizeof why) && id == 11, "add again: %d %s", id, why);
    CHECK(kit_unsaved_discard(kit), "discard the add");
    for (int b = 0; b < banks; ++b) CHECK(kit_art_path(kit, 1, parts[b], "c0/c11", path, sizeof path) && size_of(path) < 0, "%s is left", path);
    CHECK(kit_art_add_road(kit, 1, like, red, &id, why, sizeof why) && id == 11, "add once more: %d %s", id, why);
    kit_unsaved_save(kit);

    KitRoadHistory history = { 0 };
    CHECK(kit_road_set(kit, 1, KIT_ROAD_TEXTURE, 0, 3, 11 * 3, &history, why, sizeof why), "the road takes 11A: %s", why);
    CHECK(!kit_art_revert(kit, 1, parts[0], made, why, sizeof why) && strstr(why, "road") != NULL, "a texture the road shows stays: %s", why);
    CHECK(kit_road_step(&history, 0, why, sizeof why), "undo: %s", why);
    kit_road_history_free(&history);

    int second = -1;
    CHECK(kit_art_add_road(kit, 1, like, red, &second, why, sizeof why) && second == 12, "a second one: %d %s", second, why);
    CHECK(!kit_art_revert(kit, 1, parts[0], made, why, sizeof why), "the one added before it waits");
    CHECK(pictures_in(kit, parts[0], "c0/c12/", like, &added) == group, "the second");
    CHECK(kit_art_revert(kit, 1, parts[0], like, why, sizeof why), "take the second out: %s", why);
    CHECK(kit_art_revert(kit, 1, parts[0], made, why, sizeof why), "take the first out: %s", why);
    for (int b = 0; b < banks; ++b) {
        CHECK(pictures_in(kit, parts[b], "c0/c11/", NULL, &added) == 0, "bank %d keeps the group", parts[b]);
        CHECK(kit_art_path(kit, 1, parts[b], "c0/c11", path, sizeof path) && size_of(path) < 0, "%s is left", path);
    }
}

/* a road texture that would take a bank past the game's 1.4 MB file (after --oversize) is refused with the sizes, and writes nothing */
static void add_road_full(const char *kit, const char *red)
{
    char why[200] = "", like[KIT_ART_NAME] = "";
    int parts[KIT_ART_BANKS], added = 0, id = -1;
    kit_art_banks(kit, 1, parts, KIT_ART_BANKS);
    CHECK(pictures_in(kit, parts[0], "c0/c1/", like, &added) > 0, "a road picture");
    const int road_pictures = pictures_in(kit, parts[0], "c0/", NULL, &added);
    CHECK(!kit_art_add_road(kit, 1, like, red, &id, why, sizeof why), "a full bank takes no texture");
    CHECK(strstr(why, "needs") != NULL && strstr(why, "KB left") != NULL, "the refusal says the sizes: %s", why);
    CHECK(pictures_in(kit, parts[0], "c0/", NULL, &added) == road_pictures, "a refusal writes nothing: %d road pictures, were %d", pictures_in(kit, parts[0], "c0/", NULL, &added), road_pictures);
}

int main(int argc, char **argv)
{
    if (argc == 4 && strcmp(argv[1], "--add-road-full") == 0) {
        add_road_full(argv[2], argv[3]);
        if (g_fail != 0) return fprintf(stderr, "%d failure(s)\n", g_fail), 1;
        return 0;
    }
    if (argc == 4 && strcmp(argv[1], "--add-road") == 0) {
        add_road(argv[2], argv[3]);
        if (g_fail != 0) return fprintf(stderr, "%d failure(s)\n", g_fail), 1;
        return 0;
    }
    if (argc == 4 && strcmp(argv[1], "--keep-road") == 0) {   /* one road texture like stage 1's group 1, for the build */
        char why[200] = "", like[KIT_ART_NAME] = "";
        int parts[KIT_ART_BANKS], added = 0, id = -1;
        kit_art_banks(argv[2], 1, parts, KIT_ART_BANKS);
        if (pictures_in(argv[2], parts[0], "c0/c1/", like, &added) == 0 || !kit_art_add_road(argv[2], 1, like, argv[3], &id, why, sizeof why))
            return fprintf(stderr, "add road: %s\n", why), 1;
        printf("%s\n", like + strlen("c0/c1/"));
        return 0;
    }
    if (argc == 5 && strcmp(argv[1], "--add") == 0) {
        add(argv[2], argv[3], strcmp(argv[4], "single") == 0);
        if (strcmp(argv[4], "single") == 0) lower_id(argv[2], argv[3]);
        if (g_fail != 0) return fprintf(stderr, "%d failure(s)\n", g_fail), 1;
        return 0;
    }
    if (argc == 4 && strcmp(argv[1], "--keep") == 0) {
        char why[200] = "";
        int id = -1, kind = -1;
        if (!kit_art_add(argv[2], 1, argv[3], 40, 48, &id, &kind, why, sizeof why)) return fprintf(stderr, "add: %s\n", why), 1;
        printf("%d\n", id);
        return 0;
    }
    if (argc == 3 && strcmp(argv[1], "--paint-psd") == 0) return paint_psd(argv[2]);
    if (argc == 4 && strcmp(argv[1], "--size") == 0) return fam_size(argv[2], argv[3]);
    if (argc == 3 && strcmp(argv[1], "--oversize") == 0) return oversize(argv[2]);
    if (argc != 3) return fprintf(stderr, "usage: test_editor_kit_art KIT RED.png\n"), 2;
    const char *kit = argv[1];
    char why[200] = "", path[1024], other[1024];

    CHECK(kit_art_stages(kit) == 2, "stages %d", kit_art_stages(kit));
    int parts[KIT_ART_BANKS];
    const int banks = kit_art_banks(kit, 1, parts, KIT_ART_BANKS);
    CHECK(banks == 3, "Day English, Day German, Dusk: %d", banks);
    CHECK(strcmp(kit_art_bank_name(parts[0]), "Day (English)") == 0 && strcmp(kit_art_bank_name(parts[2]), "Dawn and dusk") == 0, "names \"%s\" \"%s\"",
          kit_art_bank_name(parts[0]), kit_art_bank_name(parts[2]));
    CHECK(kit_art_bank_name(0)[0] == '\0', "the road is no bank");
    CHECK(kit_art_banks(kit, 3, parts, KIT_ART_BANKS) == 0, "no third stage");

    kit_art_banks(kit, 1, parts, KIT_ART_BANKS);
    KitArt art;
    CHECK(kit_art_scan(kit, 1, parts[0], &art, why, sizeof why), "scan: %s", why);
    CHECK(art.count > 10 && art.changed == 0, "a new kit: %d pictures, %d changed", art.count, art.changed);
    for (int i = 1; i < art.count; ++i) CHECK(strcmp(art.item[i - 1].name, art.item[i].name) < 0, "by name: %s before %s", art.item[i - 1].name, art.item[i].name);
    if (art.count < 2) return 1;
    char name[KIT_ART_NAME];
    snprintf(name, sizeof name, "%s", art.item[1].name);
    CHECK(kit_art_path(kit, 1, parts[0], name, path, sizeof path), "path of %s", name);
    CHECK(!kit_art_path(kit, 1, parts[0], "../../light.txt", other, sizeof other), "a name may not leave the bank");
    const long made = size_of(path);
    CHECK(made > 0, "the picture is a file: %s", path);
    kit_art_free(&art);

    FILE *f = fopen(path, "ab");
    CHECK(f != NULL, "open %s", path);
    if (f != NULL) fputs("painted", f), fclose(f);
    CHECK(kit_art_scan(kit, 1, parts[0], &art, why, sizeof why), "scan: %s", why);
    CHECK(art.changed == 1 && art.count > 1 && art.item[1].changed && !art.item[0].changed, "the painted one alone: %d", art.changed);
    kit_art_free(&art);

    CHECK(remove(path) == 0, "remove");
    CHECK(kit_art_scan(kit, 1, parts[0], &art, why, sizeof why) && art.changed == 1, "a deleted picture is listed and changed: %d %s", art.changed, why);
    kit_art_free(&art);

    CHECK(kit_art_revert(kit, 1, parts[0], name, why, sizeof why), "revert: %s", why);
    CHECK(size_of(path) == made, "the picture is the kit's again: %ld, was %ld", size_of(path), made);
    CHECK(kit_art_scan(kit, 1, parts[0], &art, why, sizeof why) && art.changed == 0, "nothing changed: %d %s", art.changed, why);
    kit_art_free(&art);

    sizes(kit, parts[0], name, argv[2]);
    size_notes(kit, parts[0], name);
    horizon(kit, parts[0], argv[2]);
    in_every_bank(kit, argv[2]);

    why[0] = '\0';
    CHECK(!kit_art_revert(kit, 1, parts[0], "no/such.png", why, sizeof why) && why[0] != '\0', "a picture the base has not is refused");
    CHECK(!kit_art_scan(kit, 3, parts[0], &art, why, sizeof why) && art.count == 0, "no stage 3");

    if (g_fail != 0) return fprintf(stderr, "%d failure(s)\n", g_fail), 1;
    puts("ok");
    return 0;
}
