/* car_import: wheels, stretch, a wild donor's palette and pop-up lamps. */
#include "car_import_test.h"

static int polygons_of(const MeshDesc *m, const char *name, const MeshDescPolygon **out, int cap)
{
    int n = 0;
    for (uint32_t i = 0; i < m->polygon_count; i++)
        if (strncmp(m->textures[m->polygons[i].texture].name, name, 4) == 0) {
            if (n < cap) out[n] = &m->polygons[i];
            n++;
        }
    return n;
}

/* the lowest and highest of a polygon's corners on axis `k` */
static void extent(const MeshDesc *m, const MeshDescPolygon *p, int k, int32_t *lo, int32_t *hi)
{
    *lo = INT32_MAX, *hi = INT32_MIN;
    for (int c = 0; c < (p->flags & 7); c++) {
        const MeshVertex v = m->vertices[p->vertex[c]];
        const int32_t x = k == 0 ? v.x : k == 1 ? v.y : v.z;
        *lo = x < *lo ? x : *lo, *hi = x > *hi ? x : *hi;
    }
}

/* the lowest and highest on axis `k` of the front wheels' polygons (they draw with the first reference, frntires) */
static void front_wheels(const MeshDesc *m, int k, int32_t *lo, int32_t *hi)
{
    *lo = INT32_MAX, *hi = INT32_MIN;
    for (uint32_t i = 0; i < m->polygon_count; i++) {
        if (m->polygons[i].texture != 0) continue;
        int32_t a, b;
        extent(m, &m->polygons[i], k, &a, &b);
        *lo = a < *lo ? a : *lo, *hi = b > *hi ? b : *hi;
    }
}

/* the inner disc and the wall across the axle take the black of the car's own tyres: the donor's is lighter than a picture's */
void test_wheel_backs_black(const uint8_t *donor, size_t donor_len, const FileSet *pngs)
{
    char *text = car_obj(0, 0, 0);
    ObjModel obj;
    ExchangeError err = { { 0 } };
    CHECK(obj_read((const uint8_t *)text, strlen(text), (const uint8_t *)CAR_MTL, strlen(CAR_MTL), &obj, &err));
    FileSet wheels;
    fileset_init(&wheels);
    add_png(&wheels, "wheel.png", 64, 64, 0, 0, 0, 255);
    const SetFile *picture = fileset_find(&wheels, "wheel.png");
    CarImportIn in = input(donor, donor_len, &obj, pngs);
    uint8_t ramp[CAR_IMPORT_RAMP * 3];
    memset(ramp, 40, sizeof ramp);
    in.own_ramp = ramp;
    in.wheel_png = picture->data, in.wheel_png_len = picture->size;
    Donor d;
    CHECK(donor_of(donor, donor_len, &d));
    MeshDesc m;
    CarImportBank bank;
    CHECK(car_import_mesh(&in, 0, &d.mesh, d.bank, d.bank_n, &m, &bank, &err));
    if (err.message[0] == '\0') {
        static const char *const BACKS[2] = { "circ", "shad" };
        const ShpiDescEntry *pal = entry_named(bank.entry, bank.count, "!PAL");
        for (int k = 0; k < 2; k++) {
            const ShpiDescEntry *f = entry_named(bank.entry, bank.count, BACKS[k]);
            CHECK(f != NULL);
            if (f == NULL) continue;
            int solid = 0, light = 0;
            for (size_t i = 0; i < (size_t)f->width * f->height; i++) {
                if (f->data[i] == 0xFF) continue;
                solid++;
                light += off(pal, f, i, 0, 0, 0) > 0;
            }
            CHECK(solid > 0);
            CHECK_EQ_INT(light, 0);
        }
        mesh_desc_free(&m);
        car_import_bank_free(&bank);
    }
    mesh_desc_free(&d.mesh);
    fileset_free(&wheels);
    obj_free(&obj);
    free(text);
}

/* one wheel picture (CarImportIn.wheel_png): the car's own four tyre frames, the dark inner disc by each wheel and the dark
 * wall across each axle, as the CD's cars have them */
