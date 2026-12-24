/* The project made from one Action Ware 6 track (editor/aw6_import.h) and the package built from it, over a synthetic disc and a synthetic CD:
 * no byte of either. argv[1]: the repository, for editor/art/GENERIC.FAM. */
#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE
#define _DEFAULT_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "app.h"
#include "aw6_import.h"
#include "aw6_list.h"
#include "duplicate.h"
#include "formats/mod_ini.h"
#include "formats/png.h"
#include "formats/track_template.h"
#include "formats/tri.h"
#include "formats/zip.h"
#include "game/race/track_light_track.h"
#include "old_tri.h"
#include "formats/mod_expand.h"
#include "studio/fsio.h"

static int g_fail;
#define CHECK(c, ...) do { if (!(c)) { ++g_fail; fprintf(stderr, "FAIL line %d: ", __LINE__); fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); } } while (0)

static char g_root[256];

static const char *at(const char *rel)
{
    static char path[4][700];
    static int n;
    n = (n + 1) % 4;
    snprintf(path[n], sizeof path[n], "%s/%s", g_root, rel);
    return path[n];
}

/* `bytes` into `rel`, its folders made */
static void put(const char *rel, const void *bytes, size_t size)
{
    char path[700];
    snprintf(path, sizeof path, "%s", at(rel));
    for (char *c = path + strlen(g_root) + 1; *c != '\0'; ++c)
        if (*c == '/') *c = '\0', mkdir(path, 0777), *c = '/';
    FILE *f = fopen(path, "wb");
    if (f == NULL) return;
    fwrite(bytes, 1, size, f);
    fclose(f);
}

static void puts_to(const char *rel, const char *text) { put(rel, text, strlen(text)); }

static uint8_t *bytes_of(const char *path, size_t *size)
{
    ExchangeError err = { { 0 } };
    *size = 0;
    uint8_t *bytes = fsio_read_file(path, size, &err), *text = bytes != NULL ? realloc(bytes, *size + 1) : NULL;
    if (text == NULL) return free(bytes), NULL;
    text[*size] = 0;   /* the text files are searched as strings */
    return text;
}

static void zip_files(const uint8_t *bytes, size_t n, FileSet *set)
{
    fileset_init(set);
    ZipArchive z;
    if (bytes == NULL || zip_open(bytes, n, &z) != ZIP_OK) { CHECK(0, "no zip"); return; }
    for (size_t i = 0; i < z.count; ++i) {
        uint8_t *data = NULL;
        size_t size = 0;
        CHECK(zip_extract(&z, i, &data, &size) == ZIP_OK && fileset_add_owned(set, z.entries[i].name, data, size), "unpack %s", z.entries[i].name);
    }
    zip_close(&z);
}

static void make_cd(const char *repo)
{
    uint8_t *tri = NULL;
    size_t tri_len = 0, fam_len = 0;
    ExchangeError err = { { 0 } };
    CHECK(track_template_generic(&tri, &tri_len, &err), "a CD-like TRI: %s", err.message);
    char fam_path[700];
    snprintf(fam_path, sizeof fam_path, "%s/editor/art/GENERIC.FAM", repo);
    uint8_t *fam = bytes_of(fam_path, &fam_len);
    CHECK(fam != NULL, "the art: %s", fam_path);
    if (tri == NULL || fam == NULL) return;
    char info[256] = "";
    for (int i = 0; i < 29; ++i) strcat(info, i == 8 || i == 9 ? "12 20 31\n" : "0\n");
    static const char *const ROOTS[] = { "AL1", "AL2", "AL3", "TR3" };
    for (size_t i = 0; i < 4; ++i) {
        char rel[96];
        snprintf(rel, sizeof rel, "cd/SIMDATA/MISC/%s.TRI", ROOTS[i]), put(rel, tri, tri_len);
        snprintf(rel, sizeof rel, "cd/SIMDATA/MISC/%sINFO", ROOTS[i]), puts_to(rel, info);
        snprintf(rel, sizeof rel, "cd/SIMDATA/ETRACKFM/%s_001.FAM", ROOTS[i]), put(rel, fam, fam_len);
        snprintf(rel, sizeof rel, "cd/SIMDATA/GTRACKFM/%s_001.FAM", ROOTS[i]), put(rel, fam, fam_len);
        if (ROOTS[i][0] == 'A') snprintf(rel, sizeof rel, "cd/SIMDATA/NTRACKFM/%s_T01.FAM", ROOTS[i]), put(rel, fam, fam_len);   /* a dusk for the stages, none for the circuit */
    }
    free(tri);
    free(fam);
    /* node ranges of the CD's road: tunnels, brightness, lamps, tones; the sun and the snow are not by node */
    static const char *const BY_NODE = "snow 1\ntunnel 3 9\n\ntime A\n  sun -28 - -\n  brightness 4 5 70\n  lamp 7 90\n  paint 7 1 2 3 4 5 6 7 8 9 10 11\n  tone 1 2 ff0000:10\n\ntime B\n  brightness 1 2 40 road\n";
    char light[400];
    snprintf(light, sizeof light, "# the port's\ntrack AL1\n%s", BY_NODE);
    puts_to("port/track_light/AL1.txt", light);
    snprintf(light, sizeof light, "track AL3\n%s", BY_NODE);
    puts_to("port/track_light/AL3.txt", light);
}

