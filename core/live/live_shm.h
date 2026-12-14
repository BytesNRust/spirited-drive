/* port (live view): a named block of memory two processes map (shm_open on macOS and Linux, a file mapping on Windows) */
#ifndef TNFS_LIVE_SHM_H
#define TNFS_LIVE_SHM_H

#include <stddef.h>

typedef struct {
    void *data;    /* NULL: not open */
    size_t size;
    void *handle;  /* Windows' mapping */
    char name[32]; /* the creator's, to take the name away on close; "" for an opener */
} LiveShm;

/* `name`: letters, digits and '-', 30 at most (macOS's limit). create fails when the name is taken; open when it is not there. 1 on success. */
int live_shm_create(LiveShm *m, const char *name, size_t size);
int live_shm_open(LiveShm *m, const char *name, size_t size);
void live_shm_close(LiveShm *m);

#endif
