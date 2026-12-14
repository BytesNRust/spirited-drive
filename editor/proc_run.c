#include "proc_run.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

static int refuse(char *why, size_t cap, const char *format, ...) __attribute__((format(printf, 3, 4)));
static int refuse(char *why, size_t cap, const char *format, ...)
{
    if (why != NULL && cap > 0) {
        va_list args;
        va_start(args, format);
        vsnprintf(why, cap, format, args);
        va_end(args);
    }
    return 0;
}

static void log_add(ProcRun *p, const char *data, size_t n)
{
    p->log_total += n;
    if (n > PROC_LOG_MAX) {
        data += n - PROC_LOG_MAX;
        n = PROC_LOG_MAX;
        p->log_cut = 1;
    }
    if (p->log_len + n > PROC_LOG_MAX) {   /* the start goes, up to the end of a line */
        size_t drop = p->log_len + n - PROC_LOG_MAX;
        const char *nl = memchr(p->log + drop, '\n', p->log_len - drop);
        if (nl != NULL && (size_t)(nl - (p->log + drop)) < 256) drop = (size_t)(nl - p->log) + 1;
        if (drop > p->log_len) drop = p->log_len;
        memmove(p->log, p->log + drop, p->log_len - drop);
        p->log_len -= drop;
        p->log_cut = 1;
    }
    memcpy(p->log + p->log_len, data, n);
    p->log_len += n;
    p->log[p->log_len] = '\0';
}

static void input_close(ProcRun *p);
/* what of `data` the pipe takes now: the count, 0 when it is full, -1 when it takes no more */
static long input_send(ProcRun *p, const char *data, size_t n);

static void input_flush(ProcRun *p)
{
    while (p->input && p->pending_len > 0) {
        const long sent = input_send(p, p->pending + p->pending_at, p->pending_len);
        if (sent < 0) input_close(p);
        if (sent <= 0) return;
        p->pending_at += (size_t)sent;
        p->pending_len -= (size_t)sent;
    }
}

int proc_write(ProcRun *p, const void *data, size_t n)
{
    if (!p->running || !p->input) return 0;
    if (p->pending_at > 0) {
        memmove(p->pending, p->pending + p->pending_at, p->pending_len);
        p->pending_at = 0;
    }
    if (n > p->pending_cap - p->pending_len) {
        char *const grown = realloc(p->pending, p->pending_len + n);
        if (grown == NULL) return 0;
        p->pending = grown;
        p->pending_cap = p->pending_len + n;
    }
    memcpy(p->pending + p->pending_len, data, n);
    p->pending_len += n;
    input_flush(p);
    return p->input;
}

size_t proc_pending(const ProcRun *p) { return p->input ? p->pending_len : 0; }

#ifdef _WIN32

/* one argument of a command line, quoted so that the program reads it back as it is (the C runtime's rules): backslashes count only before a quote */
static size_t quote_word(char *out, const char *word)
{
    size_t n = 0, slashes = 0;
    out[n++] = '"';
    for (const char *c = word; *c != '\0'; ++c) {
        if (*c == '"')
            for (size_t i = 0; i < slashes + 1; ++i) out[n++] = '\\';
        slashes = *c == '\\' ? slashes + 1 : 0;
        out[n++] = *c;
    }
    for (size_t i = 0; i < slashes; ++i) out[n++] = '\\';
    out[n++] = '"';
    return n;
}

static char *command_line(char *const argv[])
{
    size_t cap = 1;
    for (int i = 0; argv[i] != NULL; ++i) cap += 2 * strlen(argv[i]) + 3;
    char *line = malloc(cap);
    if (line == NULL) return NULL;
    size_t n = 0;
    for (int i = 0; argv[i] != NULL; ++i) {
        if (i > 0) line[n++] = ' ';
        n += quote_word(line + n, argv[i]);
    }
    line[n] = '\0';
    return line;
}

/* "K=V" one after another, each with its NUL, and one more NUL at the end */
static char *environment_block(char *const envp[])
{
    size_t cap = 2;
    for (int i = 0; envp[i] != NULL; ++i) cap += strlen(envp[i]) + 1;
    char *block = malloc(cap);
    if (block == NULL) return NULL;
    size_t n = 0;
    for (int i = 0; envp[i] != NULL; ++i) {
        const size_t len = strlen(envp[i]) + 1;
        memcpy(block + n, envp[i], len);
        n += len;
    }
    if (n == 0) block[n++] = '\0';
    block[n] = '\0';
    return block;
}

static void drain(ProcRun *p)
{
    char buf[4096];
    for (int turns = 0; p->pipe != NULL && turns < 64; ++turns) {   /* bounded: a program that writes without end must not hold the frame */
        DWORD waiting = 0, got = 0;
        if (!PeekNamedPipe(p->pipe, NULL, 0, NULL, &waiting, NULL) || waiting == 0) break;
        if (!ReadFile(p->pipe, buf, waiting < sizeof buf ? waiting : (DWORD)sizeof buf, &got, NULL) || got == 0) break;
        log_add(p, buf, got);
    }
}

