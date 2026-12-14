/* A program run from Studio in the background (dep59 car editor E2): its output (both streams) kept for a log panel, polled every frame, stopped by SIGTERM to its
 * whole process group (on Windows: its job), its exit code told. No window. */
#ifndef TNFS_TRACK_EDITOR_PROC_RUN_H
#define TNFS_TRACK_EDITOR_PROC_RUN_H

#include <stddef.h>
#include <sys/types.h>

enum { PROC_LOG_MAX = 65536 };

typedef struct {
    int running;
    int finished;              /* it ran and ended: `exit_code` is told */
    int exit_code;             /* its status; 128 + the signal when it was ended by one */
    int stopped;               /* Stop was asked for */
    pid_t pid;
    int fd;                    /* the read end of its output, -1 when closed (not used on Windows) */
#ifdef _WIN32
    void *process, *job, *pipe;   /* its handles while it runs; the job holds all it starts */
#endif
    char *log;                 /* malloc'd, `log_len` bytes, NUL terminated: its output; the last PROC_LOG_MAX */
    size_t log_len;
    int log_cut;               /* the start of the output was dropped */
    size_t log_total;          /* bytes ever logged: the new ones since a look are the log's last */
    int input;                 /* started with proc_start_input and its input still open */
#ifdef _WIN32
    void *input_pipe;
#else
    int input_fd;
#endif
    char *pending;             /* written but not yet taken by the pipe: `pending_len` bytes from `pending_at` */
    size_t pending_at, pending_len, pending_cap;
} ProcRun;

/* Runs argv[0] (a path) with `argv` and the environment `envp` (both NULL terminated), no input, in its own process group; `cwd` NULL keeps the folder.
 * 1 when it started, 0 with `why`. */
int proc_start(ProcRun *p, char *const argv[], char *const envp[], const char *cwd, char *why, size_t why_cap);
/* as proc_start, with an input the caller writes (proc_write) */
int proc_start_input(ProcRun *p, char *const argv[], char *const envp[], const char *cwd, char *why, size_t why_cap);
/* appends to its input and sends what the pipe takes now, never waiting; proc_poll sends the rest. 0 when it takes no input (ended, or closed it) or
 * without memory. */
int proc_write(ProcRun *p, const void *data, size_t n);
/* the bytes written that the pipe has not taken yet */
size_t proc_pending(const ProcRun *p);
/* takes what it has written and sees whether it ended: 1 while it runs; when it ends `finished` and `exit_code` are set */
int proc_poll(ProcRun *p);
/* asks it to end (SIGTERM to its whole group); proc_poll tells when it has */
void proc_stop(ProcRun *p);
/* ends it if it runs (and waits), frees the log, leaves the struct ready for proc_start */
void proc_free(ProcRun *p);

#endif