static void make_disc(void)
{
    uint8_t *stage = build_old(64, 0), *ring = build_old(64, 64);
    put("aw6/tracks1/t01/al1.tri", stage, old_size(64));
    put("aw6/tracks1/t01/al2.tri", stage, old_size(64));
    puts_to("aw6/tracks1/t01/readme.txt", "Pine Run\nby nobody\n");
    put("aw6/tracks2/t02/tr3.tri", ring, old_size(64));
    puts_to("aw6/tracks2/t03/cy1.tri", "not a track\n");
    put("aw6/tracks2/t04/other.tri", stage, old_size(64));
    free(stage);
    free(ring);
}

/* project.ini's `key`, "" when it has none */
static const char *ini(const char *dir, const char *key)
{
    static char values[8][512];   /* one CHECK prints several */
    static int next;
    char *value = values[next = (next + 1) % 8];
    char path[900], line[512];
    value[0] = '\0';
    snprintf(path, sizeof path, "%s/project.ini", dir);
    FILE *f = fopen(path, "r");
    if (f == NULL) return value;
    const size_t n = strlen(key);
    while (fgets(line, sizeof line, f) != NULL) {
        line[strcspn(line, "\r\n")] = '\0';
        if (strncmp(line, key, n) == 0 && line[n] == '=') snprintf(value, sizeof values[0], "%s", line + n + 1);
    }
    fclose(f);
    return value;
}

static const Aw6Entry *entry(const Aw6Scan *s, const char *folder)
{
    for (int i = 0; i < s->count; ++i)
        if (strcmp(s->entry[i].folder, folder) == 0) return &s->entry[i];
    CHECK(0, "no entry %s", folder);
    return NULL;
}

static int import(const Aw6Entry *e, const char *cd, char *dir, size_t cap, char *why, size_t why_cap)
{
    char aw6[700], port[700], tracks[700];
    snprintf(aw6, sizeof aw6, "%s", at("aw6")), snprintf(port, sizeof port, "%s", at("port")), snprintf(tracks, sizeof tracks, "%s", at("ws/tracks"));
    const Aw6From from = { aw6, cd, port };
    Aw6Report report;
    return aw6_import(&from, e, 0, tracks, dir, cap, &report, why, why_cap);
}

/* the file of the project: `rel` below `dir` */
static uint8_t *project_file(const char *dir, const char *rel, size_t *size)
{
    char path[900];
    snprintf(path, sizeof path, "%s/%s", dir, rel);
    return bytes_of(path, size);
}

/* mod_expand's reader over the synthetic CD */
static uint8_t *cd_bytes(void *ctx, const char *path, size_t *size)
{
    (void)ctx;
    char real[900];
    return fsio_find_ci(at("cd"), path, real, sizeof real) ? bytes_of(real, size) : NULL;
}

static const ProvenanceRow *zip_row(const App *a, const char *path)
{
    for (size_t i = 0; i < a->zip_table.count; ++i)
        if (strcmp(a->zip_table.row[i].path, path) == 0) return &a->zip_table.row[i];
    return NULL;
}

/* Deliver > Zip asked and waited for, as the window's frames do: the build and the table are made off its thread. 1 when the table is up */
static int ask_zip(App *a)
{
    if (!app_track_zip(a)) return 0;
    while (app_zip_poll(a)) usleep(5000);
    return a->zip_ask == APP_ZIP_ASKING;
}