static void input_close(ProcRun *p)
{
    if (p->input) CloseHandle(p->input_pipe);
    p->input_pipe = NULL;
    p->input = 0;
    p->pending_at = p->pending_len = 0;
}

static long input_send(ProcRun *p, const char *data, size_t n)
{
    DWORD sent = 0;
    if (!WriteFile(p->input_pipe, data, n < 4096 ? (DWORD)n : 4096u, &sent, NULL)) return -1;   /* PIPE_NOWAIT: 0 sent when it is full */
    return (long)sent;
}

static void close_all(ProcRun *p)
{
    input_close(p);
    if (p->pipe != NULL) CloseHandle(p->pipe);
    if (p->process != NULL) CloseHandle(p->process);
    if (p->job != NULL) CloseHandle(p->job);   /* ends what the program left behind (KILL_ON_JOB_CLOSE) */
    p->pipe = p->process = p->job = NULL;
}

static int start(ProcRun *p, char *const argv[], char *const envp[], const char *cwd, char *why, size_t why_cap, int with_input)
{
    char *log = malloc(PROC_LOG_MAX + 1), *line = command_line(argv), *block = environment_block(envp);
    SECURITY_ATTRIBUTES inherit = { sizeof inherit, NULL, TRUE };
    HANDLE in_read = NULL, in_write = NULL;
    HANDLE read = NULL, write = NULL, job = CreateJobObjectA(NULL, NULL);
    HANDLE nul = CreateFileA("NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &inherit, OPEN_EXISTING, 0, NULL);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits;
    memset(&limits, 0, sizeof limits);
    limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    PROCESS_INFORMATION made;
    int started = 0;
    if (log != NULL && line != NULL && block != NULL && job != NULL && nul != INVALID_HANDLE_VALUE &&
        SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limits, sizeof limits) && CreatePipe(&read, &write, &inherit, 0) &&
        SetHandleInformation(read, HANDLE_FLAG_INHERIT, 0)) {   /* only the child's end is inherited */
        STARTUPINFOA info;
        memset(&info, 0, sizeof info);
        info.cb = sizeof info;
        info.dwFlags = STARTF_USESTDHANDLES;
        info.hStdInput = nul;
        DWORD nowait = PIPE_READMODE_BYTE | PIPE_NOWAIT;
        if (with_input && CreatePipe(&in_read, &in_write, &inherit, 65536) && SetHandleInformation(in_write, HANDLE_FLAG_INHERIT, 0) &&
            SetNamedPipeHandleState(in_write, &nowait, NULL, NULL))
            info.hStdInput = in_read;
        info.hStdOutput = write;
        info.hStdError = write;
        /* suspended until it is in the job, so that nothing it starts can be outside it */
        started = (!with_input || info.hStdInput == in_read) && CreateProcessA(argv[0], line, NULL, NULL, TRUE, CREATE_NO_WINDOW | CREATE_SUSPENDED, block, cwd, &info, &made) != 0;
        if (started && !AssignProcessToJobObject(job, made.hProcess)) {
            TerminateProcess(made.hProcess, 1);
            CloseHandle(made.hProcess);
            CloseHandle(made.hThread);
            started = 0;
        }
    }
    const DWORD error = started ? 0 : GetLastError();
    if (write != NULL) CloseHandle(write);
    if (nul != INVALID_HANDLE_VALUE) CloseHandle(nul);
    if (in_read != NULL) CloseHandle(in_read);
    free(line);
    free(block);
    if (!started) {
        if (in_write != NULL) CloseHandle(in_write);
        if (read != NULL) CloseHandle(read);
        if (job != NULL) CloseHandle(job);
        free(log);
        return refuse(why, why_cap, "could not start %s: Windows error %lu", argv[0], (unsigned long)error);
    }
    ResumeThread(made.hThread);
    CloseHandle(made.hThread);
    free(p->log);
    free(p->pending);
    memset(p, 0, sizeof *p);
    p->running = 1;
    p->fd = -1;
    p->pipe = read;
    p->process = made.hProcess;
    p->job = job;
    p->input = with_input;
    p->input_pipe = in_write;
    p->log = log;
    p->log[0] = '\0';
    return 1;
}

int proc_poll(ProcRun *p)
{
    if (!p->running) return 0;
    input_flush(p);
    drain(p);
    if (WaitForSingleObject(p->process, 0) != WAIT_OBJECT_0) return 1;
    drain(p);
    DWORD code = 1;
    if (!GetExitCodeProcess(p->process, &code)) code = 1;
    close_all(p);
    p->running = 0;
    p->finished = 1;
    p->exit_code = (int)code;
    return 0;
}

void proc_stop(ProcRun *p)
{
    if (!p->running) return;
    p->stopped = 1;
    TerminateJobObject(p->job, 128 + 15);   /* the status a stopped program has on the other systems (SIGTERM) */
}

void proc_free(ProcRun *p)
{
    if (p->running) {
        TerminateJobObject(p->job, 1);
        WaitForSingleObject(p->process, 5000);
        close_all(p);
    }
    input_close(p);
    free(p->log);
    free(p->pending);
    memset(p, 0, sizeof *p);
    p->fd = -1;
}

