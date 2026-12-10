#include "drive_session.h"

#include "formats/stock_content.h"

#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#ifdef _WIN32
#include <direct.h>
#define MAKE_DIR(p) _mkdir(p)
#else
#define MAKE_DIR(p) mkdir((p), 0755)
#endif

static int refuse(char *why, size_t cap, const char *format, ...) __attribute__((format(printf, 3, 4)));
static int refuse(char *why, size_t cap, const char *format, ...)
{
    if (why != NULL && cap > 0) {
        va_list args;
        va_start(args, format);
        vsnprintf(why, cap, format, args);
        va_end(args);
    }
    return 0;
}

static int add(char (*list)[EDITION_ID_MAX + 1], int *count, int max, const char *id, char *why, size_t why_cap)
{
    if (id == NULL || !edition_id_ok(id)) return refuse(why, why_cap, "%s is not a piece's id", id != NULL ? id : "nothing");
    for (int i = 0; i < *count; ++i)
        if (strcmp(list[i], id) == 0) return refuse(why, why_cap, "%s is in the session already", id);
    if (*count >= max) return refuse(why, why_cap, "the session has no room for %s", id);
    snprintf(list[(*count)++], EDITION_ID_MAX + 1, "%s", id);
    return 1;
}

int drive_session_add_tweak(DriveSession *s, const char *id, char *why, size_t why_cap)
{
    return add(s->tweak, &s->tweaks, EDITION_TWEAKS_MAX, id, why, why_cap);
}

int drive_session_add_car(DriveSession *s, const char *id, char *why, size_t why_cap)
{
    return add(s->car, &s->cars, EDITION_LIST_MAX - 9, id, why, why_cap);   /* nine of the game's own go first */
}

int drive_session_add_track(DriveSession *s, const char *id, char *why, size_t why_cap)
{
    return add(s->track, &s->tracks, EDITION_TRACKS_MAX - STOCK_TRACK_COUNT, id, why, why_cap);
}

static void put(char (*list)[EDITION_ID_MAX + 1], int *count, const char *id)
{
    snprintf(list[(*count)++], EDITION_ID_MAX + 1, "%s", id);
}

int drive_session_edition_text(const DriveSession *s, char *out, size_t cap, char *why, size_t why_cap)
{
    static Edition e;   /* 11 KB: not on the stack of a small thread */
    memset(&e, 0, sizeof e);
    snprintf(e.name, sizeof e.name, "%s", DRIVE_SESSION_NAME);
    for (int n = 0; n <= STOCK_CAR_WARRIOR; ++n)
        if (stock_car_id(n) != NULL) put(e.car, &e.cars, stock_car_id(n));
    for (int i = 0; i < s->cars; ++i) put(e.car, &e.cars, s->car[i]);
    for (int n = 0; n < STOCK_TRACK_COUNT; ++n)
        if (stock_track_id(n) != NULL && strcmp(stock_track_id(n), "hidden") != 0) put(e.track, &e.tracks, stock_track_id(n));
    for (int i = 0; i < s->tracks; ++i) put(e.track, &e.tracks, s->track[i]);
    for (int i = 0; i < s->tweaks; ++i) put(e.tweak, &e.tweaks, s->tweak[i]);
    const int n = edition_format(&e, out, cap);
    if (n <= 0) return refuse(why, why_cap, "the edition of the test drive does not fit");
    return n;
}

const char *drive_session_cfg_line(void)
{
    return "edition=" DRIVE_SESSION_EDITION "\n";
}

static int write_file(const char *path, const char *mode, const char *text, size_t n, char *why, size_t why_cap)
{
    FILE *f = fopen(path, mode);
    const int ok = f != NULL && fwrite(text, 1, n, f) == n;
    const int closed = f == NULL || fclose(f) == 0;
    if (!ok || !closed) return refuse(why, why_cap, "cannot write %s: %s", path, strerror(errno));
    return 1;
}

int drive_session_write(const char *user, const DriveSession *s, char *why, size_t why_cap)
{
    static char text[EDITION_MAX_SIZE];
    char path[1024];
    const int n = drive_session_edition_text(s, text, sizeof text, why, why_cap);
    if (n == 0) return 0;
    if (snprintf(path, sizeof path, "%s/editions", user) >= (int)sizeof path) return refuse(why, why_cap, "the path is too long: %s", user);
    if (MAKE_DIR(path) != 0 && errno != EEXIST) return refuse(why, why_cap, "cannot make %s: %s", path, strerror(errno));
    if (snprintf(path, sizeof path, "%s/editions/" DRIVE_SESSION_EDITION ".ini", user) >= (int)sizeof path) return refuse(why, why_cap, "the path is too long: %s", user);
    if (!write_file(path, "wb", text, (size_t)n, why, why_cap)) return 0;
    if (snprintf(path, sizeof path, "%s/restomod.cfg", user) >= (int)sizeof path) return refuse(why, why_cap, "the path is too long: %s", user);
    return write_file(path, "ab", drive_session_cfg_line(), strlen(drive_session_cfg_line()), why, why_cap);
}
