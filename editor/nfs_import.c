// See nfs_import.h.
#include "nfs_import.h"

#include "formats/exchange.h"
#include "studio/fsio.h"
#include "studio/hs_track.h"
#include "studio/nfs2.h"
#include "studio/nfs3.h"
#include "studio/track_project.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

enum { PATH_CAP = 1024 };

static int refuse(char *why, size_t cap, const char *what, const char *detail)
{
    snprintf(why, cap, "%s%s%s", what, detail[0] != '\0' ? ": " : "", detail);
    return 0;
}

void nfs_project_id(int game, int number, char *id, size_t cap)
{
    if (game == NFS_HS) {
        const char *folder = hs_track_folder(number);
        snprintf(id, cap, "hs-%s", folder != NULL ? folder : "");
        for (char *c = id; *c != '\0'; ++c) *c = (char)tolower((unsigned char)*c);
    } else if (game == NFS_II) snprintf(id, cap, "nfs2-tr%02d", number);
    else snprintf(id, cap, "nfs3-trk%03d", number);
}

int nfs_project_import(int game, const char *disc, int number, const char *donor, const char *cd, const char *tracks_dir, int *over, char *why, size_t why_cap)
{
    if (over != NULL) *over = 0;
    why[0] = '\0';
    char id[24], dir[PATH_CAP], raw[PATH_CAP], making[PATH_CAP];
    struct stat st;
    nfs_project_id(game, number, id, sizeof id);
    if (snprintf(dir, sizeof dir, "%s/%s", tracks_dir, id) >= (int)sizeof dir ||
        snprintf(making, sizeof making, "%s.making", dir) >= (int)sizeof making)
        return refuse(why, why_cap, "the path is too long", "");
    if (lstat(dir, &st) == 0) return refuse(why, why_cap, "the project is already there", "");
    if (mkdir(tracks_dir, 0755) != 0 && errno != EEXIST) return refuse(why, why_cap, "cannot make the workspace's tracks folder", strerror(errno));

    ExchangeError err = { { 0 } };
    if (!track_project_begin(dir, 0, raw, sizeof raw, &err)) return refuse(why, why_cap, err.message, "");
    const char *const folder = game == NFS_HS ? hs_track_folder(number) : NULL;
    const int imported = game == NFS_II   ? nfs2_track_import(disc, number, donor, cd, NULL, NULL, raw, 0, over, &err)
                         : folder != NULL ? hs_track_import(disc, folder, donor, cd, NULL, NULL, raw, 0, &err)
                                          : nfs3_track_import(disc, number, donor, cd, NULL, NULL, raw, 0, &err);
    int ok = track_project_end(imported, raw, game == NFS_II ? 2 : 3, donor, 0, making, 0, &err) || refuse(why, why_cap, err.message, "");
    if (ok) ok = rename(making, dir) == 0 || refuse(why, why_cap, "cannot make the project", strerror(errno));
    if (!ok) fsio_remove_tree(making);
    return ok;
}
