#include "car_build_job.h"

#include "app_job.h"
#include "formats/exchange.h"
#include "studio/car_kit.h"
#include "studio/car_kit_check.h"

#include <stdio.h>
#include <string.h>

void car_build_job_init(CarBuildJob *job)
{
    memset(job, 0, sizeof *job);
}

static void *build_thread(void *arg)
{
    CarBuildJob *job = arg;
    ExchangeError err;
    memset(&err, 0, sizeof err);
    char why[sizeof job->why] = "";
    app_job_slow();   /* TNFS_JOB_SLOW_MS: a test that must act while the car is being built */
    if (job->import) job->imported = job->wheels ? car_model_wheels(job->kit, job->png, job->wheel_percent, why, sizeof why) : job->texture ? car_model_texture(job->kit, &job->change, why, sizeof why) : car_model_import(job->kit, job->cd, &job->in, why, sizeof why);
    const int checked = car_kit_check(job->kit, &job->list);   /* a build checks first: its findings do not stop it (a model that does not build says so, and the build then says why) */
    const int ok = job->import && !job->imported ? (exchange_fail(&err, "%s", why), 0) : job->check ? checked || (exchange_fail(&err, "out of memory"), 0) :
        job->files_only ? car_kit_build_files(job->kit, &err) : car_kit_build_dir(job->kit, 0, &job->moved, &err);
    job->check_ok = checked;    pthread_mutex_lock(&job->lock);
    job->ok = ok;
    snprintf(job->why, sizeof job->why, "%s", ok ? "" : err.message);
    job->running = 0;
    pthread_mutex_unlock(&job->lock);
    return NULL;
}

static int start(CarBuildJob *job, const char *kit, int check, int files_only, const CarModelImport *in, const char *cd, const CarTextureChange *change,
                 const char *picture, int percent, char *why, size_t why_cap)
{
    if (job->started) {
        snprintf(why, why_cap, "a build runs already");
        return 0;
    }
    if (!job->ready) {
        pthread_mutex_init(&job->lock, NULL);
        job->ready = 1;
    }
    if (snprintf(job->kit, sizeof job->kit, "%s", kit) >= (int)sizeof job->kit) {
        snprintf(why, why_cap, "the kit's path is too long");
        return 0;
    }
    job->done = job->ok = 0;
    job->check = check;
    job->files_only = files_only;
    job->wheels = picture != NULL;
    if (picture != NULL) snprintf(job->png, sizeof job->png, "%s", picture), job->wheel_percent = percent;
    job->import = in != NULL || change != NULL || picture != NULL;
    job->texture = change != NULL;
    job->imported = 0;
    if (in != NULL) {
        snprintf(job->obj, sizeof job->obj, "%s", in->obj), snprintf(job->low, sizeof job->low, "%s", in->low != NULL ? in->low : "");
        snprintf(job->textures, sizeof job->textures, "%s", in->textures != NULL ? in->textures : ""), snprintf(job->cd, sizeof job->cd, "%s", cd);
        job->in = (CarModelImport){ job->obj, job->low, job->textures, in->keep_size };
    }
    if (change != NULL) {
        snprintf(job->name, sizeof job->name, "%s", change->name), snprintf(job->png, sizeof job->png, "%s", change->png != NULL ? change->png : "");
        snprintf(job->size, sizeof job->size, "%s", change->size != NULL ? change->size : "");
        job->change = (CarTextureChange){ change->resize, job->name, job->png, job->size, change->far_model };
    }
    car_check_free(&job->list);
    job->checked = job->check_ok = 0;
    job->why[0] = '\0';
    job->running = 1;
    const int err = pthread_create(&job->thread, NULL, build_thread, job);
    if (err != 0) {
        job->running = 0;
        snprintf(why, why_cap, "could not start the build: %s", strerror(err));
        return 0;
    }
    job->started = 1;
    return 1;
}

int car_build_job_start(CarBuildJob *job, const char *kit, char *why, size_t why_cap)
{
    return start(job, kit, 0, 0, NULL, NULL, NULL, NULL, 0, why, why_cap);
}

int car_build_job_start_files(CarBuildJob *job, const char *kit, char *why, size_t why_cap)
{
    return start(job, kit, 0, 1, NULL, NULL, NULL, NULL, 0, why, why_cap);
}

int car_build_job_start_check(CarBuildJob *job, const char *kit, char *why, size_t why_cap)
{
    return start(job, kit, 1, 0, NULL, NULL, NULL, NULL, 0, why, why_cap);
}

int car_build_job_busy(const CarBuildJob *job)
{
    return job->started;
}

int car_build_job_start_import(CarBuildJob *job, const char *kit, const char *cd, const CarModelImport *in, char *why, size_t why_cap)
{
    return start(job, kit, 0, 0, in, cd, NULL, NULL, 0, why, why_cap);
}

int car_build_job_start_texture(CarBuildJob *job, const char *kit, const CarTextureChange *in, char *why, size_t why_cap)
{
    return start(job, kit, 0, 0, NULL, NULL, in, NULL, 0, why, why_cap);
}

int car_build_job_start_wheels(CarBuildJob *job, const char *kit, const char *picture, int percent, char *why, size_t why_cap)
{
    return start(job, kit, 0, 0, NULL, NULL, NULL, picture, percent, why, why_cap);
}

int car_build_job_poll(CarBuildJob *job)
{
    if (!job->started) return 0;
    pthread_mutex_lock(&job->lock);
    const int running = job->running;
    pthread_mutex_unlock(&job->lock);
    if (running) return 1;
    pthread_join(job->thread, NULL);
    job->started = 0;
    job->done = 1;
    job->checked = job->check ? job->ok : job->check_ok;
    return 0;
}

void car_build_job_free(CarBuildJob *job)
{
    if (job->started) {
        pthread_join(job->thread, NULL);
        job->started = 0;
    }
    car_check_free(&job->list);
    job->checked = 0;
    if (job->ready) pthread_mutex_destroy(&job->lock);
    job->ready = 0;
}
