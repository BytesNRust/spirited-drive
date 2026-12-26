// See nfs_import.h.
#include "nfs_import.h"

#include "aw6_import.h"
#include "formats/exchange.h"
#include "formats/tri.h"
#include "studio/fsio.h"
#include "studio/nfs2.h"
#include "studio/nfs3.h"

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
    if (game == NFS_II) snprintf(id, cap, "nfs2-tr%02d", number);
    else snprintf(id, cap, "nfs3-trk%03d", number);
}

/* piece/ with its card picture, and project.ini, into `out` */
static int lay_out(int game, const char *raw, int number, const char *donor, FileSet *out, char *why, size_t why_cap)
{
    FileSet piece;
    fileset_init(&piece);
    ExchangeError err = { { 0 } };
    char name[64], ini[512], id[24], stem[8], label[32];
    nfs_project_id(game, number, id, sizeof id);
    snprintf(stem, sizeof stem, "%c%03d", game == NFS_II ? 'S' : 'N', number);   /* the pieces' stems (studio/nfs2_track.c, nfs3_track.c) */
    if (game == NFS_II) snprintf(label, sizeof label, "NFS II TR%02d", number);
    else nfs3_track_name(number, label, sizeof label);
    Tri tri;
    int ok = fsio_read_tree(raw, &piece, &err) || refuse(why, why_cap, err.message, "");
    if (ok) {
        snprintf(name, sizeof name, "SIMDATA/MISC/%s1.TRI", stem);
        const SetFile *f = fileset_find(&piece, name);
        ok = (f != NULL && tri_open(&tri, f->data, f->size) == TRI_OK) || refuse(why, why_cap, "the converted road does not open", "");
    }
    if (ok) ok = aw6_card_picture(&tri, &piece) || refuse(why, why_cap, "cannot draw the card picture", "");
    if (ok) {
        char base[4];
        snprintf(base, sizeof base, "%.*s", strncmp(donor, "TR", 2) == 0 ? 3 : 2, donor);   /* what the zip's patches start from (provenance.h) */
        const int len = snprintf(ini, sizeof ini,
                                 "source=nfs%d\nbase=%s\nid=%s\nname=%s\nauthor=\ndescription=\nstem=%s\nkind=circuit\nsegments=1\nlaps=long\ntimes=day\nclamped=0\nring_gap_m=0\ntraffic=yes\npolice=yes\n",
                                 game, base, id, label, stem);
        ok = (len > 0 && len < (int)sizeof ini && fileset_add(out, "project.ini", (const uint8_t *)ini, (size_t)len) && fileset_move_prefixed(out, &piece, "piece/")) ||
             refuse(why, why_cap, "cannot lay the project out", "");
    }
    fileset_free(&piece);
    return ok;
}

int nfs_project_import(int game, const char *disc, int number, const char *donor, const char *cd, const char *tracks_dir, int *over, char *why, size_t why_cap)
{
    if (over != NULL) *over = 0;
    why[0] = '\0';
    char id[24], dir[PATH_CAP], raw[PATH_CAP], making[PATH_CAP], mod[PATH_CAP];
    struct stat st;
    nfs_project_id(game, number, id, sizeof id);
    if (snprintf(dir, sizeof dir, "%s/%s", tracks_dir, id) >= (int)sizeof dir || snprintf(raw, sizeof raw, "%s.raw", dir) >= (int)sizeof raw ||
        snprintf(making, sizeof making, "%s.making", dir) >= (int)sizeof making || snprintf(mod, sizeof mod, "%s/mod.ini", raw) >= (int)sizeof mod)
        return refuse(why, why_cap, "the path is too long", "");
    if (lstat(dir, &st) == 0) return refuse(why, why_cap, "the project is already there", "");
    if (mkdir(tracks_dir, 0755) != 0 && errno != EEXIST) return refuse(why, why_cap, "cannot make the workspace's tracks folder", strerror(errno));

    ExchangeError err = { { 0 } };
    FileSet out;
    fileset_init(&out);
    int ok = (game == NFS_II ? nfs2_track_import(disc, number, donor, cd, NULL, NULL, raw, 0, over, &err)
                             : nfs3_track_import(disc, number, donor, cd, NULL, NULL, raw, 0, &err)) ||
             refuse(why, why_cap, err.message, "");
    if (ok) {
        (void)remove(mod);   /* a project's card is made from project.ini */
        ok = lay_out(game, raw, number, donor, &out, why, why_cap);
    }
    if (ok) ok = fsio_write_tree(making, &out, 0, &err) || refuse(why, why_cap, err.message, "");
    if (ok) ok = rename(making, dir) == 0 || refuse(why, why_cap, "cannot make the project", strerror(errno));
    fsio_remove_tree(raw);
    if (!ok) fsio_remove_tree(making);
    fileset_free(&out);
    return ok;
}
