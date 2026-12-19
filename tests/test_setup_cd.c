/* SPDX-License-Identifier: GPL-3.0-or-later */
/* RecompLauncher's Easy Setup step (launcher/setup_cd.h) on made-up files: a whole folder and an image copied with progress lines and exit 0, a wrong CD refused with
 * "wrong-input game <reason>" and nothing copied, an image that cannot be read, a copy that fails (its reason is the last line). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "formats/sha256.h"
#include "iso_build.h"
#include "setup_cd.h"
#include "test.h"
#include "test_tmp.h"

static char base[256];
static char hex[2][65];
static DataFile manifest[2];
static const char *const TEXT[2] = { "the exe", "a track's bytes" };

static void digest(const char *text, char out[65])
{
    Sha256 s;
    sha256_init(&s);
    sha256_update(&s, text, strlen(text));
    sha256_hex(&s, out);
}

static void put(const char *path, const char *text)
{
    FILE *f = fopen(path, "wb");
    CHECK(f != NULL);
    if (f != NULL) fputs(text, f), fclose(f);
}

static void path_in(char *out, size_t cap, const char *rel) { snprintf(out, cap, "%s/%s", base, rel); }

static void make_folder(const char *name, const char *track)
{
    char p[600];
    path_in(p, sizeof p, name);
    mkdir(p, 0755);
    snprintf(p, sizeof p, "%s/%s/GAME.EXE", base, name);
    put(p, TEXT[0]);
    snprintf(p, sizeof p, "%s/%s/SIMDATA", base, name);
    mkdir(p, 0755);
    snprintf(p, sizeof p, "%s/%s/SIMDATA/TRACK.TRI", base, name);
    put(p, track);
}

static int there(const char *rel)
{
    char p[600];
    struct stat st;
    path_in(p, sizeof p, rel);
    return stat(p, &st) == 0;
}

/* runs the step on `source` into `dest` (both under base); the lines it said are in `said` */
static char said[4000];
static int run(const char *source, const char *dest)
{
    char from[600], to[600];
    path_in(from, sizeof from, source);
    path_in(to, sizeof to, dest);
    FILE *out = tmpfile();
    CHECK(out != NULL);
    if (out == NULL) return -1;
    const int code = setup_cd_run(from, to, manifest, 2, out);
    rewind(out);
    const size_t n = fread(said, 1, sizeof said - 1, out);
    said[n] = '\0';
    fclose(out);
    return code;
}

/* the last line said, without its end */
static const char *last_line(void)
{
    size_t n = strlen(said);
    while (n > 0 && said[n - 1] == '\n') said[--n] = '\0';
    const char *nl = strrchr(said, '\n');
    return nl != NULL ? nl + 1 : said;
}

static void whole_folder(void)
{
    make_folder("cd", TEXT[1]);
    CHECK_EQ_INT(run("cd", "installed"), SETUP_CD_OK);
    CHECK(there("installed/GAME.EXE") && there("installed/SIMDATA/TRACK.TRI"));
    CHECK(strstr(said, "progress 0") != NULL);                       /* it began */
    CHECK(strstr(said, "wrong-input") == NULL);
    CHECK(strncmp(last_line(), "progress 1.00 ", 14) == 0);             /* and ended whole */
}

static void whole_image(void)
{
    const IsoBuildFile files[2] = { { "GAME.EXE", TEXT[0], strlen(TEXT[0]) }, { "SIMDATA/TRACK.TRI", TEXT[1], strlen(TEXT[1]) } };
    char image[600];
    path_in(image, sizeof image, "cd.iso");
    CHECK(iso_build(image, files, 2));
    CHECK_EQ_INT(run("cd.iso", "from-iso"), SETUP_CD_OK);
    CHECK(there("from-iso/SIMDATA/TRACK.TRI"));
}

static void wrong_cd(void)
{
    make_folder("other", "another track");
    CHECK_EQ_INT(run("other", "refused"), SETUP_CD_WRONG_INPUT);
    CHECK(strncmp(last_line(), "wrong-input game ", 17) == 0 && last_line()[17] != '\0');
    CHECK(!there("refused"));   /* nothing is copied, and nothing is asked: "use anyway" is for the Manager's window */
    char p[600];
    path_in(p, sizeof p, "empty");
    mkdir(p, 0755);
    CHECK_EQ_INT(run("empty", "none"), SETUP_CD_WRONG_INPUT);
    CHECK(strncmp(last_line(), "wrong-input game ", 17) == 0);
    CHECK_EQ_INT(run("not-there", "none"), SETUP_CD_WRONG_INPUT);   /* a path that is nothing */
    CHECK(!there("none"));
}

static void unreadable_image(void)
{
    char p[600];
    path_in(p, sizeof p, "cut.iso");
    put(p, "not an image");
    CHECK_EQ_INT(run("cut.iso", "cut"), SETUP_CD_WRONG_INPUT);
    CHECK(strncmp(last_line(), "wrong-input game ", 17) == 0);
}

static void copy_fails(void)
{
    char p[600];
    path_in(p, sizeof p, "a-file");
    put(p, "x");
    CHECK_EQ_INT(run("cd", "a-file/installed"), SETUP_CD_FAILED);
    CHECK(strstr(said, "wrong-input") == NULL);
    CHECK(last_line()[0] != '\0' && strncmp(last_line(), "progress 1.00 ", 14) != 0);   /* the reason is last */
}

int main(void)
{
    test_tmp_template(base, sizeof base, "tnfs_setup_cd_XXXXXX");
    CHECK(mkdtemp(base) != NULL);
    for (int i = 0; i < 2; i++) digest(TEXT[i], hex[i]);
    manifest[0] = (DataFile){ "GAME.EXE", (long)strlen(TEXT[0]), hex[0] };
    manifest[1] = (DataFile){ "SIMDATA/TRACK.TRI", (long)strlen(TEXT[1]), hex[1] };
    whole_folder();
    whole_image();
    wrong_cd();
    unreadable_image();
    copy_fails();
    return TEST_REPORT();
}
