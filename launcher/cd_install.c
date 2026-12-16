/* SPDX-License-Identifier: GPL-3.0-or-later */
/* See cd_install.h. */
#include "cd_install.h"

#include <stdio.h>
#include <stdlib.h>

#include <SDL3/SDL_atomic.h>
#include <SDL3/SDL_mutex.h>
#include <SDL3/SDL_thread.h>

#include "game/sys/data_copy.h"

struct CdInstall {
    SDL_Thread *thread;
    SDL_Mutex *lock;          /* guards `now` */
    SDL_AtomicInt cancel;
    CdInstallSnapshot now;
    char source[1024], dest[1024];
    const DataFile *files;
    int count;
};

static void set_state(CdInstall *job, CdInstallState state, const char *error)
{
    SDL_LockMutex(job->lock);
    job->now.state = state;
    snprintf(job->now.error, sizeof job->now.error, "%s", error);
    SDL_UnlockMutex(job->lock);
}

static int copied(void *user, int64_t bytes)
{
    CdInstall *job = user;
    SDL_LockMutex(job->lock);
    job->now.done = bytes;
    snprintf(job->now.file, sizeof job->now.file, "%s", data_copy_last_file());
    SDL_UnlockMutex(job->lock);
    return SDL_GetAtomicInt(&job->cancel) == 0;
}

/* on the job's thread, after the check: the one writer of `now.check` is done */
static void copy_chosen(CdInstall *job)
{
    const DataCheck *c = &job->now.check;
    const bool iso = job->now.iso;
    const char *const folder = c->root[0] != '\0' ? c->root : job->source;
    const int64_t total = iso ? data_copy_iso_size(job->source, c->root) : data_copy_size(folder);
    SDL_LockMutex(job->lock);
    job->now.total = total > 0 ? total : 0;
    SDL_UnlockMutex(job->lock);
    const bool ok = (iso ? data_copy_iso(job->source, c->root, job->dest, copied, job) : data_copy_tree(folder, job->dest, copied, job)) != 0;
    if (ok && c->matched != c->total) (void)data_mark_accepted(job->dest, c);   /* used anyway: the next start must not ask again */
    if (ok) set_state(job, CD_INSTALL_DONE, "");
    else if (SDL_GetAtomicInt(&job->cancel) != 0) set_state(job, CD_INSTALL_CANCELLED, "");
    else set_state(job, CD_INSTALL_FAILED, data_copy_error());
}

static int check_then_copy(void *user)
{
    CdInstall *job = user;
    const bool iso = job->now.iso;
    char why[200] = "";
    if (iso && !data_iso_readable(job->source, why, sizeof why)) {
        set_state(job, CD_INSTALL_UNREADABLE, why);
        return 0;
    }
    DataCheck c;
    const bool whole = (iso ? data_check_iso_against(job->source, job->files, job->count, &c) : data_check_against(job->source, job->files, job->count, &c)) != 0;
    SDL_LockMutex(job->lock);
    job->now.check = c;
    SDL_UnlockMutex(job->lock);
    if (SDL_GetAtomicInt(&job->cancel) != 0) set_state(job, CD_INSTALL_CANCELLED, "");
    else if (!whole) set_state(job, CD_INSTALL_UNEXPECTED, "");
    else {
        set_state(job, CD_INSTALL_COPYING, "");
        copy_chosen(job);
    }
    return 0;
}

static int copy_anyway(void *user)
{
    copy_chosen(user);
    return 0;
}

CdInstall *cd_install_start(const char *source, const char *dest, const DataFile *files, int count)
{
    CdInstall *job = calloc(1, sizeof *job);
    if (job == NULL) return NULL;
    snprintf(job->source, sizeof job->source, "%s", source);
    snprintf(job->dest, sizeof job->dest, "%s", dest);
    job->files = files != NULL ? files : DATA_MANIFEST;
    job->count = files != NULL ? count : DATA_MANIFEST_COUNT;
    job->now.iso = data_is_iso_path(source) != 0;
    job->now.state = CD_INSTALL_CHECKING;
    job->lock = SDL_CreateMutex();
    if (job->lock != NULL) job->thread = SDL_CreateThread(check_then_copy, "cd-install", job);
    if (job->thread == NULL) {
        cd_install_free(job);
        return NULL;
    }
    return job;
}

int cd_install_use_anyway(CdInstall *job)
{
    CdInstallSnapshot s;
    cd_install_snapshot(job, &s);
    if (s.state != CD_INSTALL_UNEXPECTED || !data_can_use_anyway(&s.check)) return 0;
    SDL_WaitThread(job->thread, NULL);   /* the check's thread has said its last */
    set_state(job, CD_INSTALL_COPYING, "");
    job->thread = SDL_CreateThread(copy_anyway, "cd-install", job);
    if (job->thread == NULL) set_state(job, CD_INSTALL_FAILED, "could not start the copy");
    return job->thread != NULL;
}

void cd_install_snapshot(CdInstall *job, CdInstallSnapshot *out)
{
    SDL_LockMutex(job->lock);
    *out = job->now;
    SDL_UnlockMutex(job->lock);
}

void cd_install_cancel(CdInstall *job)
{
    SDL_SetAtomicInt(&job->cancel, 1);
}

void cd_install_free(CdInstall *job)
{
    if (job == NULL) return;
    cd_install_cancel(job);
    SDL_WaitThread(job->thread, NULL);
    SDL_DestroyMutex(job->lock);
    free(job);
}

bool cd_install_installed(const char *dest) { return data_looks_installed(dest) != 0; }
