/* When the game opens the Manager and which program that is (game/sys/manager_start.h). */
#include "game/sys/manager_start.h"
#include "test.h"

#include <string.h>

static const char *there;
static int is_file(const char *path, void *ctx)
{
    (void)ctx;
    return there != NULL && strcmp(path, there) == 0;
}

#define NORMAL(...) do_normal((char *[]){ "tnfs", __VA_ARGS__ }, (int)(sizeof((char *[]){ "tnfs", __VA_ARGS__ }) / sizeof(char *)))
static int do_normal(char **argv, int argc) { return manager_start_normal(argc, argv); }

static void finds(const char *base, const char *program)
{
    char out[512] = "";
    there = program;
    CHECK_EQ_INT(manager_start_find(base, is_file, NULL, out, sizeof out), 1);
    CHECK(strcmp(out, program) == 0);
}

int main(void)
{
    char *bare[] = { "tnfs" };
    CHECK_EQ_INT(manager_start_normal(1, bare), 1);
    CHECK_EQ_INT(NORMAL("--user", "a folder"), 1);
    CHECK_EQ_INT(NORMAL("--managed-updates", "--user", "u"), 1);
    CHECK_EQ_INT(NORMAL("--data", "cd"), 0);
    CHECK_EQ_INT(NORMAL("--drive", "al1"), 0);
    CHECK_EQ_INT(NORMAL("--managed-updates", "--verbose"), 0);
    CHECK_EQ_INT(NORMAL("--user"), 0);   /* a value missing: not a start we know */

    finds("/A/Spirited Drive.app/Contents/Resources/", "/A/Spirited Drive.app/Contents/Resources/../MacOS/tnfs-launcher");
    finds("/opt/spirited-drive/", "/opt/spirited-drive/tnfs-launcher");
    finds("C:\\Games\\SD\\", "C:\\Games\\SD\\Spirited Drive Manager.exe");
    finds("C:\\build\\", "C:\\build\\tnfs-launcher.exe");

    char out[512];
    there = NULL;
    CHECK_EQ_INT(manager_start_find("/opt/spirited-drive/", is_file, NULL, out, sizeof out), 0);
    CHECK_EQ_INT(manager_start_find(NULL, is_file, NULL, out, sizeof out), 0);
    /* the launcher's big picture mode (RECOMPLAUNCHER_MODE): the game and the Manager start full screen */
    CHECK_EQ_INT(big_picture_requested("bigpicture"), 1);
    CHECK_EQ_INT(big_picture_requested(NULL), 0);
    CHECK_EQ_INT(big_picture_requested(""), 0);
    CHECK_EQ_INT(big_picture_requested("windowed"), 0);
    return TEST_REPORT();
}
