/* Settings > Sources (editor/sources.h): the verdict on a folder, on synthetic files only (no CD data); and the kept paths (editor/workspace.h). */
#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE
#define _DEFAULT_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "sources.h"
#include "workspace.h"

static int g_fail;
#define CHECK(c, ...) do { if (!(c)) { ++g_fail; fprintf(stderr, "FAIL line %d: ", __LINE__); fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); } } while (0)

static char g_root[256];

static const char *at(const char *rel)
{
    static char path[4][512];
    static int n;
    n = (n + 1) % 4;
    snprintf(path[n], sizeof path[n], "%s/%s", g_root, rel);
    return path[n];
}

static void put(const char *rel, const char *text)
{
    FILE *f = fopen(at(rel), "wb");
    if (f == NULL) return;
    fputs(text, f);
    fclose(f);
}

/* the digests of "exe\n" and "art\n" */
static const DataFile FAKE[] = {
    { "NFS_WIN.EXE", 4, "cd47d6ce8c25e5c92422bfc6e63ae848644460075916584426db7355a2d128a1" },
    { "FRONTEND/ART.QFS", 4, "e0a4e4d9746517c5c0252c10465c84c56aaa3b1094870231da81f05f63c9504e" },
};

int main(void)
{
    const char *tmp = getenv("TMPDIR");
    snprintf(g_root, sizeof g_root, "%s/src-test-XXXXXX", tmp != NULL && tmp[0] != '\0' ? tmp : "/tmp");
    if (mkdtemp(g_root) == NULL) return fprintf(stderr, "no scratch folder\n"), 1;
    mkdir(at("cd"), 0777);
    mkdir(at("cd/NFS"), 0777);
    mkdir(at("cd/NFS/FRONTEND"), 0777);
    mkdir(at("empty"), 0777);

    SourceCheck c;
    source_check_tnfs_against("", FAKE, 2, &c);
    CHECK(c.state == SOURCE_NONE, "no path: %s", c.text);
    source_check_tnfs_against(at("gone"), FAKE, 2, &c);
    CHECK(c.state == SOURCE_WRONG && strstr(c.text, "not there") != NULL, "a folder that is gone: %s", c.text);
    source_check_tnfs_against(at("empty"), FAKE, 2, &c);
    CHECK(c.state == SOURCE_WRONG && strstr(c.text, "NFS_WIN.EXE") != NULL, "an empty folder names the file: %s", c.text);

    put("cd/NFS/NFS_WIN.EXE", "exe\n");
    source_check_tnfs_against(at("cd"), FAKE, 2, &c);
    CHECK(c.state == SOURCE_USABLE && strstr(c.text, "FRONTEND/ART.QFS") != NULL, "a missing file is named: %d %s", c.state, c.text);
    CHECK(strstr(c.root, "/cd/NFS") != NULL, "the folder that holds the files: %s", c.root);
    put("cd/NFS/FRONTEND/ART.QFS", "art\n");
    source_check_tnfs_against(at("cd"), FAKE, 2, &c);
    CHECK(c.state == SOURCE_OK, "all there: %d %s", c.state, c.text);
    put("cd/NFS/NFS_WIN.EXE", "EXE\n");
    source_check_tnfs_against(at("cd"), FAKE, 2, &c);
    CHECK(c.state == SOURCE_WRONG && strstr(c.text, "NFS_WIN.EXE") != NULL, "another exe: %d %s", c.state, c.text);

    source_check(SOURCE_AW6, at("empty"), &c);
    CHECK(c.state == SOURCE_WRONG, "an empty folder is not Action Ware 6 (the scan: test_editor_aw6.c): %s", c.text);
    source_check(SOURCE_NFS3, at("gone"), &c);
    CHECK(c.state == SOURCE_WRONG, "NFS3 gone: %s", c.text);
    source_check(SOURCE_NFS2, at("empty"), &c);
    CHECK(c.state == SOURCE_UNCHECKED && strcmp(source_key(SOURCE_NFS2), "nfs2") == 0, "an NFS II folder is read by Import: %d %s", c.state, c.text);

    /* the kept paths: each save keeps the others */
    char file[512], got[512];
    snprintf(file, sizeof file, "%s", at("workspace.txt"));
    workspace_load_source(file, source_key(SOURCE_TNFS), got, sizeof got);
    CHECK(got[0] == '\0' && !workspace_load_cd_aside(file), "no file");
    CHECK(workspace_save_source(file, source_key(SOURCE_TNFS), "/cd one") && workspace_save_source(file, source_key(SOURCE_AW6), "/aw6"), "save");
    CHECK(workspace_save(file, "/ws", 0) && workspace_save_repo(file, "/repo") && workspace_save_developer(file, 1) && workspace_save_cd_aside(file, 1), "the other saves");
    workspace_load_source(file, source_key(SOURCE_TNFS), got, sizeof got);
    CHECK(strcmp(got, "/cd one") == 0 && workspace_load_cd_aside(file) && workspace_load_developer(file) == 1, "kept: %s", got);
    workspace_load_source(file, source_key(SOURCE_AW6), got, sizeof got);
    CHECK(strcmp(got, "/aw6") == 0, "aw6: %s", got);
    CHECK(workspace_save_source(file, source_key(SOURCE_TNFS), ""), "clear");
    workspace_load_source(file, source_key(SOURCE_TNFS), got, sizeof got);
    int aside = 0;
    char dir[512], repo[512];
    workspace_load(file, dir, sizeof dir, &aside);
    workspace_load_repo(file, repo, sizeof repo);
    CHECK(got[0] == '\0' && strcmp(dir, "/ws") == 0 && strcmp(repo, "/repo") == 0, "cleared, the rest kept: %s %s", dir, repo);

    printf(g_fail ? "%d failed\n" : "ok\n", g_fail);
    return g_fail != 0;
}
