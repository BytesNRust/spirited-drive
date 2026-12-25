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

/* port (studio): ring type 2 is a track's own panorama (an imported NFS II one): a ring whose file says where it stands, its second half turn mirrored
 * at every time of day */
enum { SKY_RING_OWN = 2 };

typedef enum { SKY_UNEDITED, SKY_OWN_FILE, SKY_EDITS_OVER_STOCK } SkyEdit;

/* port (studio): an added track's INFO is edited once its values differ from where it started: the INFO of the CD track it looks like, or
 * else the template's. A comment or a line ending alone changes nothing, and with nothing to compare with it counts as unedited. A track of
 * its own takes its whole file; one that looks like a CD track takes only the values that differ, since the CD's files do not hold what the
 * game shows at midday. */
static SkyEdit sky_edit(const char *data_root, const char *name, const uint8_t *text, size_t size, TrackInfo *own, TrackInfo *start)
{
    if (text == NULL || track_traits_race_added(name) == 0) return SKY_UNEDITED;
    memset(own, 0, sizeof *own);
    memset(start, 0, sizeof *start);
    if (!track_info_parse(own, (const char *)text, size)) return SKY_UNEDITED;
    const char *const look = track_look_of(name);
    if (strcmp(look, name) == 0) {
        size_t n = 0;
        const char *const made = track_template_info(&n);
        return track_info_parse(start, made, n) && memcmp(own, start, sizeof *own) != 0 ? SKY_OWN_FILE : SKY_UNEDITED;
    }
    char path[512];
    size_t n = 0;
    snprintf(path, sizeof path, "%s/SIMDATA/MISC/%sINFO", data_root, look);
    uint8_t *const cd = platform_read_file(path, &n);
    const int edited = cd != NULL && track_info_parse(start, (const char *)cd, n) && memcmp(own, start, sizeof *own) != 0;
    platform_free_file(cd);
    return edited ? SKY_EDITS_OVER_STOCK : SKY_UNEDITED;
}

/* every value `own` changed from `start`, over `info`; TrackInfo is int32_t words throughout */
static void take_edits(TrackInfo *info, const TrackInfo *own, const TrackInfo *start)
{
    int32_t *const to = (int32_t *)info;
    const int32_t *const mine = (const int32_t *)own, *const theirs = (const int32_t *)start;
    for (size_t i = 0; i < sizeof *info / sizeof *to; i++)
        if (mine[i] != theirs[i]) to[i] = mine[i];
}

void track_sky_load(TrackInfo *info, RacePaletteTint *tint, const char *data_root, const char *name, int time_of_day)
{
    char path[512];
    size_t size = 0;
    snprintf(path, sizeof path, "%s/SIMDATA/MISC/%sINFO", data_root, name);
    uint8_t *const text = platform_read_file(path, &size);
    if (text == NULL) port_log("track_viewer: no %s, the built-in sky settings\n", path);
    TrackInfo own, start;
    const SkyEdit edit = sky_edit(data_root, name, text, size, &own, &start);
    name = track_look_of(name);   /* port (studio clones): the exe's built-in sky rows are keyed by the CD's stems */
    char stem[16] = { 0 };
    for (size_t i = 0; name[i] != '\0' && i + 1 < sizeof stem; i++) stem[i] = (char)tolower((unsigned char)name[i]);
    InfoFile f = { (const char *)text, text != NULL ? (const char *)text + size : NULL, tint };   /* no file: no NULL + 0, which clang's UBSan stops on */
    *tint = (RacePaletteTint){ 0x10000, 0x100, 0, 0x100, 0x100 };
    const TrackInfoOps ops = { &f, info_open, info_gets, info_close, info_tint };
    const TrackInfoInputs in = { stem, "", 1, time_of_day, 1, edit == SKY_OWN_FILE };
    memset(info, 0, sizeof *info);
    track_info_load(&ops, &in, info);
    if (tint->brightness == 0) *tint = (RacePaletteTint){ 0x10000, 0x100, 0, 0x100, 0x100 };   /* port: an added track with no built-in row leaves the words 0: no tint, not black */
    if (edit == SKY_EDITS_OVER_STOCK && time_of_day == 1) {   /* the other times of day read the file whole */
        const int32_t sky_flag = info->sky_flag;   /* port guard: derived from the time of day, not one of the file's values */
        take_edits(info, &own, &start);
        info->sky_flag = sky_flag;
        info_tint(&f, info->time_of_day[0][time_of_day], info->time_of_day[1][time_of_day], info->time_of_day[2][time_of_day],
                  info->time_of_day[3][time_of_day], info->time_of_day[4][time_of_day]);
    }
    if (edit != SKY_UNEDITED && own.ring == SKY_RING_OWN) {
        info->ring = own.ring, info->ring_y_offset = own.ring_y_offset, info->ring_height = own.ring_height;
        info->sky_flag = 1;
    }
    platform_free_file(text);
}