/* Deliver > Zip of it: what is the CD's goes as a line or a patch, and installing the zip over that CD gives the project's files back */
static void zip_it(App *a, const char *dir)
{
    snprintf(a->export_src.cd, sizeof a->export_src.cd, "%s", at("cd"));
    CHECK(ask_zip(a) && a->zip_table.problems == 0, "the table: %s", a->status);
    if (a->zip_ask != APP_ZIP_ASKING) return;
    static const struct { const char *path; int kind; } WANT[] = {
        { "SIMDATA/MISC/AW0011.TRI", PROVENANCE_PATCHED }, { "SIMDATA/MISC/AW0013.TRI", PROVENANCE_CD }, { "SIMDATA/MISC/AW0011INFO", PROVENANCE_CD },
        { "SIMDATA/ETRACKFM/AW0011_001.FAM", PROVENANCE_CD }, { "card.png", PROVENANCE_OWN }, { "README.txt", PROVENANCE_OWN }, { "mod.ini", PROVENANCE_OWN } };
    for (size_t i = 0; i < sizeof WANT / sizeof WANT[0]; ++i) {
        const ProvenanceRow *r = zip_row(a, WANT[i].path);
        CHECK(r != NULL && r->kind == WANT[i].kind, "%s: %d", WANT[i].path, r != NULL ? r->kind : -1);
    }
    /* the dialog's Write zip makes the zip in a thread: what the fields say afterwards is not what it is made with */
    snprintf(a->zip_version, sizeof a->zip_version, "0.9");
    char built[900];
    snprintf(built, sizeof built, "%s/build/pine-run.zip", dir);
    remove(built);
    CHECK(app_zip_write_start(a), "started: %s", a->status);
    snprintf(a->zip_version, sizeof a->zip_version, "7.7");
    /* build/<id>.zip, what Install and Drive take, is made with the zip, not by the window's frame that hears of it */
    app_job_wait(&a->zip_job);
    CHECK(access(built, F_OK) == 0, "built off the window's thread: %s", a->status);
    while (app_zip_poll(a)) usleep(5000);
    CHECK(strcmp(a->zip_written, "pine-run-0.9.zip") == 0, "named by the version it was asked with: %s (%s)", a->zip_written, a->status);
    CHECK(ask_zip(a), "asked again: %s", a->status);
    snprintf(a->zip_version, sizeof a->zip_version, "1.0");
    CHECK(app_zip_write(a), "written: %s", a->status);
    CHECK(strcmp(ini(dir, "version"), "1.0") == 0 && strcmp(a->kit_info.version, "1.0") == 0, "the version is kept: '%s' '%s'", ini(dir, "version"), a->kit_info.version);
    char path[900];
    size_t size = 0;
    snprintf(path, sizeof path, "%s/build/pine-run-1.0.zip", dir);
    uint8_t *zip = bytes_of(path, &size);
    FileSet shared, whole, piece, cd;
    zip_files(zip, size, &shared);
    CHECK(fileset_find(&shared, "files.ini") != NULL, "what comes from the CD is listed");
    ExchangeError err = { { 0 } };
    fileset_init(&cd), fileset_init(&piece);
    CHECK(fsio_read_tree(at("cd"), &cd, &err), "the CD: %s", err.message);
    snprintf(path, sizeof path, "%s/piece", dir);
    CHECK(fsio_read_tree(path, &piece, &err), "the piece: %s", err.message);
    const SetFile *tri = fileset_find(&piece, "SIMDATA/MISC/AW0011.TRI");
    for (size_t i = 0; i < shared.count; ++i) {
        const SetFile *f = &shared.file[i];
        for (size_t k = 0; k < cd.count; ++k)
            CHECK(f->size != cd.file[k].size || memcmp(f->data, cd.file[k].data, f->size) != 0, "%s is the CD's %s", f->name, cd.file[k].name);
        CHECK(tri == NULL || f->size != tri->size || memcmp(f->data, tri->data, f->size) != 0, "%s is the whole converted road", f->name);
    }
    uint8_t *full = NULL;
    size_t full_size = 0;
    char why[600] = "";
    CHECK(zip != NULL && mod_expand(zip, size, cd_bytes, NULL, &full, &full_size, why, sizeof why) && full != NULL, "it installs over that CD: %s", why);
    zip_files(full, full_size, &whole);
    for (size_t i = 0; i < piece.count; ++i) {
        const SetFile *got = fileset_find(&whole, piece.file[i].name);
        CHECK(got != NULL && got->size == piece.file[i].size && memcmp(got->data, piece.file[i].data, got->size) == 0, "%s comes back", piece.file[i].name);
    }
    free(full), free(zip);
    fileset_free(&shared), fileset_free(&whole), fileset_free(&piece), fileset_free(&cd);

    /* no base or no CD: no zip, never the CD's files packed as the player's own */
    snprintf(path, sizeof path, "%s/project.ini", dir);
    size_t n = 0;
    uint8_t *kept = bytes_of(path, &n);
    char *text = calloc(n + 1, 1), *line;
    CHECK(kept != NULL && text != NULL, "project.ini");
    if (kept == NULL || text == NULL) return;
    memcpy(text, kept, n);
    if ((line = strstr(text, "\nbase=")) != NULL) memmove(line + 1, strchr(line + 1, '\n') + 1, strlen(strchr(line + 1, '\n') + 1) + 1);
    CHECK(line != NULL, "the project records its CD track: %s", text);
    fsio_write_atomic(path, (const uint8_t *)text, strlen(text), &err);
    CHECK(!ask_zip(a) && a->zip_ask == APP_ZIP_NONE && strstr(a->status, "import it again") != NULL, "no base: %s", a->status);
    fsio_write_atomic(path, kept, n, &err);
    snprintf(a->export_src.cd, sizeof a->export_src.cd, "%s", at("nothing"));
    CHECK(ask_zip(a) && a->zip_table.problems > 0 && !app_zip_write(a) && strstr(a->status, "not on the CD") != NULL, "no CD: %s", a->status);
    app_zip_close(a);
    free(text), free(kept);
}

