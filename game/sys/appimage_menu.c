// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/sys/appimage_menu.h"

#ifndef _WIN32

#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

enum { PATH_ROOM = 2048, ENTRY_ROOM = 8192, ICON_ROOM = 1 << 20 };

typedef struct {
    const char *entry;        /* the .desktop file, ours by its name */
    const char *name, *comment, *args, *wm_class;
    const char *icon_from;    /* in the AppImage */
    const char *icon_to;      /* in our folder: the mount's path changes at every start */
} Item;

static const Item ITEMS[] = {
    { "spirited-drive-appimage.desktop", "Spirited Drive", "The Need for Speed SE (1996), rebuilt to run natively. Bring your own CD.", "", "tnfs",
      "usr/share/icons/hicolor/256x256/apps/spirited-drive.png", "game.png" },
    { "spirited-drive-manager-appimage.desktop", "Spirited Drive Manager", "Mods and settings for Spirited Drive", " --manager", "tnfs-launcher",
      "usr/share/icons/hicolor/256x256/apps/spirited-drive-manager.png", "manager.png" },
};
enum { ITEM_COUNT = (int)(sizeof ITEMS / sizeof ITEMS[0]) };

#define OWN_DIR "spirited-drive-menu"   /* our icons, and the mark of the switch */

/* "dir/a[/b]" in `out`; 0 when it does not fit */
static int join(char out[PATH_ROOM], const char *dir, const char *a, const char *b)
{
    const int n = snprintf(out, PATH_ROOM, "%s/%s%s%s", dir, a, b != NULL ? "/" : "", b != NULL ? b : "");
    return n > 0 && n < PATH_ROOM;
}

static void make_folders(const char *file)
{
    char dir[PATH_ROOM];
    snprintf(dir, sizeof dir, "%s", file);
    for (char *at = strchr(dir + 1, '/'); at != NULL; at = strchr(at + 1, '/')) {
        *at = '\0';
        if (mkdir(dir, 0755) != 0 && errno != EEXIST) return;   /* the write that follows says so */
        *at = '/';
    }
}

/* the file's bytes (at most `room`), or -1 */
static long read_file(const char *file, char *out, size_t room)
{
    FILE *f = fopen(file, "rb");
    if (f == NULL) return -1;
    const size_t n = fread(out, 1, room, f);
    const int bad = ferror(f);
    fclose(f);
    return bad ? -1 : (long)n;
}

/* `data` as the file: left alone when it already is, else written beside it and renamed over */
static int write_file(const char *file, const char *data, size_t size)
{
    static char old[ICON_ROOM];
    const long had = read_file(file, old, sizeof old);
    if (had >= 0 && (size_t)had == size && memcmp(old, data, size) == 0) return 1;
    char temp[PATH_ROOM + 8];
    snprintf(temp, sizeof temp, "%s.new", file);
    make_folders(file);
    FILE *f = fopen(temp, "wb");
    if (f == NULL) return 0;
    const int wrote = fwrite(data, 1, size, f) == size;
    if (fclose(f) != 0 || !wrote || rename(temp, file) != 0) {
        (void)remove(temp);
        return 0;
    }
    return 1;
}

static void put(char *out, size_t room, size_t *n, char c)
{
    if (*n + 1 < room) out[(*n)++] = c;
}

/* A value of a desktop entry: a backslash is doubled. With `quoted`, the Exec key's quoting on top: the whole in
 * double quotes, a backslash before " ` $ \, and % doubled. */
static void escape(char *out, size_t room, const char *in, int quoted)
{
    size_t n = 0;
    if (quoted) put(out, room, &n, '"');
    for (; *in != '\0'; in++) {
        const int special = quoted && strchr("\"`$\\", *in) != NULL;
        if (special) {   /* the quoting's backslash, itself doubled as in any value */
            put(out, room, &n, '\\');
            put(out, room, &n, '\\');
        }
        if (quoted && *in == '%') put(out, room, &n, '%');
        if (*in == '\\') put(out, room, &n, '\\');
        put(out, room, &n, *in);
    }
    if (quoted) put(out, room, &n, '"');
    out[n] = '\0';
}

/* another tool's entry that runs this AppImage */
static int integrated(const AppImageMenu *menu)
{
    char dir[PATH_ROOM], file[PATH_ROOM];
    if (!join(dir, menu->data_home, "applications", NULL)) return 0;
    DIR *d = opendir(dir);
    if (d == NULL) return 0;
    int found = 0;
    const struct dirent *e;
    while (!found && (e = readdir(d)) != NULL) {
        const size_t len = strlen(e->d_name);
        if (len < 8 || strcmp(e->d_name + len - 8, ".desktop") != 0) continue;
        int ours = 0;
        for (int i = 0; i < ITEM_COUNT; i++) ours |= strcmp(e->d_name, ITEMS[i].entry) == 0;
        if (ours || !join(file, dir, e->d_name, NULL)) continue;
        static char text[ENTRY_ROOM + 1];
        const long n = read_file(file, text, ENTRY_ROOM);
        if (n < 0) continue;
        text[n] = '\0';
        for (char *line = text; line != NULL && !found;) {
            char *const end = strchr(line, '\n');
            if (end != NULL) *end = '\0';
            found = (strncmp(line, "Exec=", 5) == 0 || strncmp(line, "TryExec=", 8) == 0) && strstr(line, menu->appimage) != NULL;
            line = end != NULL ? end + 1 : NULL;
        }
    }
    closedir(d);
    return found;
}