void test_wheel_picture(const uint8_t *donor, size_t donor_len, const FileSet *pngs)
{
    char *text = car_obj(0, 0, 0);
    ObjModel obj;
    ExchangeError err = { { 0 } };
    CHECK(obj_read((const uint8_t *)text, strlen(text), (const uint8_t *)CAR_MTL, strlen(CAR_MTL), &obj, &err));
    FileSet wheels;
    fileset_init(&wheels);
    add_png(&wheels, "wheel.png", 64, 64, 30, 200, 40, 255);
    const SetFile *picture = fileset_find(&wheels, "wheel.png");
    CarImportIn in = input(donor, donor_len, &obj, pngs);
    uint8_t ramp[CAR_IMPORT_RAMP * 3];
    memset(ramp, 40, sizeof ramp);
    in.own_ramp = ramp;
    in.wheel_png = picture->data, in.wheel_png_len = picture->size;
    Donor d;
    CHECK(donor_of(donor, donor_len, &d));
    MeshDesc m;
    CarImportBank bank;
    CHECK(car_import_mesh(&in, 0, &d.mesh, d.bank, d.bank_n, &m, &bank, &err));
    if (err.message[0] == '\0') {
        static const char *const FRAMES[4] = { "tyr1", "tyr2", "tyr3", "tyr4" };
        const ShpiDescEntry *pal = entry_named(bank.entry, bank.count, "!PAL");
        for (int k = 0; k < 4; k++) {
            const ShpiDescEntry *f = entry_named(bank.entry, bank.count, FRAMES[k]), *was = entry_named(d.bank, d.bank_n, FRAMES[0]);
            CHECK(f != NULL && f->width == was->width && f->height == was->width);
            if (f == NULL) continue;
            CHECK(f->data[0] == 0xFF);                                    /* a clear corner */
            CHECK(off(pal, f, (size_t)f->width * (f->height / 2) + f->width / 2, 30 / 4, 200 / 4, 40 / 4) < 6);   /* the picture's green */
        }
        const MeshDescPolygon *disc[4], *wall[2];
        CHECK_EQ_INT(polygons_of(&m, "circ", disc, 4), 4);
        CHECK_EQ_INT(polygons_of(&m, "shad", wall, 2), 2);
        if (polygons_of(&m, "circ", disc, 4) == 4 && polygons_of(&m, "shad", wall, 2) == 2) {
            int32_t lo, hi, x0, x1, y0, y1, z0, z1;
            front_wheels(&m, 0, &x0, &x1);
            front_wheels(&m, 1, &y0, &y1);
            extent(&m, disc[0], 0, &lo, &hi);
            CHECK(lo == hi && lo != 0);                                        /* flat, along the wheel */
            CHECK(abs(lo) < x1);                                               /* ... and inboard of it */
            extent(&m, wall[0], 2, &z0, &z1);
            CHECK(z0 == z1);                                                   /* the wall faces back and front */
            extent(&m, wall[0], 0, &lo, &hi);
            CHECK(lo < 0 && hi > 0);                                           /* across the car */
            extent(&m, wall[0], 1, &lo, &hi);
            CHECK(abs(lo - y0) <= 1 && abs(hi - (y0 + y1) / 2) <= 2);          /* the wheel's lower half */
        }
        mesh_desc_free(&m);
        car_import_bank_free(&bank);
    }
    in.wheel_percent = 120;
    MeshDesc big;
    CarImportIn plain = in;
    plain.wheel_percent = 0;
    int32_t was_lo = 0, was_hi = 0;
    if (car_import_mesh(&plain, 0, &d.mesh, d.bank, d.bank_n, &big, &bank, &err)) {
        front_wheels(&big, 1, &was_lo, &was_hi);
        mesh_desc_free(&big);
        car_import_bank_free(&bank);
    }
    CHECK(car_import_mesh(&in, 0, &d.mesh, d.bank, d.bank_n, &big, &bank, &err));
    if (err.message[0] == '\0') {
        int32_t lo = 0, hi = 0;
        front_wheels(&big, 1, &lo, &hi);
        CHECK(lo == was_lo && abs((hi - lo) * 5 - (was_hi - was_lo) * 6) <= 6);   /* a fifth bigger, still on the ground */
        mesh_desc_free(&big);
        car_import_bank_free(&bank);
    }
    if (err.message[0]) fprintf(stderr, "car_import: %s\n", err.message);
    uint8_t *cfm = NULL;
    size_t len = 0;
    int32_t half[3];
    in.wheel_percent = 0;
    CHECK(car_import(&in, &cfm, &len, half, &err));
    free(cfm);
    mesh_desc_free(&d.mesh);
    fileset_free(&wheels);
    obj_free(&obj);
    free(text);
}

