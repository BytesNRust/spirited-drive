// See nfs3_import.h.
#include "nfs3_import.h"

#include "aw6_import.h"
#include "formats/exchange.h"
#include "formats/tri.h"
#include "studio/fsio.h"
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

/* piece/ with its card picture, and project.ini, into `out` */
static int lay_out(const char *raw, int number, const char *donor, FileSet *out, char *why, size_t why_cap)
{
    FileSet piece;
    fileset_init(&piece);
    ExchangeError err = { { 0 } };
    char name[64], ini[512];
    Tri tri;
    int ok = fsio_read_tree(raw, &piece, &err) || refuse(why, why_cap, err.message, "");
    if (ok) {
        snprintf(name, sizeof name, "SIMDATA/MISC/N%03d1.TRI", number);
        const SetFile *f = fileset_find(&piece, name);
        ok = (f != NULL && tri_open(&tri, f->data, f->size) == TRI_OK) || refuse(why, why_cap, "the converted road does not open", "");
    }
    if (ok) ok = aw6_card_picture(&tri, &piece) || refuse(why, why_cap, "cannot draw the card picture", "");
    if (ok) {
        char base[4];
        snprintf(base, sizeof base, "%.*s", strncmp(donor, "TR", 2) == 0 ? 3 : 2, donor);   /* what the zip's patches start from (provenance.h) */
        const int len = snprintf(ini, sizeof ini,
                                 "source=nfs3\nbase=%s\nid=nfs3-trk%03d\nname=NFS III TRK%03d\nauthor=\ndescription=\nstem=N%03d\nkind=circuit\nsegments=1\nlaps=long\ntimes=day\nclamped=0\nring_gap_m=0\n",
                                 base, number, number, number);
        ok = (len > 0 && len < (int)sizeof ini && fileset_add(out, "project.ini", (const uint8_t *)ini, (size_t)len) && fileset_move_prefixed(out, &piece, "piece/")) ||
             refuse(why, why_cap, "cannot lay the project out", "");
    }
    fileset_free(&piece);
    return ok;
}

int nfs3_project_import(const char *disc, int number, const char *donor, const char *cd, const char *tracks_dir, char *why, size_t why_cap)
{
    why[0] = '\0';
    char dir[PATH_CAP], raw[PATH_CAP], making[PATH_CAP], mod[PATH_CAP];
    struct stat st;
    if (snprintf(dir, sizeof dir, "%s/nfs3-trk%03d", tracks_dir, number) >= (int)sizeof dir || snprintf(raw, sizeof raw, "%s.raw", dir) >= (int)sizeof raw ||
        snprintf(making, sizeof making, "%s.making", dir) >= (int)sizeof making || snprintf(mod, sizeof mod, "%s/mod.ini", raw) >= (int)sizeof mod)
        return refuse(why, why_cap, "the path is too long", "");
    if (lstat(dir, &st) == 0) return refuse(why, why_cap, "the project is already there", "");
    if (mkdir(tracks_dir, 0755) != 0 && errno != EEXIST) return refuse(why, why_cap, "cannot make the workspace's tracks folder", strerror(errno));

    ExchangeError err = { { 0 } };
    FileSet out;
    fileset_init(&out);
    int ok = nfs3_track_import(disc, number, donor, cd, NULL, NULL, raw, 0, &err) || refuse(why, why_cap, err.message, "");
    if (ok) {
        (void)remove(mod);   /* a project's card is made from project.ini */
        ok = lay_out(raw, number, donor, &out, why, why_cap);
    }
    if (ok) ok = fsio_write_tree(making, &out, 0, &err) || refuse(why, why_cap, err.message, "");
    if (ok) ok = rename(making, dir) == 0 || refuse(why, why_cap, "cannot make the project", strerror(errno));
    fsio_remove_tree(raw);
    if (!ok) fsio_remove_tree(making);
    fileset_free(&out);
    return ok;
}
