// SPDX-License-Identifier: GPL-3.0-or-later
/* The AppImage's own menu entries (game/sys/appimage_menu.h): made at start, rewritten when the file moves, left to
 * Gear Lever / AppImageLauncher when they have integrated it, removed for good by the switch. */
#include "game/sys/appimage_menu.h"
#include "test.h"

#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static char root[256], appdir[300], data_home[300];

static const char *path(const char *rel)
{
    static char out[4][600];
    static int i;
    i = (i + 1) % 4;
    snprintf(out[i], sizeof out[i], "%s/%s", data_home, rel);
    return out[i];
}

static int exists(const char *file) { return access(file, F_OK) == 0; }

static void put(const char *file, const char *text)
{
    FILE *f = fopen(file, "w");
    if (f == NULL) exit(2);
    fputs(text, f);
    fclose(f);
}

static const char *get(const char *file)
{
    static char text[2048];
    text[0] = '\0';
    FILE *f = fopen(file, "r");
    if (f == NULL) return text;
    text[fread(text, 1, sizeof text - 1, f)] = '\0';
    fclose(f);
    return text;
}

static void folder(const char *dir)
{
    char cmd[700];
    snprintf(cmd, sizeof cmd, "mkdir -p '%s'", dir);
    if (system(cmd) != 0) exit(2);
}

/* a mounted AppImage in a fresh folder, with or without the Manager; the data folder is not there yet */
static void fresh(int manager)
{
    static int n;
    char dir[600], file[700];
    snprintf(appdir, sizeof appdir, "%s/%d/mount", root, n);
    snprintf(data_home, sizeof data_home, "%s/%d/share", root, n++);
    snprintf(dir, sizeof dir, "%s/usr/share/icons/hicolor/256x256/apps", appdir);
    folder(dir);
    snprintf(file, sizeof file, "%s/spirited-drive.png", dir);
    put(file, "game icon");
    snprintf(file, sizeof file, "%s/spirited-drive-manager.png", dir);
    put(file, "manager icon");
    snprintf(dir, sizeof dir, "%s/usr/bin", appdir);
    folder(dir);
    snprintf(file, sizeof file, "%s/tnfs-launcher", dir);
    if (manager) put(file, "");
}

#define GAME "applications/spirited-drive-appimage.desktop"
#define MANAGER "applications/spirited-drive-manager-appimage.desktop"

static void test_made(void)
{
    fresh(1);
    const AppImageMenu menu = { "/home/p/Games/SD.AppImage", appdir, data_home };
    CHECK_EQ_INT(appimage_menu_sync(&menu), APPIMAGE_MENU_PRESENT);
    const char *game = get(path(GAME));
    CHECK(strstr(game, "\nName=Spirited Drive\n") != NULL);
    CHECK(strstr(game, "\nExec=\"/home/p/Games/SD.AppImage\"\n") != NULL);
    CHECK(strstr(game, "\nTryExec=/home/p/Games/SD.AppImage\n") != NULL);   /* hidden once the file is gone */
    CHECK(strstr(game, "spirited-drive-menu/game.png\n") != NULL);
    const char *manager = get(path(MANAGER));
    CHECK(strstr(manager, "\nName=Spirited Drive Manager\n") != NULL);
    CHECK(strstr(manager, "\nExec=\"/home/p/Games/SD.AppImage\" --manager\n") != NULL);
    CHECK(strstr(manager, "spirited-drive-menu/manager.png\n") != NULL);
    CHECK(strcmp(get(path("spirited-drive-menu/game.png")), "game icon") == 0);
    CHECK(strcmp(get(path("spirited-drive-menu/manager.png")), "manager icon") == 0);
}

static void test_odd_path(void)   /* the desktop entry's quoting: a space, a dollar, a percent sign */
{
    fresh(1);
    AppImageMenu menu = { "/home/p/My $ 100%/SD.AppImage", appdir, data_home };
    CHECK_EQ_INT(appimage_menu_sync(&menu), APPIMAGE_MENU_PRESENT);
    CHECK(strstr(get(path(GAME)), "\nExec=\"/home/p/My \\\\$ 100%%/SD.AppImage\"\n") != NULL);
    /* a backslash of the path: four in Exec (the quoting's two, each doubled as in any value), two in a plain value */
    menu.appimage = "/home/p/a\\b/SD.AppImage";
    CHECK_EQ_INT(appimage_menu_sync(&menu), APPIMAGE_MENU_PRESENT);
    CHECK(strstr(get(path(GAME)), "\nExec=\"/home/p/a\\\\\\\\b/SD.AppImage\"\n") != NULL);
    CHECK(strstr(get(path(GAME)), "\nTryExec=/home/p/a\\\\b/SD.AppImage\n") != NULL);
}

static void test_moved(void)
{
    fresh(1);
    AppImageMenu menu = { "/home/p/Downloads/SD.AppImage", appdir, data_home };
    CHECK_EQ_INT(appimage_menu_sync(&menu), APPIMAGE_MENU_PRESENT);
    menu.appimage = "/home/p/Games/SD.AppImage";
    CHECK_EQ_INT(appimage_menu_sync(&menu), APPIMAGE_MENU_PRESENT);
    CHECK(strstr(get(path(MANAGER)), "/home/p/Games/SD.AppImage") != NULL);
    CHECK(strstr(get(path(GAME)), "Downloads") == NULL);
}