/* an imported car scaled to its real size: across by stretch[0], up by stretch[1], along by stretch[2]. A wheel stays round: up
 * and along both by stretch[1] about its middle, which moves along with the body; its bottom stays on the ground */
void test_stretch(const uint8_t *donor, size_t donor_len, const FileSet *pngs)
{
    char *text = car_obj(0, 0, 0);
    ObjModel obj;
    ExchangeError err = { { 0 } };
    CHECK(obj_read((const uint8_t *)text, strlen(text), (const uint8_t *)CAR_MTL, strlen(CAR_MTL), &obj, &err));
    CarImportIn in = input(donor, donor_len, &obj, pngs);
    Donor d;
    CHECK(donor_of(donor, donor_len, &d));
    MeshDesc plain, m;
    CarImportBank bank;
    CHECK(car_import_mesh(&in, 0, &d.mesh, d.bank, d.bank_n, &plain, &bank, &err));
    car_import_bank_free(&bank);
    in.stretch[0] = 2, in.stretch[1] = 1.5, in.stretch[2] = 3;
    CHECK(car_import_mesh(&in, 0, &d.mesh, d.bank, d.bank_n, &m, &bank, &err));
    if (err.message[0] == '\0') {
        int body_off = 0, wheel_off = 0;
        for (uint32_t o = 0; o < obj.object_count; o++) {
            const ObjObject *object = &obj.objects[o];
            const int wheel = strncmp(object->name, "wheel", 5) == 0 || strncmp(object->name, "Wheel", 5) == 0;
            const uint32_t first = object->first_vertex, end = first + object->vertex_count;
            int32_t z0 = INT32_MAX, z1 = INT32_MIN;
            for (uint32_t i = first; i < end; i++) z0 = plain.vertices[i].z < z0 ? plain.vertices[i].z : z0, z1 = plain.vertices[i].z > z1 ? plain.vertices[i].z : z1;
            const double mid = (z0 + z1) / 2.0;
            for (uint32_t i = first; i < end; i++) {
                const MeshVertex a = plain.vertices[i], b = m.vertices[i];
                const double z = wheel ? mid * 3 + (a.z - mid) * 1.5 : a.z * 3.0;
                const int far = fabs(b.x - a.x * 2.0) > 1.5 || fabs(b.y - a.y * 1.5) > 1.5 || fabs(b.z - z) > 2.5;
                if (wheel) wheel_off += far;
                else body_off += far;
            }
        }
        CHECK_EQ_INT(body_off, 0);
        CHECK_EQ_INT(wheel_off, 0);
        mesh_desc_free(&m);
        car_import_bank_free(&bank);
    }
    if (err.message[0]) fprintf(stderr, "car_import: %s\n", err.message);
    mesh_desc_free(&plain);
    mesh_desc_free(&d.mesh);
    obj_free(&obj);
    free(text);
}