static void remove_ours(const AppImageMenu *menu)
{
    char file[PATH_ROOM];
    for (int i = 0; i < ITEM_COUNT; i++) {
        if (join(file, menu->data_home, "applications", ITEMS[i].entry)) (void)remove(file);
        if (join(file, menu->data_home, OWN_DIR, ITEMS[i].icon_to)) (void)remove(file);
    }
}

static int write_item(const AppImageMenu *menu, const Item *item)
{
    static char icon[ICON_ROOM];
    char from[PATH_ROOM], icon_to[PATH_ROOM], file[PATH_ROOM];
    if (!join(from, menu->appdir, item->icon_from, NULL) || !join(icon_to, menu->data_home, OWN_DIR, item->icon_to)
        || !join(file, menu->data_home, "applications", item->entry))
        return 0;
    const long size = read_file(from, icon, sizeof icon);
    if (size > 0 && !write_file(icon_to, icon, (size_t)size)) return 0;

    char exec[PATH_ROOM * 2], try_exec[PATH_ROOM * 2], icon_value[PATH_ROOM * 2], text[ENTRY_ROOM];
    escape(exec, sizeof exec, menu->appimage, 1);
    escape(try_exec, sizeof try_exec, menu->appimage, 0);
    escape(icon_value, sizeof icon_value, icon_to, 0);
    const int n = snprintf(text, sizeof text,
                           "[Desktop Entry]\nType=Application\nName=%s\nComment=%s\nExec=%s%s\nTryExec=%s\nIcon=%s\n"
                           "Categories=Game;\nTerminal=false\nStartupWMClass=%s\n",
                           item->name, item->comment, exec, item->args, try_exec, icon_value, item->wm_class);
    return n > 0 && (size_t)n < sizeof text && write_file(file, text, (size_t)n);
}

/* an AppImage with the Manager in it: without it nothing could remove the entries */
static int applies(const AppImageMenu *menu)
{
    char file[PATH_ROOM];
    if (menu->appimage == NULL || menu->appimage[0] != '/' || menu->appdir == NULL || menu->data_home == NULL || menu->data_home[0] != '/') return 0;
    if (strchr(menu->appimage, '\n') != NULL) return 0;
    return join(file, menu->appdir, "usr/bin/tnfs-launcher", NULL) && access(file, F_OK) == 0;
}

AppImageMenuResult appimage_menu_sync(const AppImageMenu *menu)
{
    char off[PATH_ROOM];
    if (!applies(menu) || !join(off, menu->data_home, OWN_DIR, "off")) return APPIMAGE_MENU_NONE;
    if (access(off, F_OK) == 0) return APPIMAGE_MENU_OFF;
    if (integrated(menu)) {
        remove_ours(menu);
        return APPIMAGE_MENU_INTEGRATED;
    }
    for (int i = 0; i < ITEM_COUNT; i++)
        if (!write_item(menu, &ITEMS[i])) return APPIMAGE_MENU_FAILED;
    return APPIMAGE_MENU_PRESENT;
}

AppImageMenuResult appimage_menu_set(const AppImageMenu *menu, int on)
{
    char off[PATH_ROOM];
    if (!applies(menu) || !join(off, menu->data_home, OWN_DIR, "off")) return APPIMAGE_MENU_NONE;
    if (on) {
        if (remove(off) != 0 && errno != ENOENT) return APPIMAGE_MENU_FAILED;
        return appimage_menu_sync(menu);
    }
    if (!write_file(off, "off\n", 4)) return APPIMAGE_MENU_FAILED;
    remove_ours(menu);
    return APPIMAGE_MENU_OFF;
}

/* what the environment says; 0 when there is no data folder to write in */
static int from_environment(AppImageMenu *menu, char fallback[PATH_ROOM])
{
    const char *const home = getenv("HOME");
    const char *data_home = getenv("XDG_DATA_HOME");
    if (data_home == NULL || data_home[0] != '/') {
        if (home == NULL || !join(fallback, home, ".local/share", NULL)) return 0;
        data_home = fallback;
    }
    *menu = (AppImageMenu){ getenv("APPIMAGE"), getenv("APPDIR"), data_home };
    return 1;
}

AppImageMenuResult appimage_menu_start(int managed)
{
    const char *const launched = getenv("RECOMPLAUNCHER");
    if (managed || (launched != NULL && strcmp(launched, "1") == 0)) return APPIMAGE_MENU_NONE;
    AppImageMenu menu;
    char fallback[PATH_ROOM];
    return from_environment(&menu, fallback) ? appimage_menu_sync(&menu) : APPIMAGE_MENU_NONE;
}

AppImageMenuResult appimage_menu_switch(int on)
{
    AppImageMenu menu;
    char fallback[PATH_ROOM];
    return from_environment(&menu, fallback) ? appimage_menu_set(&menu, on) : APPIMAGE_MENU_NONE;
}

#else

AppImageMenuResult appimage_menu_sync(const AppImageMenu *menu) { (void)menu; return APPIMAGE_MENU_NONE; }
AppImageMenuResult appimage_menu_set(const AppImageMenu *menu, int on) { (void)menu, (void)on; return APPIMAGE_MENU_NONE; }
AppImageMenuResult appimage_menu_start(int managed) { (void)managed; return APPIMAGE_MENU_NONE; }
AppImageMenuResult appimage_menu_switch(int on) { (void)on; return APPIMAGE_MENU_NONE; }

#endif