#else

static void input_close(ProcRun *p)
{
    if (p->input) close(p->input_fd);
    p->input = 0;
    p->pending_at = p->pending_len = 0;
}

static long input_send(ProcRun *p, const char *data, size_t n)
{
    for (;;) {
        const ssize_t sent = write(p->input_fd, data, n);
        if (sent >= 0) return (long)sent;
        if (errno != EINTR) return errno == EAGAIN ? 0 : -1;
    }
}

static void drain(ProcRun *p)
{
    char buf[4096];
    while (p->fd >= 0) {
        const ssize_t n = read(p->fd, buf, sizeof buf);
        if (n > 0) {
            log_add(p, buf, (size_t)n);
        } else {
            if (n < 0 && errno == EINTR) continue;
            if (n == 0 || errno != EAGAIN) {
                close(p->fd);
                p->fd = -1;
            }
            break;
        }
    }
}

static int start(ProcRun *p, char *const argv[], char *const envp[], const char *cwd, char *why, size_t why_cap, int with_input)
{
    char *log = malloc(PROC_LOG_MAX + 1);
    int pipes[2], in[2] = { -1, -1 };
    if (log == NULL || pipe(pipes) != 0) {
        free(log);
        return refuse(why, why_cap, "could not start it: %s", strerror(errno != 0 ? errno : ENOMEM));
    }
    if (with_input) {
        signal(SIGPIPE, SIG_IGN);   /* a program that closed its input is an error of the write, not the end of this one */
        if (pipe(in) != 0) {
            close(pipes[0]);
            close(pipes[1]);
            free(log);
            return refuse(why, why_cap, "could not start it: %s", strerror(errno));
        }
        fcntl(in[1], F_SETFD, FD_CLOEXEC);   /* ours alone: another program started later must not hold it open */
        fcntl(in[1], F_SETFL, fcntl(in[1], F_GETFL) | O_NONBLOCK);
    }
    const pid_t pid = fork();
    if (pid < 0) {
        if (with_input) close(in[0]), close(in[1]);
        close(pipes[0]);
        close(pipes[1]);
        free(log);
        return refuse(why, why_cap, "could not start it: %s", strerror(errno));
    }
    if (pid == 0) {   /* its own process group (Stop ends all of it), no input, both streams to the pipe */
        setpgid(0, 0);
        signal(SIGPIPE, SIG_DFL);
        const int null = with_input ? in[0] : open("/dev/null", O_RDONLY);
        if (null >= 0) dup2(null, 0);
        if (with_input) close(in[0]), close(in[1]);
        dup2(pipes[1], 1);
        dup2(pipes[1], 2);
        close(pipes[0]);
        close(pipes[1]);
        if (cwd != NULL && chdir(cwd) != 0) _exit(126);
        execve(argv[0], argv, envp);
        _exit(127);
    }
    setpgid(pid, pid);
    close(pipes[1]);
    if (with_input) close(in[0]);
    fcntl(pipes[0], F_SETFL, fcntl(pipes[0], F_GETFL) | O_NONBLOCK);
    free(p->log);
    free(p->pending);
    memset(p, 0, sizeof *p);
    p->running = 1;
    p->input = with_input;
    p->input_fd = in[1];
    p->pid = pid;
    p->fd = pipes[0];
    p->log = log;
    p->log[0] = '\0';
    return 1;
}

int proc_poll(ProcRun *p)
{
    if (!p->running) return 0;
    input_flush(p);
    drain(p);
    int status = 0;
    const pid_t done = waitpid(p->pid, &status, WNOHANG);
    if (done != p->pid) return 1;
    drain(p);
    if (p->fd >= 0) close(p->fd);
    p->fd = -1;
    input_close(p);
    p->running = 0;
    p->finished = 1;
    p->exit_code = WIFEXITED(status) ? WEXITSTATUS(status) : WIFSIGNALED(status) ? 128 + WTERMSIG(status) : 1;
    return 0;
}

void proc_stop(ProcRun *p)
{
    if (!p->running) return;
    p->stopped = 1;
    kill(-p->pid, SIGTERM);
}

void proc_free(ProcRun *p)
{
    if (p->running) {
        kill(-p->pid, SIGKILL);
        int status;
        waitpid(p->pid, &status, 0);
    }
    if (p->log != NULL && p->fd >= 0) close(p->fd);   /* a struct that never ran is all zero: its fd 0 is not ours to close */
    input_close(p);
    free(p->log);
    free(p->pending);
    memset(p, 0, sizeof *p);
    p->fd = -1;
}

#endif

int proc_start(ProcRun *p, char *const argv[], char *const envp[], const char *cwd, char *why, size_t why_cap)
{
    return start(p, argv, envp, cwd, why, why_cap, 0);
}

int proc_start_input(ProcRun *p, char *const argv[], char *const envp[], const char *cwd, char *why, size_t why_cap)
{
    return start(p, argv, envp, cwd, why, why_cap, 1);
}
