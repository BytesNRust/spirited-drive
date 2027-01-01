/* The files test_car_import builds its cars from. */
#include "car_import_test.h"

void put(Buf *b, const char *format, ...)
{
    va_list ap;
    va_start(ap, format);
    char line[512];
    const int n = vsnprintf(line, sizeof line, format, ap);
    va_end(ap);
    if (b->len + (size_t)n + 1 > b->cap) b->cap = (b->len + (size_t)n + 1) * 2, b->data = realloc(b->data, b->cap);
    memcpy(b->data + b->len, line, (size_t)n + 1);
    b->len += (size_t)n;
}

/* a box, Blender's frame, faces counter-clockwise from outside, each corner its uv 1..4 */
void box(Buf *b, int *v, double x0, double x1, double y0, double y1, double z0, double z1)
{
    for (int k = 0; k < 8; k++) put(b, "v %g %g %g\n", k & 1 ? x1 : x0, k & 2 ? y1 : y0, k & 4 ? z1 : z0);
    static const int F[6][4] = { { 0, 4, 6, 2 }, { 1, 3, 7, 5 }, { 0, 1, 5, 4 }, { 2, 6, 7, 3 }, { 0, 2, 3, 1 }, { 4, 5, 7, 6 } };
    for (int f = 0; f < 6; f++) put(b, "f %d/1 %d/2 %d/3 %d/4\n", *v + F[f][0], *v + F[f][1], *v + F[f][2], *v + F[f][3]);
    *v += 8;
}

/* a wheel: 8 sides about an axis along x, radius 35, its bottom at y 0; 16 vertices, 8 quads and two octagons */
void wheel(Buf *b, int *v, const char *name, double x0, double x1, double z)
{
    put(b, "o %s\n", name);
    for (int ring = 0; ring < 2; ring++)
        for (int k = 0; k < 8; k++) {
            const double a = 3.14159265358979 * (2 * k + 1) / 8;
            put(b, "v %g %g %g\n", ring ? x1 : x0, 35 + 35 * sin(a), z + 35 * cos(a));
        }
    for (int k = 0; k < 8; k++) put(b, "f %d %d %d %d\n", *v + k, *v + (k + 1) % 8, *v + 8 + (k + 1) % 8, *v + 8 + k);
    put(b, "f %d %d %d %d %d %d %d %d\n", *v + 7, *v + 6, *v + 5, *v + 4, *v + 3, *v + 2, *v + 1, *v);
    put(b, "f %d %d %d %d %d %d %d %d\n", *v + 8, *v + 9, *v + 10, *v + 11, *v + 12, *v + 13, *v + 14, *v + 15);
    *v += 16;
}

/* the test's car: `extra` adds a second wheel_fl, `no_fr` leaves wheel_fr out, `twins` gives two materials of one first 4 */
char *car_obj(int extra, int no_fr, int twins)
{
    Buf b = { NULL, 0, 0 };
    int v = 1;
    put(&b, "mtllib car.mtl\nvt 0 0\nvt 1 0\nvt 1 1\nvt 0 1\no body\nusemtl paint\n");
    box(&b, &v, -100, 100, 20, 130, -260, 260);
    put(&b, "o inside_seat\nusemtl %s\n", twins ? "paintwork" : "seat");
    box(&b, &v, -30, 30, 40, 70, -20, 40);
    wheel(&b, &v, "wheel_fl", -120, -90, -170);
    if (!no_fr) wheel(&b, &v, "Wheel_FR", 90, 120, -170);
    wheel(&b, &v, "wheel_rl", -120, -90, 170);
    wheel(&b, &v, "wheel_rr", 90, 120, 170);
    if (extra) wheel(&b, &v, "wheel_fl.001", -120, -90, -100);
    return b.data;
}

const char CAR_MTL[] = "newmtl paint\nmap_Kd paint.png\nnewmtl seat\nmap_Kd seat.png\nnewmtl paintwork\nmap_Kd seat.png\n";

