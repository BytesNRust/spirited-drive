/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Manager's CD install engine (launcher/cd_install.h) on made-up files: a folder and an image copied whole, an unexpected copy refused and then used anyway,
 * an unreadable image, a destination that cannot be made, and a cancel. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include <SDL3/SDL_timer.h>

#include "cd_install.h"
#include "formats/sha256.h"
#include "iso_build.h"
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

static bool there(const char *rel)
{
    char p[600];
    struct stat st;
    path_in(p, sizeof p, rel);
    return stat(p, &st) == 0;
}

/* the state the job comes to rest in (not checking, not copying) */
static CdInstallSnapshot settle(CdInstall *job)
{
    CdInstallSnapshot s;
    for (int i = 0; i < 2000; i++) {
        cd_install_snapshot(job, &s);
        if (s.state != CD_INSTALL_CHECKING && s.state != CD_INSTALL_COPYING) break;
        SDL_Delay(5);
    }
    return s;
}

static CdInstall *start(const char *source, const char *dest)
{
    char from[600], to[600];
    path_in(from, sizeof from, source);
    path_in(to, sizeof to, dest);
    CdInstall *job = cd_install_start(from, to, manifest, 2);
    CHECK(job != NULL);
    return job;
}

static void whole_folder(void)
{
    make_folder("cd", TEXT[1]);
    CdInstall *job = start("cd", "installed");
    if (job == NULL) return;
    const CdInstallSnapshot s = settle(job);
    CHECK_EQ_INT(s.state, CD_INSTALL_DONE);
    CHECK_EQ_INT(s.iso, 0);
    CHECK_EQ_INT(s.total, (int)(strlen(TEXT[0]) + strlen(TEXT[1])));
    CHECK_EQ_INT(s.done, s.total);
    CHECK(s.file[0] != '\0');
    CHECK(there("installed/GAME.EXE"));
    CHECK(there("installed/SIMDATA/TRACK.TRI"));
    CHECK(!there("installed/.accepted"));
    cd_install_free(job);
}

static void whole_image(void)
{
    const IsoBuildFile files[2] = { { "GAME.EXE", TEXT[0], strlen(TEXT[0]) }, { "SIMDATA/TRACK.TRI", TEXT[1], strlen(TEXT[1]) } };
    char image[600];
    path_in(image, sizeof image, "cd.iso");
    CHECK(iso_build(image, files, 2));
    CdInstall *job = start("cd.iso", "from-iso");
    if (job == NULL) return;
    const CdInstallSnapshot s = settle(job);
    CHECK_EQ_INT(s.state, CD_INSTALL_DONE);
    CHECK_EQ_INT(s.iso, 1);
    CHECK_EQ_INT(s.done, s.total);
    CHECK(there("from-iso/SIMDATA/TRACK.TRI"));
    cd_install_free(job);
}

static void unexpected_then_anyway(void)
{
    make_folder("other", "another track");
    CdInstall *job = start("other", "anyway");
    if (job == NULL) return;
    CdInstallSnapshot s = settle(job);
    CHECK_EQ_INT(s.state, CD_INSTALL_UNEXPECTED);
    CHECK_EQ_INT(s.check.different, 1);
    CHECK(!there("anyway"));
    CHECK_EQ_INT(cd_install_use_anyway(job), 1);
    s = settle(job);
    CHECK_EQ_INT(s.state, CD_INSTALL_DONE);
    CHECK(there("anyway/.accepted"));
    cd_install_free(job);
}

static void nothing_of_the_game(void)
{
    char p[600];
    path_in(p, sizeof p, "empty");
    mkdir(p, 0755);
    CdInstall *job = start("empty", "none");
    if (job == NULL) return;
    CHECK_EQ_INT(settle(job).state, CD_INSTALL_UNEXPECTED);
    CHECK_EQ_INT(cd_install_use_anyway(job), 0);
    cd_install_free(job);
}

static void unreadable_image(void)
{
    char p[600];
    path_in(p, sizeof p, "cut.iso");
    put(p, "not an image");
    CdInstall *job = start("cut.iso", "cut");
    if (job == NULL) return;
    const CdInstallSnapshot s = settle(job);
    CHECK_EQ_INT(s.state, CD_INSTALL_UNREADABLE);
    CHECK(s.error[0] != '\0');
    cd_install_free(job);
}

static void copy_fails(void)
{
    char p[600];
    path_in(p, sizeof p, "a-file");
    put(p, "x");
    CdInstall *job = start("cd", "a-file/installed");
    if (job == NULL) return;
    const CdInstallSnapshot s = settle(job);
    CHECK_EQ_INT(s.state, CD_INSTALL_FAILED);
    CHECK(s.error[0] != '\0');
    cd_install_free(job);
}

static void cancelled(void)
{
    CdInstall *job = start("cd", "stopped");
    if (job == NULL) return;
    cd_install_cancel(job);   /* before or during the copy: either way nothing is kept */
    const CdInstallSnapshot s = settle(job);
    CHECK(s.state == CD_INSTALL_CANCELLED || s.state == CD_INSTALL_DONE);
    CHECK(there("stopped") == (s.state == CD_INSTALL_DONE));
    CHECK(!there("stopped.part"));
    cd_install_free(job);
}

int main(void)
{
    test_tmp_template(base, sizeof base, "tnfs_cd_install_XXXXXX");
    CHECK(mkdtemp(base) != NULL);
    for (int i = 0; i < 2; i++) digest(TEXT[i], hex[i]);
    manifest[0] = (DataFile){ "GAME.EXE", (long)strlen(TEXT[0]), hex[0] };
    manifest[1] = (DataFile){ "SIMDATA/TRACK.TRI", (long)strlen(TEXT[1]), hex[1] };
    whole_folder();
    whole_image();
    unexpected_then_anyway();
    nothing_of_the_game();
    unreadable_image();
    copy_fails();
    cancelled();
    char p[600];
    path_in(p, sizeof p, "installed");
    CHECK(cd_install_installed(p) == false);   /* made-up files: not the manifest's exe the game looks for */
    return TEST_REPORT();
}
