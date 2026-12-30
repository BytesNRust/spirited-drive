/* The second light engine's own file (track_light/<TRACK>.engine2.txt): found beside the track's file when the engine asked for is 2, folder by folder, so a mod's or the Studio's own file still goes first. */
#include <stdlib.h>
#include <stdint.h>
#include "game/race/track_light_track.h"
#include "game/sys/data_path.h"
#include "tests/test.h"

/* the two calls of the platform that the lookup makes, over stdio: the test needs no window */
uint8_t *platform_read_file(const char *path, size_t *size)
{
    FILE *const f = fopen(path, "rb");
    if (f == NULL) return NULL;
    uint8_t *const data = malloc(64);
    *size = data != NULL ? fread(data, 1, 64, f) : 0;
    fclose(f);
    return data;
}
void platform_free_file(uint8_t *data) { free(data); }

#define CHECK_STR(a, b) CHECK(strcmp((a), (b)) == 0)

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

static void put(const char *path, const char *text)
{
    FILE *f = fopen(path, "wb");
    CHECK(f != NULL);
    if (f != NULL) fputs(text, f), fclose(f);
}

/* the file found for `engine`, without the leading folders: "mod:ZZ9.txt", "base:ZZ9.engine2.txt", "" for none */
static const char *found(int engine)
{
    static char out[DATA_PATH_MAX];
    char path[DATA_PATH_MAX] = "";
    out[0] = '\0';
    if (!track_light_track_find_engine("ZZ9", engine, path, sizeof path)) return out;
    const char *const name = strrchr(path, '/');
    snprintf(out, sizeof out, "%s:%s", strstr(path, "lef_mod") != NULL ? "mod" : "base", name != NULL ? name + 1 : path);
    return out;
}

int main(void)
{
    mkdir("lef_base", 0777), mkdir("lef_base/data", 0777), mkdir("lef_base/data/track_light", 0777), mkdir("lef_mod", 0777), mkdir("lef_mod/track_light", 0777);
    remove("lef_base/data/track_light/ZZ9.txt"), remove("lef_base/data/track_light/ZZ9.engine2.txt"), remove("lef_mod/track_light/ZZ9.txt");
    data_path_set_base("lef_base/");
    data_path_set_mods(NULL, 0);
    CHECK_STR(found(2), "");
    put("lef_base/data/track_light/ZZ9.txt", "old");
    CHECK_STR(found(1), "base:ZZ9.txt");
    CHECK_STR(found(2), "base:ZZ9.txt");   /* no file of its own yet: today's */
    put("lef_base/data/track_light/ZZ9.engine2.txt", "new");
    CHECK_STR(found(2), "base:ZZ9.engine2.txt");
    CHECK_STR(found(1), "base:ZZ9.txt");   /* the old light never reads it */
    const char *const mods[] = { "lef_mod" };
    data_path_set_mods(mods, 1);
    put("lef_mod/track_light/ZZ9.txt", "the mod's");
    CHECK_STR(found(2), "mod:ZZ9.txt");   /* the mod (the Studio's working copy) goes before the game's own engine file */
    put("lef_mod/track_light/ZZ9.engine2.txt", "the mod's new");
    CHECK_STR(found(2), "mod:ZZ9.engine2.txt");
    CHECK_STR(found(1), "mod:ZZ9.txt");
    remove("lef_mod/track_light/ZZ9.engine2.txt");
    data_path_set_mods(NULL, 0);
    data_path_set_base(NULL);
    return TEST_REPORT();
}
