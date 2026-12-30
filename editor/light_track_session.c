/* The Track light window's session on the new light file (light_track_session.h). */
#include "light_track_session.h"

#include "light_engine_file.h"

#include <ctype.h>
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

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

/* 1 when a component of the path is `original` (any case): the CD's own data, only ever read */
static int under_original(const char *path)
{
    for (const char *p = path; *p != '\0';) {
        const char *end = strchr(p, '/');
        const size_t n = end != NULL ? (size_t)(end - p) : strlen(p);
        if (n == 8 && strncasecmp(p, "original", 8) == 0) return 1;
        if (end == NULL) break;
        p = end + 1;
    }
    return 0;
}

static int is_dir(const char *path)
{
    struct stat st;
    return stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

/* the light folder's rules, at open and again at Save */
int light_track_session_check_folder(const char *dir, char *why, size_t cap)
{
    char sub[LIGHT_TRACK_SESSION_PATH + 16];
    if (dir == NULL || dir[0] == '\0') return refuse(why, cap, "there is no light folder");
    if (under_original(dir)) return refuse(why, cap, "%s is under an original folder: the CD's files are only read", dir);
    if (snprintf(sub, sizeof sub, "%s/track_light", dir) >= (int)sizeof sub || !is_dir(sub)) return refuse(why, cap, "%s has no track_light folder: it is not a light folder", dir);
    return 1;
}

/* a track's name as the game asks for its light: a CD stem (CY1) or an added piece's root, its stem and stage (up to 8 of A-Z and 0-9) ending in a digit */
static int stem_ok(const char *track)
{
    if (track == NULL) return 0;
    const size_t n = strlen(track);
    if (n < 2 || n > 8 || !isdigit((unsigned char)track[n - 1])) return 0;
    for (size_t i = 0; i < n; ++i)
        if (!isupper((unsigned char)track[i]) && !isdigit((unsigned char)track[i])) return 0;
    return 1;
}

static char *read_all(const char *path, size_t *size)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL) return NULL;
    char *text = NULL;
    if (fseek(f, 0, SEEK_END) == 0) {
        const long n = ftell(f);
        if (n >= 0 && fseek(f, 0, SEEK_SET) == 0 && (text = malloc((size_t)n + 1)) != NULL) {
            if (fread(text, 1, (size_t)n, f) == (size_t)n) text[n] = '\0', *size = (size_t)n;
            else free(text), text = NULL;
        }
    }
    fclose(f);
    return text;
}

static int engine_is_second(int engine) { return engine == 2; }

/* the file of `engine`; 1 when it fits */
static int engine_path(const LightTrackSession *s, int engine, char *out, size_t cap)
{
    char today[LIGHT_TRACK_SESSION_PATH + 64];
    const int n = s->file_path[0] != '\0' ? snprintf(today, sizeof today, "%s", s->file_path) : snprintf(today, sizeof today, "%s/track_light/%s.txt", s->dir, s->track);
    if (n < 0 || n >= (int)sizeof today) return 0;
    const int stem = n >= 4 && strcmp(today + n - 4, ".txt") == 0 ? n - 4 : n;
    const int made = engine == 2 ? snprintf(out, cap, "%.*s.engine2.txt", stem, today) : snprintf(out, cap, "%s", today);
    return made >= 0 && made < (int)cap;
}

void light_track_session_path(const LightTrackSession *s, char *out, size_t cap)
{
    if (cap == 0) return;
    if (!s->has_file || !engine_path(s, s->engine, out, cap)) out[0] = '\0';
}

int light_track_session_open(LightTrackSession *s, const char *dir, const char *track, unsigned nodes, char *why, size_t cap)
{
    memset(s, 0, sizeof *s);
    if (!light_track_session_check_folder(dir, why, cap)) return 0;
    if (!stem_ok(track)) return refuse(why, cap, "%s is not a track's stem such as CY1 or TR7", track != NULL ? track : "(none)");
    if (nodes == 0) return refuse(why, cap, "the track's node count is not known (is the game's folder set?)");
    if (snprintf(s->dir, sizeof s->dir, "%s", dir) >= (int)sizeof s->dir) return refuse(why, cap, "the light folder's path is too long");
    snprintf(s->track, sizeof s->track, "%s", track);
    s->nodes = nodes;
    char path[LIGHT_TRACK_SESSION_PATH + 64];
    snprintf(path, sizeof path, "%s/track_light/%s.txt", s->dir, s->track);
    s->loaded = read_all(path, &s->loaded_size);
    if (s->loaded == NULL) {
        if (errno == ENOENT) {
            refuse(why, cap, "%s has no light file for %s: this track's light is made in code, so there is nothing to edit", s->dir, s->track);
            return 1;
        }
        return refuse(why, cap, "cannot read %s: %s", path, strerror(errno));
    }
    if (!light_track_parse(s->loaded, s->loaded_size, nodes, &s->file, why, cap)) {
        free(s->loaded);
        s->loaded = NULL;
        return 0;
    }
    if (strcmp(s->file.track, s->track) != 0) {
        refuse(why, cap, "%s is the light of %s, not of %s", path, s->file.track, s->track);
        light_track_free(&s->file);
        free(s->loaded);
        s->loaded = NULL;
        return 0;
    }
    s->has_file = 1;
    light_track_session_seen(s);
    return 1;
}

