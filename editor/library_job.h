/* The Library's scan (library.h library_scan) off the window's thread: on a slow disk the start screen draws at once and fills when the workspace has been read. One scan at a
 * time: a start while one runs is kept and made when it ends. No window. */
#ifndef TNFS_TRACK_EDITOR_LIBRARY_JOB_H
#define TNFS_TRACK_EDITOR_LIBRARY_JOB_H

#include "library.h"

typedef struct LibraryJob LibraryJob;

LibraryJob *library_job_new(void);
/* reads `workspace` in a thread; while one runs, `workspace` is read after it and the running one's rows are not handed out */
void library_job_start(LibraryJob *job, const char *workspace);
/* waits up to `ms` for the running scan to end: a small workspace is there in the same frame. 1 when nothing runs */
int library_job_wait(LibraryJob *job, int ms);
/* every frame: 1 once, with the rows copied to `rows` (at most `cap`) and `n`, when the last started scan has ended */
int library_job_poll(LibraryJob *job, LibraryRow *rows, int cap, int *n);
int library_job_busy(const LibraryJob *job);
/* does not wait: a scan held by the disk is left to end on its own */
void library_job_free(LibraryJob *job);

#endif
