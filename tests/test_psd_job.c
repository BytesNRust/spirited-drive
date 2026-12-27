/* Convert PSD (editor/psd_job.c): small PSDs written here; the flows are the real ones: found without case, converted in a thread into the project, a failure
 * leaving the project as it was, the dash too, an older dash colour going, a PSD folder left untouched. */
#include "psd_job.h"

#include "formats/car_mask_codec.h"
#include "formats/png.h"
#include "psd_fixture.h"
#include "test.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <utime.h>
#include <unistd.h>

enum { W = 4 };

static char root[400];

static void path_of(char *out, size_t cap, const char *rel)
{
    snprintf(out, cap, "%s/%s", root, rel);
}

static int put_bytes(const char *rel, const uint8_t *bytes, size_t n)
{
    char p[700];
    path_of(p, sizeof p, rel);
    FILE *f = fopen(p, "wb");
    if (f == NULL) return 0;
    const int ok = fwrite(bytes, 1, n, f) == n;
    return fclose(f) == 0 && ok;
}

static int put(const char *rel, const char *text)
{
    return put_bytes(rel, (const uint8_t *)text, strlen(text));
}

static void dir_of(const char *rel)
{
    char p[700];
    path_of(p, sizeof p, rel);
    mkdir(p, 0755);
}

static int exists(const char *rel)
{
    char p[700];
    path_of(p, sizeof p, rel);
    return access(p, F_OK) == 0;
}

static int content_is(const char *rel, const char *text)
{
    char p[700], bytes[200] = "";
    path_of(p, sizeof p, rel);
    FILE *f = fopen(p, "rb");
    if (f == NULL) return 0;
    const size_t n = fread(bytes, 1, sizeof bytes - 1, f);
    fclose(f);
    bytes[n] = '\0';
    return strcmp(bytes, text) == 0;
}

/* the grey of texel x of mask PNG `rel`, -1 when it is not a PNG */
static int grey_at(const char *rel, int x)
{
    char p[700];
    path_of(p, sizeof p, rel);
    FILE *f = fopen(p, "rb");
    if (f == NULL) return -1;
    uint8_t bytes[4096];
    const size_t n = fread(bytes, 1, sizeof bytes, f);
    fclose(f);
    PngImage img;
    if (png_read(bytes, n, &img) != PNG_OK) return -1;
    const int v = img.indexed ? img.palette[img.pixels[x] * 3] : img.pixels[x * 4];
    png_free(img.pixels);
    return v;
}

static const uint8_t SIDE[W][4] = { { 255, 255, 255, 0 }, { 20, 40, 220, 255 }, { 20, 220, 40, 255 }, { 255, 0, 255, 255 } };   /* paint, shine, body, black */

static void put_side_psd(const char *rel)
{
    FxLayer l[1] = { { "mask", NULL, 0, 0, 0, W, 1, &SIDE[0][0], 0, 1, 0 } };
    FxBuf f = fx_psd(W, 1, l, 1, 8, 3, 1);
    CHECK(put_bytes(rel, f.p, f.n));
    free(f.p);
}

static void put_dash_psd(const char *rel, int with_colour)
{
    static const uint8_t M[W][4] = { { 0, 0, 255, 255 }, { 0, 255, 0, 255 }, { 255, 255, 255, 255 }, { 0, 0, 0, 255 } };
    static const uint8_t C[W][4] = { { 0 }, { 0 }, { 10, 200, 30, 255 }, { 0 } };
    FxLayer l[2] = { { "mask", NULL, 0, 0, 0, W, 1, &M[0][0], 0, 1, 0 }, { "color", NULL, 0, 0, 0, W, 1, &C[0][0], 0, 1, 0 } };
    FxBuf f = fx_psd(W, 1, l, with_colour ? 2 : 1, 8, 3, 1);
    CHECK(put_bytes(rel, f.p, f.n));
    free(f.p);
}

static void run_to_end(PsdJob *job)
{
    for (int i = 0; i < 40000 && psd_job_poll(job); i++) usleep(5000);
}

static char psd_dir[500], piece[500];

/* the legacy project: <piece>/car_masks/<folder>/ and <piece>/dash_masks/<folder>/ */
static int start(PsdJob *job, const char *folder, char *why, size_t why_cap)
{
    char masks[700], dash[700];
    snprintf(masks, sizeof masks, "%s/car_masks/%s", piece, folder);
    snprintf(dash, sizeof dash, "%s/dash_masks/%s", piece, folder);
    return psd_job_start(job, psd_dir, folder, masks, dash, why, why_cap);
}