int light_track_session_open_file(LightTrackSession *s, const char *path, const char *track, unsigned nodes, char *why, size_t cap)
{
    memset(s, 0, sizeof *s);
    if (!stem_ok(track)) return refuse(why, cap, "%s is not a track's stem such as CY1 or TR7", track != NULL ? track : "(none)");
    if (nodes == 0) return refuse(why, cap, "the track's node count is not known");
    if (path == NULL || snprintf(s->file_path, sizeof s->file_path, "%s", path) >= (int)sizeof s->file_path) return refuse(why, cap, "the light file's path is too long");
    snprintf(s->track, sizeof s->track, "%s", track);
    s->nodes = nodes;
    s->loaded = read_all(s->file_path, &s->loaded_size);
    if (s->loaded == NULL) return refuse(why, cap, "cannot read %s: %s", path, strerror(errno));
    if (!light_track_parse(s->loaded, s->loaded_size, nodes, &s->file, why, cap)) {
        free(s->loaded);
        s->loaded = NULL;
        return 0;
    }
    s->has_file = 1;
    light_track_session_seen(s);
    return 1;
}

void light_track_session_close(LightTrackSession *s)
{
    if (s->has_file) light_track_free(&s->file);
    light_undo_clear(&s->undo);
    free(s->loaded);
    free(s->last);
    memset(s, 0, sizeof *s);
}

char *light_track_session_text(const LightTrackSession *s, size_t *size)
{
    return s->has_file ? light_track_format(&s->file, size) : NULL;
}

char *light_track_session_drive_text(const LightTrackSession *s, size_t *size)
{
    size_t n = 0;
    char *const text = light_track_session_text(s, &n);
    if (text == NULL) return NULL;
    char *line = text;
    while (line != NULL && !(strncmp(line, "track", 5) == 0 && (line[5] == ' ' || line[5] == '\t'))) line = strchr(line, '\n') != NULL ? strchr(line, '\n') + 1 : NULL;
    if (line == NULL) {   /* no `track` line: as it is */
        if (size != NULL) *size = n;
        return text;
    }
    const size_t head = (size_t)(line - text), room = n + strlen(s->track) + 8;
    const char *rest = line + strcspn(line, "\r\n#");
    char *const out = malloc(room);
    if (out != NULL) {
        const int made = snprintf(out, room, "%.*strack %s%s", (int)head, text, s->track, rest);
        if (size != NULL) *size = (size_t)made;
    }
    free(text);
    return out;
}

void light_track_session_changed(LightTrackSession *s)
{
    s->dirty_known = 0;
}

int light_track_session_dirty(const LightTrackSession *s)
{
    if (!s->has_file) return 0;
    if (s->dirty_known) return s->dirty_value;
    LightTrackSession *keep = (LightTrackSession *)s;   // the kept answer is a cache, not state
    size_t n = 0;
    char *text = light_track_format(&s->file, &n);
    const int same = text != NULL && n == s->loaded_size && memcmp(text, s->loaded, n) == 0;
    free(text);
    keep->dirty_known = 1, keep->dirty_value = !same;
    return !same;
}

void light_track_session_revert(LightTrackSession *s)
{
    if (!s->has_file) return;
    LightTrack fresh;
    char why[LT_WHY];
    if (!light_track_parse(s->loaded, s->loaded_size, s->nodes, &fresh, why, sizeof why)) return;   /* it parsed when it was loaded: keep the copy if it somehow does not */
    light_track_free(&s->file);
    s->file = fresh;
    light_undo_clear(&s->undo);
    light_track_session_seen(s);
    s->dirty_known = 0;
}

void light_track_session_seen(LightTrackSession *s)
{
    if (!s->has_file) return;
    free(s->last);
    s->last = light_track_format(&s->file, &s->last_size);
}

