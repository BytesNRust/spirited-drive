/* car_import: a car from an OBJ: its mesh, banks, piece and the refused ones. */
#include "car_import_test.h"

void test_obj(const uint8_t *donor, size_t donor_len, const FileSet *pngs)
{
    char *text = car_obj(0, 0, 0);
    ObjModel obj;
    ExchangeError err = { { 0 } };
    CHECK(obj_read((const uint8_t *)text, strlen(text), (const uint8_t *)CAR_MTL, strlen(CAR_MTL), &obj, &err));
    CarImportIn in = input(donor, donor_len, &obj, pngs);
    Donor d;
    CHECK(donor_of(donor, donor_len, &d));
    MeshDesc m;
    CarImportBank bank;
    made_notes = 0;
    CHECK(car_import_mesh(&in, 0, &d.mesh, d.bank, d.bank_n, &m, &bank, &err));
    if (err.message[0]) fprintf(stderr, "car_import: %s\n", err.message);
    if (err.message[0] == '\0') {
        check_mesh(&m, obj.vertex_count);
        CHECK_EQ_INT(made_notes, 13);
        check_modes(&m);
        mesh_desc_free(&m);
        car_import_bank_free(&bank);
    }
    uint8_t *cfm = NULL, *again = NULL;
    size_t len = 0, again_len = 0;
    int32_t half[3], half2[3];
    CHECK(car_import(&in, &cfm, &len, half, &err) && car_import(&in, &again, &again_len, half2, &err));
    if (cfm != NULL && again != NULL) {
        CHECK(len == again_len && memcmp(cfm, again, len) == 0);   /* the same input, the same bytes */
        check_piece(cfm, len, half);
    } else {
        fprintf(stderr, "car_import: %s\n", err.message);
    }
    free(cfm), free(again);
    mesh_desc_free(&d.mesh);
    obj_free(&obj);
    free(text);
}

/* UVs between texels (a converted car's): each corner takes a texel inside its polygon, or the seam of two halves samples the
 * neighbouring island and the car shows a line along its middle */
void test_uvs_inside(const uint8_t *donor, size_t donor_len, const FileSet *pngs)
{
    char *text = car_obj(0, 0, 0);
    char *vt = strstr(text, "vt 0 0\nvt 1 0\nvt 1 1\nvt 0 1\n");
    CHECK(vt != NULL);
    const char *old = "vt 0 0\nvt 1 0\nvt 1 1\nvt 0 1\n";
    const size_t cap = strlen(text) + 64;
    char *off = malloc(cap);
    snprintf(off, cap, "%.*svt 0.3 0.3\nvt 0.699 0.3\nvt 0.699 0.699\nvt 0.3 0.699\n%s", (int)(vt - text), text, vt + strlen(old));
    ObjModel obj;
    ExchangeError err = { { 0 } };
    CHECK(obj_read((const uint8_t *)off, strlen(off), (const uint8_t *)CAR_MTL, strlen(CAR_MTL), &obj, &err));
    CarImportIn in = input(donor, donor_len, &obj, pngs);
    Donor d;
    CHECK(donor_of(donor, donor_len, &d));
    MeshDesc m;
    CarImportBank bank;
    CHECK(car_import_mesh(&in, 0, &d.mesh, d.bank, d.bank_n, &m, &bank, &err));
    int seen = 0;
    for (uint32_t i = 0; err.message[0] == '\0' && i < m.polygon_count; i++) {
        const MeshDescPolygon *p = &m.polygons[i];
        const ShpiDescEntry *t = p->has_uv ? ci_bank_find(bank.entry, bank.count, m.textures[p->texture].name) : NULL;
        if (t == NULL) continue;
        seen++;
        for (int k = 0; k < (p->flags & 7); k++) {
            const MeshUv u = m.uvs[p->uv[k]];
            CHECK(u.u >= 0.3 * t->width && u.u <= 0.699 * t->width);
            CHECK(u.v >= (1 - 0.699) * t->height && u.v <= (1 - 0.3) * t->height);
        }
    }
    CHECK(seen > 0);
    if (err.message[0] == '\0') mesh_desc_free(&m), car_import_bank_free(&bank);
    mesh_desc_free(&d.mesh);
    obj_free(&obj);
    free(off), free(text);
}

/* car_import of the test's car with the variation refused, `word` in the message */
void refused_obj(const uint8_t *donor, size_t n, const FileSet *pngs, int extra, int no_fr, const char *word)
{
    char *text = car_obj(extra, no_fr, 0);
    ObjModel obj;
    ExchangeError err = { { 0 } };
    CHECK(obj_read((const uint8_t *)text, strlen(text), (const uint8_t *)CAR_MTL, strlen(CAR_MTL), &obj, &err));
    CarImportIn in = input(donor, n, &obj, pngs);
    uint8_t *cfm = NULL;
    size_t len = 0;
    int32_t half[3];
    const int ok = car_import(&in, &cfm, &len, half, &err);
    if (ok || strstr(err.message, word) == NULL) fprintf(stderr, "car_import: wanted a refusal naming %s: %s\n", word, ok ? "made" : err.message);
    CHECK(!ok && strstr(err.message, word) != NULL && cfm == NULL);
    free(cfm);
    obj_free(&obj);
    free(text);
}

/* two materials whose first 4 characters are one ("paint", "paintwork"): two entries, neither the donor's nor '!' first */
void test_twins(const uint8_t *donor, size_t n, const FileSet *pngs)
{
    char *text = car_obj(0, 0, 1);
    ObjModel obj;
    ExchangeError err = { { 0 } };
    CHECK(obj_read((const uint8_t *)text, strlen(text), (const uint8_t *)CAR_MTL, strlen(CAR_MTL), &obj, &err));
    CarImportIn in = input(donor, n, &obj, pngs);
    Donor d;
    CHECK(donor_of(donor, n, &d));
    MeshDesc m;
    CarImportBank bank;
    CHECK(car_import_mesh(&in, 0, &d.mesh, d.bank, d.bank_n, &m, &bank, &err));
    int paint = 0;
    for (size_t i = 0; err.message[0] == '\0' && i < bank.count; i++) {
        for (size_t j = 0; j < i; j++) CHECK(memcmp(bank.entry[i].name, bank.entry[j].name, 4) != 0);
        paint += memcmp(bank.entry[i].name, "pain", 4) == 0;
        CHECK(i < 2 || bank.entry[i].name[0] != '!');
    }
    CHECK_EQ_INT(paint, 1);
    if (err.message[0] == '\0') mesh_desc_free(&m), car_import_bank_free(&bank);
    mesh_desc_free(&d.mesh);
    obj_free(&obj);
    free(text);
}

/* the exporter's OBJ is refused without raw, explaining */
void test_exporter_obj(const uint8_t *donor, size_t n, const FileSet *exported)
{
    const SetFile *o = fileset_find(exported, "mesh.obj"), *t = fileset_find(exported, "mesh.mtl");
    ObjModel obj;
    ExchangeError err = { { 0 } };
    CHECK(o != NULL && t != NULL && obj_read(o->data, o->size, t->data, t->size, &obj, &err));
    CarImportIn in = input(donor, n, &obj, NULL);
    uint8_t *cfm = NULL;
    size_t len = 0;
    int32_t half[3];
    CHECK(!car_import(&in, &cfm, &len, half, &err) && strstr(err.message, "raw") != NULL);
    obj_free(&obj);
}

/* raw: `files` (an export of the Viper's high mesh, perhaps edited) made the high mesh; 0 when refused, the reason in `err` */

void car_import_obj_tally(int *checks, int *failures)
{
    *checks += test_checks, *failures += test_failures;
}
