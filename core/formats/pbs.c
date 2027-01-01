#include "formats/pbs.h"

#include "formats/fixed_record.h"
#include "formats/le.h"

#include <stdlib.h>
#include <string.h>

int pbs_read(uint8_t out[PBS_SIZE], const uint8_t *file, size_t size)
{
    return fixed_record_read(out, PBS_SIZE, file, size);
}

int32_t pbs_checksum(const uint8_t record[PBS_SIZE])
{
    int32_t sum = 0;
    for (int i = 0; i < PBS_CHECKED_BYTES; ++i) sum += record[i];
    return sum;
}

int pbs_checksum_ok(const uint8_t record[PBS_SIZE])
{
    return (int32_t)le_u32(record + PBS_CHECKSUM_OFFSET) == pbs_checksum(record);
}

void pbs_seal(uint8_t record[PBS_SIZE])
{
    const uint32_t sum = (uint32_t)pbs_checksum(record);
    for (int i = 0; i < 4; ++i) record[PBS_CHECKSUM_OFFSET + i] = (uint8_t)(sum >> (8 * i));
}

QfsResult pbs_pack(const uint8_t record[PBS_SIZE], uint8_t *dst, size_t cap, size_t *len)
{
    uint8_t sealed[PBS_SIZE];
    memcpy(sealed, record, PBS_SIZE);
    pbs_seal(sealed);
    return fixed_record_pack(sealed, PBS_SIZE, dst, cap, len);
}

static const char specs_file[] = "specs.tsv";

int pbs_export(const uint8_t record[PBS_SIZE], FileSet *out, ExchangeError *err)
{
    return record_export(record, PBS_SIZE, pbs_fields, pbs_field_count,
                         "PBS performance record (CARSPECS/*.PBS); the checksum is recomputed on pack", out, specs_file, err);
}

/* the names exports used before the fields were known, read as today's */
static const RecordName OLD_NAMES[] = {
    { "unknown_000", "mass_front" },
    { "unknown_004", "mass_rear" },
    { "unknown_008", "mass_total" },
    { "unknown_00c", "inverse_mass_front" },
    { "unknown_010", "inverse_mass_rear" },
    { "unknown_018", "front_drive_share" },
    { "unknown_01c", "front_brake_share" },
    { "unknown_024", "centre_of_gravity_height" },
    { "unknown_028", "max_brake_force_1" },
    { "unknown_02c", "max_brake_force_2" },
    { "unknown_038", "top_speed" },
    { "unknown_040", "wheelbase" },
    { "unknown_044", "inverse_wheelbase" },
    { "unknown_05c", "final_drive" },
    { "unknown_064", "inverse_wheel_radius" },
    { "unknown_0ac", "redline_rpm" },
    { "unknown_2d0", "inertia_factor" },
    { "unknown_2d4", "body_roll_factor" },
    { "unknown_2d8", "body_pitch_factor" },
    { "unknown_2dc", "front_friction_factor" },
    { "unknown_2e0", "rear_friction_factor" },
    { "unknown_31c", "lateral_accel_cutoff" },
    { "unknown_320", "force_scale_copy" },
    { "unknown_324", "force_scale_copy_inverse" },
    { "unknown_32c", "thrust_to_acc_factor" },
    { "unknown_334", "abs_equipped" },
    { "unknown_338", "tcs_equipped" },
};

char *pbs_current_names(const uint8_t *text, size_t size, size_t *out_size)
{
    return record_current_names(text, size, OLD_NAMES, sizeof OLD_NAMES / sizeof OLD_NAMES[0], out_size);
}

/* `in` with specs.tsv's old names made today's, into `out` (its own copy); 0 out of memory */
static int with_new_names(const FileSet *in, FileSet *out, ExchangeError *err)
{
    fileset_init(out);
    for (size_t i = 0; i < in->count; ++i) {
        const SetFile *f = &in->file[i];
        if (strcmp(f->name, specs_file) != 0) {
            if (!fileset_add(out, f->name, f->data, f->size)) return exchange_fail(err, "out of memory"), 0;
            continue;
        }
        size_t size = 0;
        char *text = pbs_current_names(f->data, f->size, &size);
        if (text == NULL) return exchange_fail(err, "out of memory"), 0;
        if (!fileset_add_owned(out, f->name, (uint8_t *)text, size)) return free(text), exchange_fail(err, "out of memory"), 0;
    }
    return 1;
}

int pbs_import(uint8_t record[PBS_SIZE], const FileSet *in, ExchangeError *err)
{
    FileSet named;
    int ok = with_new_names(in, &named, err) && record_import(record, PBS_SIZE, pbs_fields, pbs_field_count, &named, specs_file, err);
    fileset_free(&named);
    if (!ok) return 0;
    pbs_seal(record);
    return 1;
}