/* Install and Drive build the open imported track first: in a thread, so the window goes on drawing, and they go on once it has ended */
static void build_off_the_thread(const char *dir)
{
    static App a;
    char game[700], built[900];
    snprintf(game, sizeof game, "%s", at("fake-tnfs"));
    puts_to("fake-tnfs", "#!/bin/sh\nexit 0\n");
    chmod(game, 0755);
    app_begin(&a, game, at("player"), NULL);
    CHECK(app_open_project(&a, dir), "opened: %s", a.status);
    snprintf(a.export_src.cd, sizeof a.export_src.cd, "%s", at("cd"));
    snprintf(built, sizeof built, "%s/build/pine-run.zip", dir);

    remove(built);
    CHECK(app_install(&a) && a.build_again != NULL && !app_install_busy(&a) && strstr(a.status, "building") != NULL, "Install builds first, off the window's thread: %s", a.status);
    CHECK(app_zip_busy(&a), "no edit reaches the project while it is read");
    CHECK(!app_install(&a) && strstr(a.status, "being built") != NULL, "one build at a time: %s", a.status);
    app_job_wait(&a.build_job);
    CHECK(access(built, F_OK) == 0, "the zip is made by the thread");
    app_build_poll(&a);
    CHECK(a.build_again == NULL && app_install_busy(&a), "then installed: %s", a.status);
    while (app_install_poll(&a)) usleep(5000);

    CHECK(app_drive_open(&a), "Drive opens: %s", a.status);
    snprintf(a.drive.track, sizeof a.drive.track, "%s", strrchr(dir, '/') + 1);
    a.drive.track_own = DRIVE_WORKSPACE;
    remove(built);
    CHECK(app_drive_start(&a) && a.build_again != NULL && !car_race_busy(&a.race), "Drive builds first: %s", a.status);
    app_job_wait(&a.build_job);
    app_build_poll(&a);
    CHECK(a.build_again == NULL && car_race_busy(&a.race), "then the game runs: %s", a.status);
    car_race_stop(&a.race);
    car_race_free(&a.race);
    app_free(&a);
}

