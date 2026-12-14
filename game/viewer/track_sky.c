/* The race's sky (track_sky.h). */
#include "game/viewer/track_sky.h"

#include "formats/track_template.h"
#include "game/platform/platform.h"
#include "game/race/track_traits.h"
#include "game/sys/port_log.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

/* 0043a370's file: the INFO text read whole (the port's name, not "%s%sInfo"). */
typedef struct {
    const char *p, *end;
    RacePaletteTint *tint;
} InfoFile;

static int32_t info_open(void *ctx, const char *name) { (void)name; return ((InfoFile *)ctx)->p < ((InfoFile *)ctx)->end; }
static void info_close(void *ctx, int32_t file) { (void)ctx, (void)file; }

static int info_gets(void *ctx, char *line, int32_t size, int32_t file)
{
    (void)file;
    InfoFile *f = ctx;
    if (f->p >= f->end) return 0;
    int32_t n = 0;
    while (f->p < f->end && n + 1 < size) {
        const char c = *f->p++;
        line[n++] = c;
        if (c == '\n') break;
    }
    line[n] = '\0';
    return 1;
}

static void info_tint(void *ctx, int32_t red, int32_t green, int32_t blue, int32_t saturation, int32_t brightness)
{
    static RacePalette scratch;  /* 004471ac on the tint's words alone */
    race_palette_set_tint(&scratch, red, green, blue, saturation, brightness);
    *((InfoFile *)ctx)->tint = scratch.tint;
}

/* port (studio): an added track's INFO is its own sky once its values differ from where it started: the INFO of the CD track it looks like,
 * or else the template's. A comment or a line ending alone changes nothing, and with nothing to compare with it counts as unedited. */
static int own_sky(const char *data_root, const char *name, const uint8_t *text, size_t size)
{
    if (text == NULL || track_traits_race_added(name) == 0) return 0;
    TrackInfo own, start;
    memset(&own, 0, sizeof own);
    memset(&start, 0, sizeof start);
    if (!track_info_parse(&own, (const char *)text, size)) return 0;
    const char *const look = track_look_of(name);
    if (strcmp(look, name) == 0) {
        size_t n = 0;
        const char *const made = track_template_info(&n);
        return track_info_parse(&start, made, n) && memcmp(&own, &start, sizeof own) != 0;
    }
    char path[512];
    size_t n = 0;
    snprintf(path, sizeof path, "%s/SIMDATA/MISC/%sINFO", data_root, look);
    uint8_t *const cd = platform_read_file(path, &n);
    const int edited = cd != NULL && track_info_parse(&start, (const char *)cd, n) && memcmp(&own, &start, sizeof own) != 0;
    platform_free_file(cd);
    return edited;
}

void track_sky_load(TrackInfo *info, RacePaletteTint *tint, const char *data_root, const char *name, int time_of_day)
{
    char path[512];
    size_t size = 0;
    snprintf(path, sizeof path, "%s/SIMDATA/MISC/%sINFO", data_root, name);
    uint8_t *const text = platform_read_file(path, &size);
    if (text == NULL) port_log("track_viewer: no %s, the built-in sky settings\n", path);
    const int edited = own_sky(data_root, name, text, size);
    name = track_look_of(name);   /* port (studio clones): the exe's built-in sky rows are keyed by the CD's stems */
    char stem[16] = { 0 };
    for (size_t i = 0; name[i] != '\0' && i + 1 < sizeof stem; i++) stem[i] = (char)tolower((unsigned char)name[i]);
    InfoFile f = { (const char *)text, (const char *)text + (text != NULL ? size : 0), tint };
    *tint = (RacePaletteTint){ 0x10000, 0x100, 0, 0x100, 0x100 };
    const TrackInfoOps ops = { &f, info_open, info_gets, info_close, info_tint };
    const TrackInfoInputs in = { stem, "", 1, time_of_day, 1, edited };
    memset(info, 0, sizeof *info);
    track_info_load(&ops, &in, info);
    platform_free_file(text);
}