void light_track_session_record(LightTrackSession *s, unsigned gesture)
{
    if (!s->has_file) return;
    size_t size = 0;
    char *const now = light_track_format(&s->file, &size);
    if (now != NULL && s->last != NULL && strcmp(now, s->last) != 0)
        light_undo_keep(&s->undo, s->last, s->last_size, &s->file, gesture);
    else
        free(s->last);
    s->last = now, s->last_size = size;
}

unsigned light_track_session_clamp_node(const LightTrackSession *s, long node)
{
    if (!s->has_file || s->nodes == 0 || node <= 0) return 0;
    return node >= (long)s->nodes ? s->nodes - 1 : (unsigned)node;
}

/* `text` into `tmp` (a file next to `path`); 1, or 0 with the reason */
static int write_temp(const char *tmp, const char *text, size_t size, char *why, size_t cap)
{
    FILE *f = fopen(tmp, "wb");
    int ok = f != NULL && fwrite(text, 1, size, f) == size;
    if (f != NULL && fclose(f) != 0) ok = 0;
    if (!ok) {
        refuse(why, cap, "cannot write %s: %s", tmp, strerror(errno));
        unlink(tmp);
    }
    return ok;
}

/* `text` as `path`, by way of a temporary file next to it; 1, or 0 with the reason and the file as it was */
static int write_file_whole(const char *path, const char *text, size_t size, char *why, size_t cap)
{
    char tmp[LIGHT_TRACK_SESSION_PATH + 72];
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    int ok = write_temp(tmp, text, size, why, cap);
    if (ok && rename(tmp, path) != 0) ok = refuse(why, cap, "cannot write %s: %s", path, strerror(errno));
    if (!ok) unlink(tmp);
    return ok;
}

/* the second engine's file at `path`, converted from today's */
static int make_engine_file(const LightTrackSession *s, const char *path, char *why, size_t cap)
{
    char today[LIGHT_TRACK_SESSION_PATH + 64];
    size_t size = 0;
    char *const text = engine_path(s, 1, today, sizeof today) ? read_all(today, &size) : NULL;
    if (text == NULL) return refuse(why, cap, "cannot read %s: %s", today, strerror(errno));
    LightTrack file;
    const int parsed = light_track_parse(text, size, s->nodes, &file, why, cap);
    free(text);
    if (!parsed) return 0;
    int ok = light_engine_file_convert(&file, why, cap) >= 0;
    size_t n = 0;
    char *const out = ok ? light_track_format(&file, &n) : NULL;
    if (ok && out == NULL) ok = refuse(why, cap, "out of memory");
    ok = ok && write_file_whole(path, out, n, why, cap);
    free(out);
    light_track_free(&file);
    return ok;
}

int light_track_session_set_engine(LightTrackSession *s, int engine, char *why, size_t cap)
{
    if (!s->has_file) {
        s->engine = engine;
        return 1;
    }
    if (engine_is_second(s->engine) == engine_is_second(engine)) {
        s->engine = engine;
        return 1;
    }
    if (light_track_session_dirty(s)) return refuse(why, cap, "the light has unsaved changes: Save or Revert before another light engine");
    char path[LIGHT_TRACK_SESSION_PATH + 64];
    if (!engine_path(s, engine, path, sizeof path)) return refuse(why, cap, "the light file's path is too long");
    if (engine_is_second(engine) && access(path, F_OK) != 0 && !make_engine_file(s, path, why, cap)) return 0;
    size_t size = 0;
    char *const text = read_all(path, &size);
    if (text == NULL) return refuse(why, cap, "cannot read %s: %s", path, strerror(errno));
    LightTrack file;
    if (!light_track_parse(text, size, s->nodes, &file, why, cap)) {
        free(text);
        return 0;
    }
    light_track_free(&s->file);
    s->file = file;
    free(s->loaded);
    s->loaded = text, s->loaded_size = size;
    s->engine = engine;
    light_undo_clear(&s->undo);
    light_track_session_seen(s);
    s->dirty_known = 0;
    return 1;
}

int light_track_session_save(LightTrackSession *s, char *why, size_t cap)
{
    if (!s->has_file) return refuse(why, cap, "there is no file to save: this track's light is made in code");
    if (s->file_path[0] == '\0' && !light_track_session_check_folder(s->dir, why, cap)) return 0;
    size_t size = 0;
    char *text = light_track_format(&s->file, &size);
    if (text == NULL) return refuse(why, cap, "out of memory");
    char path[LIGHT_TRACK_SESSION_PATH + 64];
    light_track_session_path(s, path, sizeof path);
    if (!write_file_whole(path, text, size, why, cap)) {
        free(text);
        return 0;
    }
    free(s->loaded);
    s->loaded = text;
    s->loaded_size = size;
    s->dirty_known = 1, s->dirty_value = 0;
    ++s->saves;
    return 1;
}