/* what the player does in Studio with the imported project: open it, look at its card and limits, build it; it has no road to edit */
static void in_studio(const char *dir)
{
    static App a;
    char why[600] = "", made[700];
    app_begin(&a, "no-game", at("player"), NULL);
    CHECK(app_open_project(&a, dir), "Studio opens it: %s", a.status);
    CHECK(a.kind == APP_KIND_IMPORT, "as an imported track: %d", a.kind);
    CHECK(strcmp(a.kit_info.name, "Pine Run") == 0 && strcmp(a.kit_info.stem, "AW001") == 0, "its card: '%s' '%s'", a.kit_info.name, a.kit_info.stem);
    char path[700];
    snprintf(path, sizeof path, "%s/trace.json", dir);
    CHECK(access(path, F_OK) != 0, "opening it makes no trace.json");
    CHECK(!app_modified(&a), "nothing to save");
    CHECK(app_build(&a) && strstr(a.zip, "/build/pine-run.zip") != NULL, "Build: %s / %s", a.status, a.zip);
    CHECK(app_drive_open(&a), "Drive opens: %s", a.status);
    zip_it(&a, dir);
    CHECK(!app_new_project(&a, dir), "New refuses its folder");
    CHECK(app_open_any(&a, dir, "no-game", at("player"), NULL) && a.kind == APP_KIND_IMPORT, "opened from the command line: %s", a.status);
    CHECK(!project_duplicate(dir, made, sizeof made, why, sizeof why) && why[0] != '\0', "no copy of it: the piece's files hold its stem");

    /* its name, description and times of day are edited in the Studio and saved */
    CHECK(app_open_project(&a, dir), "opened again: %s", a.status);
    CHECK(a.aw6_dusk == 1, "the CD has a dusk for it: %d", a.aw6_dusk);
    snprintf(a.kit_info.name, sizeof a.kit_info.name, "Pine Run at night");
    snprintf(a.kit_info.description, sizeof a.kit_info.description, "A note.");
    snprintf(a.kit_info.times, sizeof a.kit_info.times, "dusk,day");
    a.aw6_edited = 1;
    CHECK(app_modified(&a), "something to save");
    CHECK(app_save(&a) && !app_modified(&a), "saved: %s", a.status);
    CHECK(strcmp(ini(dir, "name"), "Pine Run at night") == 0 && strcmp(ini(dir, "description"), "A note.") == 0, "project.ini: '%s' '%s'", ini(dir, "name"), ini(dir, "description"));
    CHECK(strcmp(ini(dir, "times"), "day,dusk") == 0, "the times in their order: '%s'", ini(dir, "times"));
    CHECK(strcmp(ini(dir, "source"), "aw6") == 0 && strcmp(ini(dir, "stem"), "AW001") == 0, "the rest stays: '%s' '%s'", ini(dir, "source"), ini(dir, "stem"));
    CHECK(app_open_project(&a, dir) && strcmp(a.kit_info.name, "Pine Run at night") == 0, "read back: '%s'", a.kit_info.name);
    CHECK(app_build(&a), "built with them: %s", a.status);
    Aw6Project now;
    CHECK(aw6_project_open(dir, &now, why, sizeof why) && strcmp(now.card.times, "day,dusk") == 0, "the card: %s", why);
    /* an edit not saved is saved by Build */
    snprintf(a.kit_info.name, sizeof a.kit_info.name, "Pine Run");
    a.aw6_edited = 1;
    CHECK(app_build(&a) && !app_modified(&a) && strcmp(ini(dir, "name"), "Pine Run") == 0, "Build saves first: %s", a.status);
    /* what cannot be: nothing is written */
    static const char *const BAD[][3] = { { "", "", "day" }, { "a\nb", "", "day" }, { "A", "x\ny", "day" }, { "A", "", "" }, { "A", "", "night" }, { "A", "", "noon" } };
    for (size_t i = 0; i < sizeof BAD / sizeof BAD[0]; ++i)
        CHECK(!aw6_project_save(dir, BAD[i][0], BAD[i][1], BAD[i][2], why, sizeof why) && why[0] != '\0', "refused %zu", i);
    CHECK(strcmp(ini(dir, "name"), "Pine Run") == 0 && strcmp(ini(dir, "times"), "day,dusk") == 0, "unchanged: '%s' '%s'", ini(dir, "name"), ini(dir, "times"));
    app_free(&a);
}

