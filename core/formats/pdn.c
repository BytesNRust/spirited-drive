#include "formats/pdn.h"

#include "formats/fixed_record.h"
#include "formats/le.h"

#include <stdlib.h>
#include <string.h>

int pdn_read(uint8_t out[PDN_SIZE], const uint8_t *file, size_t size)
{
    return fixed_record_read(out, PDN_SIZE, file, size);
}

int32_t pdn_i32(const uint8_t record[PDN_SIZE], int offset)
{
    return (int32_t)le_u32(record + offset);
}

QfsResult pdn_pack(const uint8_t record[PDN_SIZE], uint8_t *dst, size_t cap, size_t *len)
{
    return fixed_record_pack(record, PDN_SIZE, dst, cap, len);
}

/* Words the loaders copy are named (0040fa3c, 004407b8; car_struct.h); the rest are numbered. */
static const RecordField pdn_fields[] = {
    { 0x000, REC_I32, 3, "car_size" },
    { 0x00c, REC_I32, 1, "body_0c" },
    { 0x010, REC_I32, 1, "body_10" },
    { PDN_BEND_TOLERANCE, REC_I32, 1, "bend_tolerance" },
    { 0x018, REC_I32, 1, "ai_top_speed" },
    { PDN_AI_SPEEDS, REC_I32, PDN_AI_SPEED_COUNT, "ai_speed" },
    { PDN_GEAR_TOP_SPEEDS, REC_I32, 6, "gear_top_speed" },
    { 0x1c4, REC_I32, 1, "rev_limit" },
    { 0x1c8, REC_I32, 1, "horn" }
};

static const char pdn_file[] = "pdn.tsv";

int pdn_export(const uint8_t record[PDN_SIZE], FileSet *out, ExchangeError *err)
{
    return record_export(record, PDN_SIZE, pdn_fields, sizeof pdn_fields / sizeof pdn_fields[0],
                         "PDN body and AI record (CARFAMS/*.PDN)", out, pdn_file, err);
}

/* the names exports used before the fields were known, read as today's */
static const RecordName OLD_NAMES[] = {
    { "unknown_000", "car_size" }, { "mass", "bend_tolerance" }, { "unknown_018", "ai_top_speed" },
    { "factor", "gear_top_speed" }, { "unknown_1c4", "rev_limit" }, { "unknown_1c8", "horn" },
};

char *pdn_current_names(const uint8_t *text, size_t size, size_t *out_size)
{
    return record_current_names(text, size, OLD_NAMES, sizeof OLD_NAMES / sizeof OLD_NAMES[0], out_size);
}

int pdn_import(uint8_t record[PDN_SIZE], const FileSet *in, ExchangeError *err)
{
    FileSet named;
    fileset_init(&named);
    int ok = 1;
    for (size_t i = 0; ok && i < in->count; ++i) {
        const SetFile *f = &in->file[i];
        if (strcmp(f->name, pdn_file) != 0) {
            ok = fileset_add(&named, f->name, f->data, f->size);
            continue;
        }
        size_t size = 0;
        char *text = pdn_current_names(f->data, f->size, &size);
        ok = text != NULL && fileset_add_owned(&named, f->name, (uint8_t *)text, size);
        if (!ok) free(text);
    }
    if (!ok) exchange_fail(err, "out of memory");
    ok = ok && record_import(record, PDN_SIZE, pdn_fields, sizeof pdn_fields / sizeof pdn_fields[0], &named, pdn_file, err);
    fileset_free(&named);
    return ok;
}
