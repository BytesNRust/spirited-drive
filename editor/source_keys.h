/* The sources Studio keeps a folder for (sources.h), and the name each is kept under in the settings file: said once, for the check, the file and the App. */
#ifndef TNFS_EDITOR_SOURCE_KEYS_H
#define TNFS_EDITOR_SOURCE_KEYS_H

enum { SOURCE_TNFS, SOURCE_AW6, SOURCE_NFS3, SOURCE_OD1, SOURCE_NFS2, SOURCE_GT2, SOURCE_COUNT };

static inline const char *source_key(int which)
{
    static const char *const KEY[SOURCE_COUNT] = { "tnfs", "aw6", "nfs3", "od1", "nfs2", "gt2" };
    return which >= 0 && which < SOURCE_COUNT ? KEY[which] : "";
}

#endif