static void check_stage(const Aw6Scan *s, const char *cd)
{
    char dir[700], why[300] = "";
    CHECK(import(entry(s, "tracks1/t01"), cd, dir, sizeof dir, why, sizeof why), "import: %s", why);
    if (dir[0] == '\0') return;
    CHECK(aw6_project_present(dir), "an imported project: %s", dir);
    CHECK(strstr(dir, "/pine-run") != NULL, "the id from the title: %s", dir);
    CHECK(strcmp(ini(dir, "source"), "aw6") == 0 && strcmp(ini(dir, "stem"), "AW001") == 0, "source '%s' stem '%s'", ini(dir, "source"), ini(dir, "stem"));
    CHECK(strcmp(ini(dir, "name"), "Pine Run") == 0, "name '%s'", ini(dir, "name"));
    CHECK(strcmp(ini(dir, "author"), "Unknown author, Action Ware 6 (1996)") == 0, "author '%s'", ini(dir, "author"));
    CHECK(strcmp(ini(dir, "kind"), "stage") == 0 && strcmp(ini(dir, "segments"), "3") == 0 && strcmp(ini(dir, "traits_from"), "alpine") == 0,
          "kind '%s' segments '%s' traits '%s'", ini(dir, "kind"), ini(dir, "segments"), ini(dir, "traits_from"));
    char path[900];
    snprintf(path, sizeof path, "%s/trace.json", dir);
    CHECK(access(path, F_OK) != 0, "sealed: no trace.json");

    size_t n = 0, m = 0;
    uint8_t *tri = project_file(dir, "piece/SIMDATA/MISC/AW0011.TRI", &n), *cd3 = bytes_of(at("cd/SIMDATA/MISC/AL3.TRI"), &m), *third = NULL;
    Tri t;
    CHECK(tri != NULL && tri_open(&t, tri, n) == TRI_OK && t.segment_count == 64, "stage 1 converted");
    size_t k = 0;
    third = project_file(dir, "piece/SIMDATA/MISC/AW0013.TRI", &k);
    CHECK(third != NULL && cd3 != NULL && k == m && memcmp(third, cd3, m) == 0, "stage 3 from the CD");
    free(third), free(cd3), free(tri);

    uint8_t *light = project_file(dir, "piece/track_light/AW0011.txt", &n);
    CHECK(light != NULL && n > 0 && strstr((char *)light, "track AW0011") != NULL, "the port's light under the new root");
    /* stage 1's road is the disc's: the CD road's node ranges would fall anywhere on it */
    static const char *const GONE[] = { "tunnel 3", "brightness", "lamp", "paint ", "tone " };
    for (size_t i = 0; light != NULL && i < sizeof GONE / sizeof GONE[0]; ++i) CHECK(strstr((char *)light, GONE[i]) == NULL, "stage 1 keeps the CD road's '%s': %s", GONE[i], (char *)light);
    CHECK(light != NULL && strstr((char *)light, "sun -28") != NULL && strstr((char *)light, "snow 1") != NULL, "sun and snow stay: %s", (char *)light);
    free(light);
    light = project_file(dir, "piece/track_light/AW0013.txt", &n);   /* stage 3's road is the CD's: its lines still fit */
    CHECK(light != NULL && strstr((char *)light, "tunnel 3 9") != NULL && strstr((char *)light, "lamp 7 90") != NULL && strstr((char *)light, "paint 7 1 2 3") != NULL, "a CD stage keeps its places: %s", light != NULL ? (char *)light : "");
    free(light);
    uint8_t *card = project_file(dir, "piece/card.png", &n);
    PngImage img = { 0 };
    CHECK(card != NULL && png_read(card, n, &img) == PNG_OK && img.width == 208 && img.height == 127, "the card picture: %ux%u", (unsigned)img.width, (unsigned)img.height);
    png_free(img.pixels);
    free(card);

    char zip[900];
    CHECK(aw6_project_build(dir, zip, sizeof zip, why, sizeof why), "build: %s", why);
    uint8_t *bytes = bytes_of(zip, &n);
    FileSet set;
    zip_files(bytes, n, &set);
    CHECK(set.count > 0 && strcmp(set.file[0].name, "mod.ini") == 0, "mod.ini first");
    const SetFile *packed = fileset_find(&set, "SIMDATA/MISC/AW0011.TRI"), *readme = fileset_find(&set, "README.txt");
    size_t kept_len = 0;
    uint8_t *kept = project_file(dir, "piece/SIMDATA/MISC/AW0011.TRI", &kept_len);
    CHECK(packed != NULL && kept != NULL && packed->size == kept_len && memcmp(packed->data, kept, kept_len) == 0, "the TRI as it is");
    CHECK(readme != NULL && memmem(readme->data, readme->size, "by nobody", 9) != NULL, "the README");
    CHECK(fileset_find(&set, "card.png") != NULL && fileset_find(&set, "track_light/AW0011.txt") != NULL, "card and light");
    free(kept), free(bytes);
    fileset_free(&set);

    in_studio(dir);
    build_off_the_thread(dir);

    char again[700];
    CHECK(import(entry(s, "tracks1/t01"), cd, again, sizeof again, why, sizeof why), "a second import: %s", why);
    CHECK(strcmp(again, dir) != 0 && strcmp(ini(again, "stem"), "AW002") == 0, "another folder and stem: %s %s", again, ini(again, "stem"));
}

static void check_circuit(const Aw6Scan *s, const char *cd)
{
    char dir[700], why[300] = "", zip[900];
    CHECK(import(entry(s, "tracks2/t02"), cd, dir, sizeof dir, why, sizeof why), "import a circuit: %s", why);
    CHECK(strcmp(ini(dir, "kind"), "circuit") == 0 && strcmp(ini(dir, "segments"), "1") == 0 && strcmp(ini(dir, "laps"), "short") == 0   /* TR3 is one of the CD's short ones */ && ini(dir, "traits_from")[0] == '\0',
          "a circuit: kind '%s' laps '%s'", ini(dir, "kind"), ini(dir, "laps"));
    CHECK(aw6_project_build(dir, zip, sizeof zip, why, sizeof why), "build it: %s", why);
    CHECK(!aw6_project_save(dir, "Ring", "", "dusk", why, sizeof why) && strstr(why, "dusk art") != NULL, "no dusk without its art: %s", why);
    CHECK(aw6_project_save(dir, "Ring", "", "day", why, sizeof why), "day alone: %s", why);
}

static void check_refusals(const Aw6Scan *s, const char *cd)
{
    char dir[700], why[300] = "";
    CHECK(!import(entry(s, "tracks2/t03"), cd, dir, sizeof dir, why, sizeof why) && why[0] != '\0', "a file that is no track is refused: %s", why);
    CHECK(access(dir, F_OK) != 0, "and nothing is left: %s", dir);
    CHECK(!import(entry(s, "tracks1/t01"), at("empty"), dir, sizeof dir, why, sizeof why) && strstr(why, "AL1") != NULL, "without the CD's base: %s", why);
    CHECK(access(dir, F_OK) != 0, "and nothing is left: %s", dir);
}

