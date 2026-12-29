/* See track_mask_make_psd.h. */
#include "track_mask_make_psd.h"

#include "formats/psd_write.h"
#include "track_masks.h"

#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

enum { MP_PATH = 1024, MP_MAX_SIDE = 8192 };

__attribute__((format(printf, 3, 4))) static int say(char *why, size_t cap, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(why, cap, fmt, ap);
    va_end(ap);
    return 0;
}

uint8_t *track_mask_psd_bytes(const uint8_t *rgba, int w, int h, int reference, size_t *len)
{
    return w > MP_MAX_SIDE || h > MP_MAX_SIDE ? NULL : psd_write_masked(reference ? TRACK_MASK_REFERENCE_LAYER : TRACK_MASK_TEXTURE_LAYER, rgba, NULL, w, h, len);
}

static int mkdirs(const char *path)   /* path and its parents, as mkdir -p */
{
    char tmp[MP_PATH];
    snprintf(tmp, sizeof tmp, "%s", path);
    for (char *s = tmp + 1; *s != '\0'; ++s)
        if (*s == '/') {
            *s = '\0';
            if (mkdir(tmp, 0755) != 0 && errno != EEXIST) return 0;
            *s = '/';
        }
    return mkdir(tmp, 0755) == 0 || errno == EEXIST;
}

int track_mask_make_psd(const char *root, const char *name, const uint8_t *rgba, int w, int h, int reference, char *why, size_t why_cap)
{
    char dir[MP_PATH], dest[MP_PATH], tmp[MP_PATH];
    if (rgba == NULL || w <= 0 || h <= 0) return say(why, why_cap, "%s has no pixels to make a PSD from", name);
    if (name[0] == '\0' || strchr(name, '/') != NULL || strchr(name, '.') != NULL) return say(why, why_cap, "\"%s\" is not a texture name", name);
    char png[MP_PATH];
    track_masks_folders(root, dir, png, sizeof dir);
    const char *const shown = dir + strlen(root) + 1;   /* "art-source/masks", or a kit's "art-source/textures" */
    snprintf(dest, sizeof dest, "%s/%s.psd", dir, name);
    snprintf(tmp, sizeof tmp, "%s/.%s.psd.part", dir, name);
    if (access(dest, F_OK) == 0) return say(why, why_cap, "%s.psd is already in %s: Studio does not overwrite a PSD", name, shown);
    size_t len = 0;
    uint8_t *bytes = track_mask_psd_bytes(rgba, w, h, reference, &len);
    if (bytes == NULL) return say(why, why_cap, "the PSD of %s could not be made (%dx%d)", name, w, h);
    int ok = mkdirs(dir);
    if (!ok) say(why, why_cap, "%s could not be made: %s", shown, strerror(errno));
    FILE *f = ok ? fopen(tmp, "wb") : NULL;
    if (ok && f == NULL) ok = say(why, why_cap, "%s could not be written: %s", name, strerror(errno));
    if (f != NULL) {
        const int wrote = fwrite(bytes, 1, len, f) == len;
        if (fclose(f) != 0 || !wrote) ok = say(why, why_cap, "%s.psd could not be written: %s", name, strerror(errno));
    }
    free(bytes);
    if (ok && access(dest, F_OK) != 0 && rename(tmp, dest) != 0) ok = say(why, why_cap, "%s.psd could not be put in %s: %s", name, shown, strerror(errno));
    if (!ok) unlink(tmp);
    else why[0] = '\0';
    return ok;
}
