/* See app_job.h. */
#include "app_job.h"

#include <SDL3/SDL_atomic.h>
#include <SDL3/SDL_timer.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

static SDL_AtomicInt released;

void app_job_release(void)
{
    SDL_SetAtomicInt(&released, 1);
}

void app_job_slow(void)
{
    enum { HELD_MS = 10, HELD_MOST = 60000 / HELD_MS };   /* a run that fails before its job-release still ends */
    const char *const ms = getenv("TNFS_JOB_SLOW_MS");
    if (ms == NULL) return;
    if (strcmp(ms, "held") != 0) {
        SDL_Delay((Uint32)atoi(ms));
        return;
    }
    for (int i = 0; i < HELD_MOST && !SDL_GetAtomicInt(&released); i++) SDL_Delay(HELD_MS);
}

static void *run(void *p)
{
    AppJob *job = (AppJob *)p;
    job->work(job->arg);
    pthread_mutex_lock(&job->lock);
    job->running = 0;
    pthread_mutex_unlock(&job->lock);
    return NULL;
}

int app_job_start(AppJob *job, void (*work)(void *arg), void *arg)
{
    pthread_attr_t attr;
    if (job->started || pthread_mutex_init(&job->lock, NULL) != 0) return 0;
    job->work = work, job->arg = arg, job->running = 1;
    int ok = pthread_attr_init(&attr) == 0;
    if (ok) {
        (void)pthread_attr_setstacksize(&attr, (size_t)8 << 20);   /* a thread's own is small on macOS: the converters keep paths and tables on it */
        ok = pthread_create(&job->thread, &attr, run, job) == 0;
        pthread_attr_destroy(&attr);
    }
    if (!ok) {
        job->running = 0;
        pthread_mutex_destroy(&job->lock);
        return 0;
    }
    job->started = 1;
    return 1;
}

int app_job_running_after(AppJob *job, int ms)
{
    const Uint64 until = SDL_GetTicks() + (Uint64)ms;
    int running = app_job_running(job);
    while (running && SDL_GetTicks() < until) SDL_Delay(2), running = app_job_running(job);
    return running;
}

void app_job_wait(AppJob *job)
{
    if (!job->started) return;
    pthread_join(job->thread, NULL);
    pthread_mutex_destroy(&job->lock);
    job->started = 0;
}

int app_job_running(AppJob *job)
{
    if (!job->started) return 0;
    pthread_mutex_lock(&job->lock);
    const int running = job->running;
    pthread_mutex_unlock(&job->lock);
    if (running) return 1;
    app_job_wait(job);
    return 0;
}