static const Aw6Row *row_of(const Aw6List *l, const char *folder)
{
    for (int i = 0; i < l->count; ++i)
        if (strcmp(l->scan.entry[l->row[i].entry].folder, folder) == 0) return &l->row[i];
    CHECK(0, "no row of %s", folder);
    return NULL;
}

/* what the Import window lists, and what ticking rows and importing them does */
static void check_list(const char *cd)
{
    Aw6List l;
    char why[160] = "";
    CHECK(!aw6_list_open(at("empty"), cd, &l, why, sizeof why) && why[0] != '\0', "a folder with no tracks: %s", why);
    CHECK(aw6_list_open(at("aw6"), cd, &l, why, sizeof why), "list: %s", why);
    CHECK(l.count == 4, "a row an entry: %d", l.count);
    const Aw6Row *pine = row_of(&l, "tracks1/t01"), *ring = row_of(&l, "tracks2/t02"), *city = row_of(&l, "tracks2/t03"), *other = row_of(&l, "tracks2/t04");
    if (pine == NULL || ring == NULL || city == NULL || other == NULL) return;
    CHECK(strcmp(pine->base, "AL1") == 0 && strcmp(pine->stages, "1, 2") == 0 && pine->state[0] == '\0', "stage: '%s' '%s' '%s'", pine->base, pine->stages, pine->state);
    CHECK(strcmp(ring->base, "TR3") == 0 && ring->stages[0] == '\0' && ring->state[0] == '\0', "circuit: '%s' '%s' '%s'", ring->base, ring->stages, ring->state);
    CHECK(strstr(city->state, "CY1") != NULL, "the CD has no such track: '%s'", city->state);
    CHECK(strstr(other->state, "no CD track") != NULL, "no base: '%s'", other->state);

    char aw6[700], port[700], tracks[700];
    snprintf(aw6, sizeof aw6, "%s", at("aw6")), snprintf(port, sizeof port, "%s", at("port")), snprintf(tracks, sizeof tracks, "%s", at("listed/tracks"));
    const Aw6From from = { aw6, cd, port };
    mkdir(at("listed"), 0777);
    CHECK(!aw6_list_import_next(&l, &from, tracks), "nothing ticked, nothing imported");
    for (int i = 0; i < l.count; ++i) l.row[i].ticked = 1;
    CHECK(aw6_list_waiting(&l) == 2, "a refused row is not imported: %d", aw6_list_waiting(&l));
    int made = 0;
    while (made < 5 && aw6_list_import_next(&l, &from, tracks)) ++made;
    CHECK(made == 2 && aw6_list_waiting(&l) == 0, "both ready rows: %d", made);
    CHECK(strncmp(pine->result, "imported", 8) == 0 && strncmp(ring->result, "imported", 8) == 0, "what was done: '%s' '%s'", pine->result, ring->result);
    CHECK(access(at("listed/tracks/pine-run/project.ini"), F_OK) == 0, "the project");
    aw6_list_free(&l);
}

/* for editor_import_race.sh: the synthetic disc in `workspace`, its stage and its circuit imported over a real CD; prints the projects' folders */
static int pick(const char *cd, const char *port, const char *workspace)
{
    snprintf(g_root, sizeof g_root, "%s", workspace);
    make_disc();
    Aw6Scan s;
    char why[600] = "", dir[700];
    if (!aw6_scan(at("aw6"), AW6_MANIFEST, AW6_MANIFEST_COUNT, 1, &s, why, sizeof why)) return fprintf(stderr, "scan: %s\n", why), 1;
    const Aw6From from = { at("aw6"), cd, port };
    static const char *const FOLDER[] = { "tracks1/t01", "tracks2/t02" };
    for (int i = 0; i < 2; ++i) {
        Aw6Report report;
        const Aw6Entry *e = entry(&s, FOLDER[i]);
        if (e == NULL || !aw6_import(&from, e, 0, at("tracks"), dir, sizeof dir, &report, why, sizeof why)) return fprintf(stderr, "%s: %s\n", FOLDER[i], why), 1;
        puts(dir);
    }
    aw6_scan_free(&s);
    return 0;
}

/* for editor_import_card.sh: the synthetic disc and CD in `workspace` and its stage imported; prints the project's folder */
static int make_one(const char *workspace, const char *repo)
{
    snprintf(g_root, sizeof g_root, "%s", workspace);
    make_cd(repo);
    make_disc();
    mkdir(at("ws"), 0777);
    Aw6Scan s;
    char why[600] = "", dir[700] = "", cd[700];
    snprintf(cd, sizeof cd, "%s", at("cd"));
    if (!aw6_scan(at("aw6"), AW6_MANIFEST, AW6_MANIFEST_COUNT, 1, &s, why, sizeof why)) return fprintf(stderr, "scan: %s\n", why), 1;
    const Aw6Entry *e = entry(&s, "tracks1/t01");
    if (e == NULL || !import(e, cd, dir, sizeof dir, why, sizeof why)) return fprintf(stderr, "import: %s\n", why), 1;
    puts(dir);
    aw6_scan_free(&s);
    return g_fail != 0;
}