/* a donor passed as data with a 6-bit palette that holds bytes above 63 is read, not indexed past the colour cube */
void test_own_palette_wild_donor(const uint8_t *donor, size_t donor_len, const FileSet *pngs)
{
    uint8_t *wild = malloc(donor_len);
    ShpiDescEntry bank[64];
    CHECK(wild != NULL);
    if (wild == NULL) return;
    memcpy(wild, donor, donor_len);
    const size_t n = bank_of(wild, donor_len, 0, bank);
    const ShpiDescEntry *pal = entry_named(bank, n, "!PAL");
    CHECK(pal != NULL && pal->type == 0x22);
    if (pal != NULL) memset(wild + (pal->data - wild), 0xff, 750);
    char *text = car_obj(0, 0, 0);
    ObjModel obj;
    ExchangeError err = { { 0 } };
    CHECK(obj_read((const uint8_t *)text, strlen(text), (const uint8_t *)CAR_MTL, strlen(CAR_MTL), &obj, &err));
    CarImportIn in = input(wild, donor_len, &obj, pngs);
    static const uint8_t ramp[CAR_IMPORT_RAMP * 3];
    in.own_ramp = ramp;
    uint8_t *cfm = NULL;
    size_t len = 0;
    int32_t half[3];
    CHECK(car_import(&in, &cfm, &len, half, &err));
    free(cfm);
    obj_free(&obj);
    free(text);
    free(wild);
}

/* an object "popup" is a pop-up headlight lid, drawn as it stands raised: a part "popup" whose vertices rest folded on its hinge (its rearmost edge) and
 * whose offsets raise them to where the OBJ has them */
void test_popup(const uint8_t *donor, size_t donor_len, const FileSet *pngs)
{
    static const char LID[] = "o popup\nusemtl paint\nv -80 100 -200\nv -40 100 -200\nv -40 90 -150\nv -80 90 -150\nf -4/1 -3/2 -2/3 -1/4\n";
    char *box = car_obj(0, 0, 0);
    const size_t cap = strlen(box) + sizeof LID;
    char *text = malloc(cap);
    snprintf(text, cap, "%s%s", box, LID);
    ObjModel obj;
    ExchangeError err = { { 0 } };
    CHECK(obj_read((const uint8_t *)text, strlen(text), (const uint8_t *)CAR_MTL, strlen(CAR_MTL), &obj, &err));
    CarImportIn in = input(donor, donor_len, &obj, pngs);
    Donor d;
    CHECK(donor_of(donor, donor_len, &d));
    MeshDesc m;
    CarImportBank bank;
    CHECK(car_import_mesh(&in, 0, &d.mesh, d.bank, d.bank_n, &m, &bank, &err));
    if (err.message[0]) fprintf(stderr, "car_import: %s\n", err.message);
    if (err.message[0] == '\0') {
        CHECK_EQ_INT((int)m.part_count, 3);
        CHECK_EQ_INT((int)m.vertex_count, (int)m.real_vertices + 32 + 4);
        const MeshDescPart *lid = m.part_count == 3 ? &m.parts[2] : NULL;
        CHECK(lid != NULL && strncmp(lid->name, "popup", 8) == 0 && lid->count == 4);
        if (lid != NULL && lid->count == 4) {
            MeshVertex down[4], up[4];
            int front = 0, hinge = 0;
            for (uint32_t k = 0; k < 4; k++) {
                const MeshVertex o = m.vertices[lid->first_offset_vertex + k];
                down[k] = m.vertices[lid->vertices[k]];
                up[k] = (MeshVertex){ down[k].x + o.x, down[k].y + o.y, down[k].z + o.z };
                CHECK_EQ_INT(o.x, 0);
                if (up[k].z > up[front].z) front = (int)k;
                if (up[k].z < up[hinge].z) hinge = (int)k;
            }
            CHECK_EQ_INT(up[front].z - up[hinge].z, 50);   /* raised: as the OBJ has it */
            CHECK_EQ_INT(up[front].y - up[hinge].y, 10);
            for (uint32_t k = 0; k < 4; k++) CHECK(down[k].y == up[hinge].y && down[k].z == up[hinge].z);   /* down: on the hinge */
        }
        mesh_desc_free(&m);
        car_import_bank_free(&bank);
    }
    mesh_desc_free(&d.mesh);
    obj_free(&obj);
    free(text), free(box);
}

void car_import_paint_tally(int *checks, int *failures)
{
    *checks += test_checks, *failures += test_failures;
}