static void setup(void)
{
    const char *dirs[] = { "psd", "psd/TSupra", "proj", "proj/car_masks", "proj/car_masks/TSUPRA" };
    for (size_t i = 0; i < sizeof dirs / sizeof dirs[0]; i++) dir_of(dirs[i]);
    put_side_psd("psd/TSupra/side.psd");
    put_side_psd("psd/TSupra/frnt.psd");
    put_side_psd("psd/TSupra/side.before-1603.psd");
    path_of(psd_dir, sizeof psd_dir, "psd/TSupra"), path_of(piece, sizeof piece, "proj");
}

static void test_find(void)
{
    char out[600], psd[600];
    path_of(psd, sizeof psd, "psd");
    CHECK(psd_job_find(psd, "TSUPRA", out, sizeof out) && strstr(out, "/psd/TSupra") != NULL);   /* the folder says TSupra, the project TSUPRA */
    CHECK(!psd_job_find(psd, "NOPE", out, sizeof out));
    CHECK(!psd_job_find("/no/such/root", "TSUPRA", out, sizeof out));
}

static void test_body_masks(void)
{
    PsdJob job;
    char why[300];
    psd_job_init(&job);
    put("proj/car_masks/TSUPRA/side_mask.png", "the old side");
    put("proj/car_masks/TSUPRA/mine_mask.png", "not in any PSD");
    CHECK(start(&job, "TSUPRA", why, sizeof why));
    CHECK(psd_job_busy(&job));
    run_to_end(&job);
    CHECK(job.finished && job.ok);
    CHECK_EQ_INT(job.masks, 2);   /* side and frnt: a backup is not a texture */
    CHECK_EQ_INT(grey_at("proj/car_masks/TSUPRA/side_mask.png", 1), CAR_MASK_SHINE);   /* the old file is replaced by the PSD's mask */
    CHECK_EQ_INT(grey_at("proj/car_masks/TSUPRA/frnt_mask.png", 3), CAR_MASK_BLACK);
    CHECK(content_is("proj/car_masks/TSUPRA/mine_mask.png", "not in any PSD"));   /* a mask no PSD makes stays */
    CHECK(!exists("proj/car_masks/TSUPRA/side.before-1603_mask.png"));
    CHECK(!exists("proj/dash_masks"));                                           /* no dash.psd: no dash folder */
    CHECK(strstr(job.text, "2 masks") != NULL);
    CHECK(job.scratch[0] == '\0');                                               /* the scratch folder is gone */
    CHECK(exists("psd/TSupra/side.psd"));                                        /* the PSDs untouched */
    psd_job_free(&job);
}

static void test_failure_leaves_the_project(void)
{
    PsdJob job;
    char why[300];
    psd_job_init(&job);
    put("proj/car_masks/TSUPRA/side_mask.png", "the old side");
    char old[700];
    path_of(old, sizeof old, "proj/car_masks/TSUPRA/frnt_mask.png");
    unlink(old);
    put("psd/TSupra/broken.psd", "this is not a PSD");
    CHECK(start(&job, "TSUPRA", why, sizeof why));
    run_to_end(&job);
    CHECK(job.finished && !job.ok);
    CHECK(strstr(job.text, "broken.psd") != NULL);                                /* the file that could not be read is named */
    CHECK(content_is("proj/car_masks/TSUPRA/side_mask.png", "the old side"));     /* the project as it was */
    CHECK(!exists("proj/car_masks/TSUPRA/frnt_mask.png"));
    CHECK(job.scratch[0] == '\0');
    path_of(old, sizeof old, "psd/TSupra/broken.psd");
    unlink(old);
    psd_job_free(&job);
}

static void test_dash(void)
{
    PsdJob job;
    char why[300];
    psd_job_init(&job);
    put_dash_psd("psd/TSupra/dash.psd", 1);
    CHECK(start(&job, "TSUPRA", why, sizeof why));
    run_to_end(&job);
    CHECK(job.finished && job.ok);
    CHECK_EQ_INT(job.dash_files, 2);
    CHECK(exists("proj/dash_masks/TSUPRA/dash_mask.png") && exists("proj/dash_masks/TSUPRA/dash_color.png"));
    CHECK(!exists("proj/car_masks/TSUPRA/dash_mask.png"));                       /* the dash goes to its own folder */
    CHECK(strstr(job.text, "dash") != NULL);
    /* a dash.psd with no colour layer: the colour of the older conversion goes */
    put_dash_psd("psd/TSupra/dash.psd", 0);
    CHECK(start(&job, "TSUPRA", why, sizeof why));
    CHECK(!start(&job, "TSUPRA", why, sizeof why) && strstr(why, "already") != NULL);   /* busy: a second start is refused */
    run_to_end(&job);
    CHECK(job.ok && job.dash_files == 1);
    CHECK(exists("proj/dash_masks/TSUPRA/dash_mask.png") && !exists("proj/dash_masks/TSUPRA/dash_color.png"));
    psd_job_free(&job);
}