/* the game reads what is left of each real light file of the port once the CD road's places are out: nothing by node, nothing that needed it */
static void check_real_light(const Aw6Scan *s, const char *cd, const char *repo)
{
    static const char *const ROOTS[] = { "AL1", "AL2", "AL3", "CL1", "CL2", "CL3", "CY1", "CY2", "CY3", "TR1", "TR2", "TR3", "TR4", "TR5", "TR6", "TR7" };
    for (size_t i = 0; i < sizeof ROOTS / sizeof ROOTS[0]; ++i) {
        char path[900], header[16];
        size_t len = 0;
        snprintf(path, sizeof path, "%s/data/track_light/%s.txt", repo, ROOTS[i]);
        char *text = (char *)bytes_of(path, &len);
        snprintf(header, sizeof header, "\ntrack %s", ROOTS[i]);
        char *at_header = text != NULL ? strstr(text, header) : NULL;
        CHECK(at_header != NULL, "the real light of %s", ROOTS[i]);
        if (at_header != NULL) {
            memcpy(at_header, "\ntrack AL1", 10);   /* the same length: the disc's stage 1 takes it as AL1's */
            put("port/track_light/AL1.txt", (const uint8_t *)text, len);
            char dir[700], why[300] = "", rel[64];
            CHECK(import(entry(s, "tracks1/t01"), cd, dir, sizeof dir, why, sizeof why), "import with %s's light: %s", ROOTS[i], why);
            const char *stem = ini(dir, "stem");
            char track[16];
            snprintf(track, sizeof track, "%s1", stem);
            snprintf(rel, sizeof rel, "piece/track_light/%s.txt", track);
            size_t n = 0;
            char *light = (char *)project_file(dir, rel, &n);
            for (const char *letter = "ABC"; light != NULL && *letter != '\0'; ++letter) {
                TrackLightFile file = { 0 };
                int bad = 0;
                const int ok = track_light_track_parse(light, n, track, *letter, 64 * TRI_NODES_PER_SEGMENT, &file, &bad);
                CHECK(ok, "%s time %c: the game refuses line %d", ROOTS[i], *letter, bad);
                if (ok) track_light_file_free(&file);
            }
            free(light);
        }
        free(text);
    }
}

int main(int argc, char **argv)
{
    if (argc == 4 && strcmp(argv[1], "--make") == 0) return make_one(argv[2], argv[3]);
    if (argc == 4 && strcmp(argv[1], "--tree") == 0) {   /* for editor_import_wizard.sh: the synthetic disc and CD in DIR */
        snprintf(g_root, sizeof g_root, "%s", argv[2]);
        make_cd(argv[3]);
        make_disc();
        puts_to("cd/SIMDATA/CARFAMS/none.txt", "");   /* what Studio takes for the game's files */
        /* a title as long as a README may give, for the window's Title column */
        puts_to("aw6/tracks2/t02/readme.txt", "Crazy City 1 (remake of City segment 1), the harbour way\nby nobody\n");
        return g_fail != 0;
    }
    if (argc == 5 && strcmp(argv[1], "--pick") == 0) return pick(argv[2], argv[3], argv[4]);
    const char *tmp = getenv("TMPDIR");
    snprintf(g_root, sizeof g_root, "%s/aw6-import-XXXXXX", tmp != NULL && tmp[0] != '\0' ? tmp : "/tmp");
    if (argc < 2 || mkdtemp(g_root) == NULL) return fprintf(stderr, "no scratch folder\n"), 1;
    make_cd(argv[1]);
    make_disc();
    mkdir(at("empty"), 0777);
    mkdir(at("ws"), 0777);   /* the workspace: Studio makes it before an import */
    char cd[700], why[160] = "";
    snprintf(cd, sizeof cd, "%s", at("cd"));
    Aw6Scan s;
    CHECK(aw6_scan(at("aw6"), AW6_MANIFEST, AW6_MANIFEST_COUNT, 1, &s, why, sizeof why) && s.count == 4, "scan: %d %s", s.count, why);
    if (g_fail == 0) {
        check_stage(&s, cd);
        check_circuit(&s, cd);
        check_refusals(&s, cd);
        check_real_light(&s, cd, argv[1]);
        check_list(cd);
        aw6_scan_free(&s);
    }
    if (g_fail == 0) printf("ok\n"), fsio_remove_tree(g_root);
    return g_fail != 0;
}