static void test_integrated(void)
{
    fresh(1);
    const AppImageMenu menu = { "/home/p/AppImages/SD.AppImage", appdir, data_home };
    CHECK_EQ_INT(appimage_menu_sync(&menu), APPIMAGE_MENU_PRESENT);
    put(path("applications/gearlever_sd.desktop"), "[Desktop Entry]\nName=SD\nExec=/home/p/AppImages/SD.AppImage %U\n");
    CHECK_EQ_INT(appimage_menu_sync(&menu), APPIMAGE_MENU_INTEGRATED);
    CHECK(!exists(path(GAME)));
    CHECK(!exists(path(MANAGER)));
    CHECK(exists(path("applications/gearlever_sd.desktop")));
}

static void test_switch(void)
{
    fresh(1);
    const AppImageMenu menu = { "/home/p/SD.AppImage", appdir, data_home };
    CHECK_EQ_INT(appimage_menu_sync(&menu), APPIMAGE_MENU_PRESENT);
    CHECK_EQ_INT(appimage_menu_set(&menu, 0), APPIMAGE_MENU_OFF);
    CHECK(!exists(path(GAME)) && !exists(path(MANAGER)));
    CHECK(!exists(path("spirited-drive-menu/game.png")));
    CHECK_EQ_INT(appimage_menu_sync(&menu), APPIMAGE_MENU_OFF);   /* the next start: they stay removed */
    CHECK(!exists(path(GAME)));
    CHECK_EQ_INT(appimage_menu_set(&menu, 1), APPIMAGE_MENU_PRESENT);
    CHECK(exists(path(GAME)) && exists(path(MANAGER)));
}

static void test_nothing_to_do(void)
{
    fresh(0);   /* the release as it is today: no Manager, so no entries (nothing could remove them) */
    const AppImageMenu menu = { "/home/p/SD.AppImage", appdir, data_home };
    CHECK_EQ_INT(appimage_menu_sync(&menu), APPIMAGE_MENU_NONE);
    CHECK(!exists(data_home));
    const AppImageMenu plain = { NULL, NULL, data_home };
    CHECK_EQ_INT(appimage_menu_sync(&plain), APPIMAGE_MENU_NONE);
}

/* RecompLauncher runs the AppImage: the start makes nothing, told by the flag or by the environment */
static void test_launcher_runs_it(void)
{
    fresh(1);
    setenv("APPIMAGE", "/opt/SD.AppImage", 1);
    setenv("APPDIR", appdir, 1);
    setenv("XDG_DATA_HOME", data_home, 1);
    unsetenv("RECOMPLAUNCHER");
    CHECK_EQ_INT(appimage_menu_start(1), APPIMAGE_MENU_NONE);
    CHECK(!exists(path(GAME)));
    setenv("RECOMPLAUNCHER", "1", 1);
    CHECK_EQ_INT(appimage_menu_start(0), APPIMAGE_MENU_NONE);
    CHECK(!exists(path(GAME)));
    unsetenv("RECOMPLAUNCHER");
    CHECK_EQ_INT(appimage_menu_start(0), APPIMAGE_MENU_PRESENT);
    CHECK(exists(path(GAME)));
}

/* the Manager's switch, with what the environment says */
static void test_switch_from_the_environment(void)
{
    fresh(1);
    setenv("APPIMAGE", "/opt/SD.AppImage", 1);
    setenv("APPDIR", appdir, 1);
    setenv("XDG_DATA_HOME", data_home, 1);
    CHECK_EQ_INT(appimage_menu_switch(1), APPIMAGE_MENU_PRESENT);
    CHECK_EQ_INT(appimage_menu_switch(0), APPIMAGE_MENU_OFF);
    CHECK(!exists(path(GAME)));
    CHECK_EQ_INT(appimage_menu_start(0), APPIMAGE_MENU_OFF);
    CHECK_EQ_INT(appimage_menu_switch(1), APPIMAGE_MENU_PRESENT);
    CHECK(exists(path(MANAGER)));
    unsetenv("APPIMAGE");
    CHECK_EQ_INT(appimage_menu_switch(0), APPIMAGE_MENU_NONE);
}

int main(void)
{
    const char *tmp = getenv("TMPDIR");
    snprintf(root, sizeof root, "%s/sd-menu-XXXXXX", tmp != NULL ? tmp : "/tmp");
    if (mkdtemp(root) == NULL) return 2;
    test_made();
    test_odd_path();
    test_moved();
    test_integrated();
    test_switch();
    test_nothing_to_do();
    test_launcher_runs_it();
    test_switch_from_the_environment();
    char cmd[300];
    snprintf(cmd, sizeof cmd, "rm -rf '%s'", root);
    CHECK_EQ_INT(system(cmd), 0);
    return TEST_REPORT();
}