static void test_stop(void)
{
    PsdJob job;
    char why[300];
    psd_job_init(&job);
    CHECK(start(&job, "TSUPRA", why, sizeof why));
    psd_job_stop(&job);   /* ends at once, the project untouched, and says so */
    CHECK(!psd_job_busy(&job) && job.finished && !job.ok && strstr(job.text, "stopped") != NULL);
    psd_job_free(&job);
}

static void test_half_written_never(void)
{
    PsdJob job;
    char why[300];
    psd_job_init(&job);
    put("proj/car_masks/TSUPRA/side_mask.png", "the old side");
    char p[700];
    path_of(p, sizeof p, "proj/dash_masks/TSUPRA/dash_mask.png"), unlink(p);
    path_of(p, sizeof p, "proj/dash_masks/TSUPRA"), rmdir(p);
    path_of(p, sizeof p, "proj/dash_masks"), rmdir(p);
    CHECK(put("proj/dash_masks", "a file in the way"));
    CHECK(start(&job, "TSUPRA", why, sizeof why));
    run_to_end(&job);
    CHECK(job.finished && !job.ok && strstr(job.text, "nothing was changed") != NULL);
    CHECK(content_is("proj/car_masks/TSUPRA/side_mask.png", "the old side"));
    CHECK(!exists("proj/car_masks/TSUPRA/frnt_mask.png.psdtmp") && !exists("proj/car_masks/TSUPRA/side_mask.png.psdtmp"));
    path_of(p, sizeof p, "proj/dash_masks"), unlink(p);
    psd_job_free(&job);
    CHECK(!start(&job, "../x", why, sizeof why) && strstr(why, "too long") != NULL);   /* a folder name that is not one */
    psd_job_free(&job);
}

static void test_kit(void)
{
    PsdJob job;
    char why[300], masks[700], dash[700];
    path_of(masks, sizeof masks, "kit/art-generated/car_masks"), path_of(dash, sizeof dash, "kit/art-generated/dash_masks");
    dir_of("kit");   /* nothing of art-generated/ is there yet: the job makes the folders */
    psd_job_init(&job);
    put_dash_psd("psd/TSupra/dash.psd", 1);
    CHECK(psd_job_start(&job, psd_dir, "TSUPRA", masks, dash, why, sizeof why));
    run_to_end(&job);
    CHECK(job.finished && job.ok);
    CHECK(exists("kit/art-generated/car_masks/side_mask.png") && exists("kit/art-generated/car_masks/frnt_mask.png"));   /* flat: no folder of the car's name */
    CHECK(exists("kit/art-generated/dash_masks/dash_mask.png") && exists("kit/art-generated/dash_masks/dash_color.png"));
    CHECK(!exists("kit/art-generated/.generated.tsv"));   /* nothing is kept about what was made */
    put_dash_psd("psd/TSupra/dash.psd", 0);
    path_of(masks, sizeof masks, "kit/art-generated/car_masks"), path_of(dash, sizeof dash, "kit/art-generated/dash_masks");
    CHECK(psd_job_start(&job, psd_dir, "TSUPRA", masks, dash, why, sizeof why));
    run_to_end(&job);
    CHECK(job.ok && !exists("kit/art-generated/dash_masks/dash_color.png"));
    psd_job_free(&job);
}

/* generated files are the PSDs' output: one changed by hand is written again, and the dash's colour goes with a dash.psd that has none */
static void test_edit_is_rewritten(void)
{
    PsdJob job;
    char why[300], masks[700], dash[700];
    path_of(masks, sizeof masks, "kit4/art-generated/car_masks"), path_of(dash, sizeof dash, "kit4/art-generated/dash_masks");
    dir_of("kit4");
    put_dash_psd("psd/TSupra/dash.psd", 1);
    psd_job_init(&job);
    CHECK(psd_job_start(&job, psd_dir, "TSUPRA", masks, dash, why, sizeof why));
    run_to_end(&job);
    CHECK(job.ok);
    put("kit4/art-generated/car_masks/side_mask.png", "touched up in GIMP");
    put("kit4/art-generated/dash_masks/dash_color.png", "colour edited");
    put_dash_psd("psd/TSupra/dash.psd", 0);
    CHECK(psd_job_start(&job, psd_dir, "TSUPRA", masks, dash, why, sizeof why));
    run_to_end(&job);
    CHECK(job.ok && job.masks == 2);
    CHECK(!content_is("kit4/art-generated/car_masks/side_mask.png", "touched up in GIMP"));
    CHECK(!exists("kit4/art-generated/dash_masks/dash_color.png"));
    psd_job_free(&job);
}

