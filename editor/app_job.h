/* One long step run off the window's thread, so the window goes on drawing (a slow or network disk must never freeze it): start it, ask every frame,
 * and use what it made once it has ended. What the step reads and writes is its own until then. No window. */
#ifndef TNFS_TRACK_EDITOR_APP_JOB_H
#define TNFS_TRACK_EDITOR_APP_JOB_H

#include <pthread.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    pthread_t thread;
    int started;   /* the thread was made and not joined yet */
    int running;   /* cleared by the thread's end: read with app_job_running */
    void (*work)(void *arg);
    void *arg;
    pthread_mutex_t lock;
} AppJob;

/* runs work(arg) in a thread; 0 when one is running already or the thread could not start. `job` starts zeroed */
int app_job_start(AppJob *job, void (*work)(void *arg), void *arg);
/* every frame: 1 while it runs; 0 once it has ended (joined then), or when none was started */
int app_job_running(AppJob *job);
/* gives a running one up to `ms` of the clock to end (a quick disk answers before the frame is drawn): 1 while it still runs, as app_job_running. The clock, not
 * a count of short sleeps: a system that stretches its timers (a busy or throttled Mac) makes each sleep many times longer */
int app_job_running_after(AppJob *job, int ms);
/* waits for a running one to end */
void app_job_wait(AppJob *job);
/* a test's slow disk (TNFS_JOB_SLOW_MS): what a long step calls, so a test sees the window go on drawing meanwhile. "held" instead of milliseconds: it waits for
 * app_job_release (--steps job-release), so what a test does meanwhile does not depend on how fast the machine draws */
void app_job_slow(void);
void app_job_release(void);

#ifdef __cplusplus
}
#endif
#endif