uint8_t *read_cd(const char *file, size_t *size)
{
    char path[512];
    snprintf(path, sizeof path, "%s/original/%s", TNFS_SOURCE_DIR, file);
    FILE *f = fopen(path, "rb");
    if (f == NULL) return NULL;
    fseek(f, 0, SEEK_END);
    const long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *d = n > 0 ? malloc((size_t)n) : NULL;
    if (d != NULL && fread(d, 1, (size_t)n, f) != (size_t)n) free(d), d = NULL;
    fclose(f);
    *size = (size_t)n;
    return d;
}

void add_png(FileSet *set, const char *name, int w, int h, uint8_t r, uint8_t g, uint8_t b, uint8_t alpha)
{
    uint8_t *rgba = malloc((size_t)w * h * 4), *png = NULL;
    for (int k = 0; k < w * h; k++) rgba[4 * k] = r, rgba[4 * k + 1] = g, rgba[4 * k + 2] = b, rgba[4 * k + 3] = k == 0 ? alpha : 255;
    size_t len = 0;
    CHECK(png_write_rgba(rgba, (uint32_t)w, (uint32_t)h, &png, &len) == PNG_OK && fileset_add_owned(set, name, png, len));
    free(rgba);
}

int made_notes;
void count_note(void *ctx, const char *text)
{
    (void)ctx;
    made_notes += strncmp(text, "made ", 5) == 0;
}

CarImportIn input(const uint8_t *donor, size_t donor_len, const ObjModel *high, const FileSet *pngs)
{
    CarImportIn in;
    memset(&in, 0, sizeof in);
    in.donor_cfm = donor, in.donor_cfm_len = donor_len, in.high = high, in.high_pngs = pngs, in.scale = 1;
    in.note = count_note;
    return in;
}

int donor_of(const uint8_t *cfm, size_t size, Donor *d)
{
    const uint8_t *child[CFM_CHILDREN];
    size_t len[CFM_CHILDREN];
    ExchangeError err = { { 0 } };
    Chunk c;
    Mesh m;
    return cfm_describe(cfm, size, child, len, &err) && chunk_open(&c, child[0], len[0]) == CHUNK_OK && mesh_open(&m, &c) == MESH_OK &&
           mesh_describe(&m, &d->mesh, &err) && shpi_describe(child[1], len[1], d->bank, 64, &d->bank_n, &err);
}

int group_index(const MeshDesc *d, const char *name)
{
    for (uint32_t g = 0; g < d->group_count; g++)
        if (strncmp(d->groups[g].name, name, MESH_NAME_SIZE) == 0) return (int)g;
    return -1;
}

void check_mesh(const MeshDesc *m, uint32_t obj_vertices)
{
    CHECK(group_index(m, "inside") >= 0 && group_index(m, "surface") >= 0 && group_index(m, "outside") >= 0);
    uint8_t *seen = calloc(m->polygon_count, 1);
    for (uint32_t g = 0; g < m->group_count; g++)
        for (uint32_t k = 0; k < m->groups[g].count; k++)
            if (m->groups[g].polygons[k] < m->polygon_count) seen[m->groups[g].polygons[k]]++;
    int once = 1;
    for (uint32_t i = 0; i < m->polygon_count; i++) once &= seen[i] == 1;
    CHECK(once);
    free(seen);
    if (group_index(m, "inside") >= 0) CHECK_EQ_INT((int)m->groups[group_index(m, "inside")].count, 6);
    CHECK_EQ_INT((int)m->part_count, 2);
    for (uint32_t p = 0; p < m->part_count && p < 2; p++) {
        const MeshDescPart *part = &m->parts[p];
        CHECK(strncmp(part->name, p == 0 ? "left_tur" : "right_tu", 8) == 0);
        CHECK_EQ_INT((int)part->count, 16);
        for (uint32_t k = 0; k < part->count; k++) CHECK_EQ_INT(m->vertices[part->first_offset_vertex + k].y, 0);
    }
    CHECK_EQ_INT((int)m->real_vertices, (int)obj_vertices + 1);   /* smok, made */
    CHECK_EQ_INT((int)m->vertex_count, (int)m->real_vertices + 32);
    CHECK_EQ_INT((int)m->point_count, 9);
    CHECK_EQ_INT((int)m->label_count, 4);
}

/* the race draws a polygon with the transparent mapper when its flag byte's bits 3..6 say 1 (object3d.c draw_polygon): the seat,
 * whose texture has a clear texel, so; the body, all opaque, not */