/* a conversion that gives what is there already writes nothing: on a synced workspace a rewritten file is a file to send again. A PNG older than its PSD gets its time brought up
 * (once), its content left where it is. The times are set by hand, no waiting. */
static void set_time(const char *rel, time_t when)
{
    char p[700];
    path_of(p, sizeof p, rel);
    const struct utimbuf t = { when, when };
    CHECK(utime(p, &t) == 0);
}

static struct stat stat_of(const char *rel)
{
    char p[700];
    struct stat st;
    memset(&st, 0, sizeof st);
    path_of(p, sizeof p, rel);
    CHECK(stat(p, &st) == 0);
    return st;
}

static void test_unchanged_not_rewritten(void)
{
    static const char *const OUT[] = { "kit6/art-generated/car_masks/side_mask.png", "kit6/art-generated/car_masks/frnt_mask.png", "kit6/art-generated/dash_masks/dash_mask.png",
                                       "kit6/art-generated/dash_masks/dash_color.png" };
    static const char *const PSD[] = { "psd/TSupra/side.psd", "psd/TSupra/frnt.psd", "psd/TSupra/dash.psd" };
    enum { PNGS = 4, PSD_AT = 1000000, MADE_AT = 2000000, OLD_AT = 500000 };
    PsdJob job;
    char why[300], masks[700], dash[700];
    path_of(masks, sizeof masks, "kit6/art-generated/car_masks"), path_of(dash, sizeof dash, "kit6/art-generated/dash_masks");
    dir_of("kit6");
    put_dash_psd("psd/TSupra/dash.psd", 1);
    psd_job_init(&job);
    CHECK(psd_job_start(&job, psd_dir, "TSUPRA", masks, dash, why, sizeof why));
    run_to_end(&job);
    CHECK(job.ok);
    for (int i = 0; i < 3; i++) set_time(PSD[i], PSD_AT);
    struct stat before[PNGS];
    for (int i = 0; i < PNGS; i++) set_time(OUT[i], MADE_AT), before[i] = stat_of(OUT[i]);
    for (int again = 0; again < 2; again++) {
        CHECK(psd_job_start(&job, psd_dir, "TSUPRA", masks, dash, why, sizeof why));
        run_to_end(&job);
        CHECK(job.ok);
        CHECK_EQ_INT(job.masks, 2);   /* the words count them as before */
        for (int i = 0; i < PNGS; i++) {
            const struct stat now = stat_of(OUT[i]);
            CHECK(now.st_ino == before[i].st_ino && now.st_mtime == (time_t)MADE_AT);
        }
    }
    for (int i = 0; i < PNGS; i++) set_time(OUT[i], OLD_AT);
    CHECK(psd_job_start(&job, psd_dir, "TSUPRA", masks, dash, why, sizeof why));
    run_to_end(&job);
    CHECK(job.ok);
    for (int i = 0; i < PNGS; i++) {
        const struct stat now = stat_of(OUT[i]);
        CHECK(now.st_ino == before[i].st_ino && now.st_mtime > (time_t)PSD_AT);
    }
    psd_job_free(&job);
}

static void remove_tree(void)
{
    char cmd[700];
    snprintf(cmd, sizeof cmd, "find '%s' -depth -delete", root);
    if (system(cmd) != 0) fprintf(stderr, "could not remove %s\n", root);
}

int main(void)
{
    const char *tmp = getenv("TMPDIR");
    snprintf(root, sizeof root, "%s/tnfs-psd-job-XXXXXX", tmp != NULL && tmp[0] != '\0' ? tmp : "/tmp");
    if (mkdtemp(root) == NULL) {
        fprintf(stderr, "no scratch folder\n");
        return 1;
    }
    setup();
    test_find();
    test_body_masks();
    test_failure_leaves_the_project();
    test_dash();
    test_stop();
    test_half_written_never();
    test_kit();
    test_edit_is_rewritten();
    test_unchanged_not_rewritten();
    remove_tree();
    return TEST_REPORT();
}
