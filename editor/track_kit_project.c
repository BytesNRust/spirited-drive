#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE
#define _DEFAULT_SOURCE
/* See track_kit_project.h. */
#include "track_kit_project.h"

#include "formats/mod_ini.h"
#include "formats/track_kit_paths.h"
#include "formats/track_piece.h"
#include "studio/fsio.h"
#include "studio/track_kit.h"

#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

enum { KIT_PATH = 1024 };

static int regular(const char *path)
{
    struct stat st;
    return stat(path, &st) == 0 && S_ISREG(st.st_mode);
}

static int refuse(char *why, size_t cap, const char *what, const char *of)
{
    snprintf(why, cap, "%s%s%s", what, of[0] != '\0' ? ": " : "", of);
    return 0;
}

int track_kit_present(const char *dir)
{
    char card[KIT_PATH], road[KIT_PATH];
    struct stat st;
    if (dir == NULL || dir[0] == '\0') return 0;
    if (snprintf(card, sizeof card, "%s/%s", dir, TRACK_KIT_MOD_INI) >= (int)sizeof card || snprintf(road, sizeof road, "%s/stage1/road", dir) >= (int)sizeof road) return 0;
    return regular(card) && stat(road, &st) == 0 && S_ISDIR(st.st_mode);
}

/* 1 when the card `file` of a project in `tracks_dir` has this stem */
static int says_stem(const char *path, const char *stem)
{
    FILE *f = fopen(path, "r");
    if (f == NULL) return 0;
    char line[256];
    int found = 0;
    while (!found && fgets(line, sizeof line, f) != NULL) {
        line[strcspn(line, "\r\n")] = '\0';
        found = strncmp(line, "stem=", 5) == 0 && strcmp(line + 5, stem) == 0;
    }
    fclose(f);
    return found;
}

int track_kit_stem_taken(const char *tracks_dir, const char *stem)
{
    DIR *d = opendir(tracks_dir);
    if (d == NULL) return 0;
    int taken = 0;
    for (struct dirent *e; !taken && (e = readdir(d)) != NULL;) {
        if (e->d_name[0] == '.') continue;
        char path[KIT_PATH];
        const char *const cards[] = { TRACK_KIT_MOD_INI, "project.ini" };
        for (int c = 0; !taken && c < 2; ++c)
            if (snprintf(path, sizeof path, "%s/%s/%s", tracks_dir, e->d_name, cards[c]) < (int)sizeof path) taken = says_stem(path, stem);
    }
    closedir(d);
    return taken;
}

int track_kit_stem(const char *tracks_dir, const char *id, char *stem, size_t cap)
{
    char base[TRACK_PIECE_STEM_MAX + 1];
    size_t n = 0;
    for (const char *c = id; *c != '\0' && n < TRACK_PIECE_STEM_MAX; ++c)
        if (isalnum((unsigned char)*c)) base[n++] = (char)toupper((unsigned char)*c);
    base[n] = '\0';
    if (!track_piece_stem_ok(base)) {   /* empty, or a beginning of the game's own tracks: an X in front makes it ours */
        char with_x[TRACK_PIECE_STEM_MAX + 1];
        snprintf(with_x, sizeof with_x, "X%.*s", TRACK_PIECE_STEM_MAX - 1, base);
        snprintf(base, sizeof base, "%s", with_x);
    }
    char cand[TRACK_PIECE_STEM_MAX + 1];
    snprintf(cand, sizeof cand, "%s", base);
    for (int k = 1; track_kit_stem_taken(tracks_dir, cand); ++k) {
        if (k > 99) return 0;
        snprintf(cand, sizeof cand, "%.*s%02d", TRACK_PIECE_STEM_MAX - 2, base, k);
    }
    if (!track_piece_stem_ok(cand) || strlen(cand) >= cap) return 0;
    snprintf(stem, cap, "%s", cand);
    return 1;
}

int track_kit_new(const char *cd, const char *port, const char *tracks_dir, const char *id, const char *name, const char *from, char *dir, size_t dir_cap,
                  char *why, size_t why_cap)
{
    why[0] = '\0';
    char stem[TRACK_PIECE_STEM_MAX + 1], making[KIT_PATH];
    struct stat st;
    if (name == NULL || name[strspn(name, " ")] == '\0') return refuse(why, why_cap, "give the track a name", "");
    if (id == NULL || !mod_ini_id_ok(id)) return refuse(why, why_cap, "the id is small letters, digits and -", "");
    if (snprintf(dir, dir_cap, "%s/%s", tracks_dir, id) >= (int)dir_cap || snprintf(making, sizeof making, "%s.making", dir) >= (int)sizeof making)
        return refuse(why, why_cap, "the path is too long", "");
    if (lstat(dir, &st) == 0) return refuse(why, why_cap, "a track with this id exists already", id);
    if (!track_kit_stem(tracks_dir, id, stem, sizeof stem)) return refuse(why, why_cap, "no stem is free for", id);
    if (mkdir(tracks_dir, 0755) != 0 && errno != EEXIST) return refuse(why, why_cap, "cannot make the workspace's tracks folder", strerror(errno));
    char *argv[] = { "track",      "kit",      "--from",     (char *)from, "--id",     (char *)id, "--stem", stem,
                     "--out",      making,     "--name",     (char *)name, "--data",   (char *)cd, "--port-data", (char *)port };
    ExchangeError err = { { 0 } };
    int ok = track_kit_command((int)(sizeof argv / sizeof argv[0]), argv, &err);
    if (!ok) refuse(why, why_cap, err.message, "");
    else if (rename(making, dir) != 0) ok = refuse(why, why_cap, "cannot make the kit", strerror(errno));
    if (!ok) fsio_remove_tree(making);
    return ok;
}