void check_modes(const MeshDesc *m)
{
    const int inside = group_index(m, "inside"), surface = group_index(m, "surface");
    if (inside < 0 || surface < 0) return;
    for (uint32_t k = 0; k < m->groups[inside].count; k++) CHECK_EQ_INT((m->polygons[m->groups[inside].polygons[k]].flags >> 3) & 0xF, 1);
    for (uint32_t k = 0; k < m->groups[surface].count; k++) CHECK_EQ_INT((m->polygons[m->groups[surface].polygons[k]].flags >> 3) & 0xF, 0);
}

/* the CFM as a piece with the donor's PDN (its body sizes the new ones) and PBS */
void check_piece(const uint8_t *cfm, size_t len, const int32_t half[3])
{
    size_t n = 0;
    uint8_t *pdn = read_cd("SIMDATA/CARFAMS/DVIPER.PDN", &n), rec[PDN_SIZE], *pbs = read_cd("SIMDATA/CARSPECS/DVIPER.PBS", &n);
    CHECK(pdn != NULL && pbs != NULL && pdn_read(rec, pdn, n ? n : PDN_SIZE));
    for (int k = 0; k < 3; k++)
        for (int i = 0; i < 4; i++) rec[4 * k + i] = (uint8_t)((uint32_t)half[k] >> (8 * i));
    FileSet set;
    fileset_init(&set);
    CHECK(fileset_add(&set, "SIMDATA/CARFAMS/TESTCAR.CFM", cfm, len) && fileset_add(&set, "SIMDATA/CARFAMS/TESTCAR.PDN", rec, PDN_SIZE) &&
          fileset_add(&set, "SIMDATA/CARSPECS/TESTCAR.PBS", pbs, n));
    add_png(&set, "card.png", 309, 166, 40, 40, 40, 255);   /* dep59 step 3: a piece brings its card (car new writes one) */
    static const char GOOD[] = "id=test-car\nname=Test Car\nversion=1\ntype=car\nstem=TESTCAR\nshort_name=TEST\nsound_from=viper\n";
    ModInfo card;
    char why[200];
    CHECK(mod_ini_parse((const uint8_t *)GOOD, strlen(GOOD), &card, why, sizeof why));
    Report r;
    report_init(&r);
    car_piece_check(&card, &set, &r);
    if (r.count > 0) report_print(&r, VALIDATE_COMPATIBLE, stderr);
    CHECK_EQ_INT((int)r.count, 0);
    report_free(&r);
    fileset_free(&set);
    free(pdn), free(pbs);
}

/* a level's bank of a CFM (0 high, 1 low) */
size_t bank_of(const uint8_t *cfm, size_t len, int level, ShpiDescEntry *bank)
{
    const uint8_t *child[CFM_CHILDREN];
    size_t clen[CFM_CHILDREN], n = 0;
    ExchangeError err = { { 0 } };
    CHECK(cfm_describe(cfm, len, child, clen, &err) && shpi_describe(child[2 * level + 1], clen[2 * level + 1], bank, 64, &n, &err));
    return n;
}

const ShpiDescEntry *entry_named(const ShpiDescEntry *bank, size_t n, const char *name)
{
    for (size_t i = 0; i < n; i++)
        if (memcmp(bank[i].name, name, 4) == 0) return &bank[i];
    return NULL;
}

/* how far (6 bits a channel) the colour of texel `k` of `bitmap` through `pal` (6-bit 0x22 or 8-bit 0x24) is from r g b */
int off(const ShpiDescEntry *pal, const ShpiDescEntry *bitmap, size_t k, int r, int g, int b)
{
    const uint8_t *c = pal->data + 3 * bitmap->data[k];
    const int s = pal->type == 0x24 ? 2 : 0;
    const int d[3] = { abs((c[0] >> s) - r), abs((c[1] >> s) - g), abs((c[2] >> s) - b) };
    return d[0] > d[1] ? (d[0] > d[2] ? d[0] : d[2]) : (d[1] > d[2] ? d[1] : d[2]);
}

void car_import_fixtures_tally(int *checks, int *failures)
{
    *checks += test_checks, *failures += test_failures;
}
