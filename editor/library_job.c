/* See library_job.h. The thread owns the job until it ends: freeing a running job only marks it, and the thread releases it. */
#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE
#define _DEFAULT_SOURCE
#include "library_job.h"

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

struct LibraryJob {
    pthread_mutex_t lock;
    int running;   /* a thread works on the job */
    int ready;     /* `rows` hold the last started scan, not handed out yet */
    int again;     /* `next` was asked for while the thread ran */
    int freed;     /* nobody waits for it: the thread releases the job */
    int n;
    char workspace[LIBRARY_PATH], next[LIBRARY_PATH];
    LibraryRow rows[LIBRARY_MAX];
};

LibraryJob *library_job_new(void)
{
    LibraryJob *job = calloc(1, sizeof *job);
    if (job != NULL) pthread_mutex_init(&job->lock, NULL);
    return job;
}

static void release(LibraryJob *job)
{
    pthread_mutex_destroy(&job->lock);
    free(job);
}

static void *scan_thread(void *arg)
{
    LibraryJob *job = arg;
    for (;;) {
        const int n = library_scan(job->workspace, job->rows, LIBRARY_MAX);   /* `workspace` and `rows` are the thread's while it runs */
        pthread_mutex_lock(&job->lock);
        if (job->again && !job->freed) {
            job->again = 0;
            memcpy(job->workspace, job->next, sizeof job->workspace);
            pthread_mutex_unlock(&job->lock);
            continue;
        }
        job->n = n;
        job->ready = 1;
        job->running = 0;
        const int freed = job->freed;
        pthread_mutex_unlock(&job->lock);
        if (freed) release(job);
        return NULL;
    }
}

void library_job_start(LibraryJob *job, const char *workspace)
{
    pthread_mutex_lock(&job->lock);
    job->ready = 0;
    if (job->running) {
        snprintf(job->next, sizeof job->next, "%s", workspace);
        job->again = 1;
        pthread_mutex_unlock(&job->lock);
        return;
    }
    snprintf(job->workspace, sizeof job->workspace, "%s", workspace);
    job->running = 1;
    pthread_mutex_unlock(&job->lock);
    pthread_t thread;
    if (pthread_create(&thread, NULL, scan_thread, job) == 0) {
        pthread_detach(thread);
        return;
    }
    scan_thread(job);   /* no thread to be had: read here, the window held, rather than showing no projects */
}

int library_job_busy(const LibraryJob *job)
{
    LibraryJob *j = (LibraryJob *)job;
    pthread_mutex_lock(&j->lock);
    const int running = j->running;
    pthread_mutex_unlock(&j->lock);
    return running;
}

int library_job_wait(LibraryJob *job, int ms)
{
    const struct timespec step = { 0, 2000000L };
    for (int i = 0; i < ms / 2 && library_job_busy(job); ++i) nanosleep(&step, NULL);
    return !library_job_busy(job);
}

int library_job_poll(LibraryJob *job, LibraryRow *rows, int cap, int *n)
{
    pthread_mutex_lock(&job->lock);
    const int ready = job->ready;
    if (ready) {
        *n = job->n < cap ? job->n : cap;
        memcpy(rows, job->rows, (size_t)*n * sizeof *rows);
        job->ready = 0;
    }
    pthread_mutex_unlock(&job->lock);
    return ready;
}

void library_job_free(LibraryJob *job)
{
    if (job == NULL) return;
    pthread_mutex_lock(&job->lock);
    const int running = job->running;
    job->freed = 1;
    pthread_mutex_unlock(&job->lock);
    if (!running) release(job);
}
