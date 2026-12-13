/* The programs Studio runs in the background (editor/proc_run.h), on every system: this program starts itself as the child ("--child WHAT"), so it needs no
 * shell and no other program. */
#include "proc_run.h"
#include "test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <process.h>
#include <windows.h>
static void nap(int ms) { Sleep((DWORD)ms); }
#else
#include <unistd.h>
static void nap(int ms) { usleep((useconds_t)ms * 1000); }
#endif

#ifndef environ   /* MinGW's is a macro of <stdlib.h> */
extern char **environ;
#endif

#define MARKER "proc_run_marker.txt"
#define FOLDER "proc_run_dir"

static const char *self;

static int child(int argc, char **argv)
{
    const char *what = argv[2];
    if (strcmp(what, "say") == 0) {
        printf("on stdout\n");
        fflush(stdout);
        fprintf(stderr, "on stderr\n");
        return 7;
    }
    if (strcmp(what, "args") == 0) {
        for (int i = 3; i < argc; ++i) printf("<%s>\n", argv[i]);
        return 0;
    }
    if (strcmp(what, "env") == 0) {
        const char *v = getenv("PROC_RUN_TEST");
        printf("<%s>\n", v != NULL ? v : "unset");
        return 0;
    }
    if (strcmp(what, "cwd") == 0) {
        FILE *f = fopen("here.txt", "r");
        printf("%s\n", f != NULL ? "found" : "not found");
        if (f != NULL) fclose(f);
        return 0;
    }
    if (strcmp(what, "much") == 0) {
        for (int i = 0; i < 5000; ++i) printf("line %05d of a long output\n", i);
        printf("the last line\n");
        return 0;
    }
    if (strcmp(what, "late") == 0) {   /* a grandchild that would leave a mark */
        nap(2000);
        FILE *f = fopen(MARKER, "w");
        if (f != NULL) fclose(f);
        return 0;
    }
    if (strcmp(what, "family") == 0) {
#ifdef _WIN32
        _spawnl(_P_NOWAIT, self, "child", "--child", "late", (char *)NULL);
#else
        if (fork() == 0) {
            execl(self, self, "--child", "late", (char *)NULL);
            _exit(127);
        }
#endif
        printf("spawned\n");
        fflush(stdout);
        nap(60000);
        return 0;
    }
    return 2;
}

/* polls until the run ends, or for `ms` */
static void wait_end(ProcRun *p, int ms)
{
    for (int t = 0; t < ms && proc_poll(p); t += 20) nap(20);
}

static int run(ProcRun *p, const char *what, const char *const more[], char *const envp[], const char *cwd)
{
    char *argv[16] = { (char *)self, "--child", (char *)what };
    int n = 3;
    for (int i = 0; more != NULL && more[i] != NULL; ++i) argv[n++] = (char *)more[i];
    argv[n] = NULL;
    char why[256] = "";
    const int ok = proc_start(p, argv, envp, cwd, why, sizeof why);
    if (!ok) fprintf(stderr, "proc_start %s: %s\n", what, why);
    return ok;
}

static int logged(const ProcRun *p, const char *text)
{
    return p->log != NULL && strstr(p->log, text) != NULL;
}

int main(int argc, char **argv)
{
    self = argv[0];
    if (argc > 2 && strcmp(argv[1], "--child") == 0) return child(argc, argv);

    ProcRun p = { 0 };

    /* both streams are kept and the exit code is told */
    CHECK(run(&p, "say", NULL, environ, NULL));
    wait_end(&p, 10000);
    CHECK_EQ_INT(p.finished, 1);
    CHECK_EQ_INT(p.running, 0);
    CHECK_EQ_INT(p.exit_code, 7);
    CHECK(logged(&p, "on stdout"));
    CHECK(logged(&p, "on stderr"));
    proc_free(&p);

    /* every argument arrives as it was, whatever it holds */
    static const char *const ARGS[] = { "a b", "say \"this\"", "back\\slash", "ends in\\", "", "both\\\"here", NULL };
    CHECK(run(&p, "args", ARGS, environ, NULL));
    wait_end(&p, 10000);
    CHECK(logged(&p, "<a b>"));
    CHECK(logged(&p, "<say \"this\">"));
    CHECK(logged(&p, "<back\\slash>"));
    CHECK(logged(&p, "<ends in\\>"));
    CHECK(logged(&p, "<>"));
    CHECK(logged(&p, "<both\\\"here>"));
    proc_free(&p);

    /* the environment given is the child's */
    int count = 0;
    while (environ[count] != NULL) ++count;
    char **envp = malloc((size_t)(count + 2) * sizeof *envp);
    CHECK(envp != NULL);
    if (envp == NULL) return TEST_REPORT();
    memcpy(envp, environ, (size_t)count * sizeof *envp);
    envp[count] = "PROC_RUN_TEST=given to the child";
    envp[count + 1] = NULL;
    CHECK(run(&p, "env", NULL, envp, NULL));
    wait_end(&p, 10000);
    CHECK(logged(&p, "<given to the child>"));
    proc_free(&p);
    free(envp);

    /* it runs in the folder asked for */
    mkdir(FOLDER, 0777);
    FILE *f = fopen(FOLDER "/here.txt", "w");
    CHECK(f != NULL);
    if (f != NULL) fclose(f);
    CHECK(run(&p, "cwd", NULL, environ, FOLDER));
    wait_end(&p, 10000);
    CHECK(logged(&p, "found"));
    CHECK(!logged(&p, "not found"));
    proc_free(&p);

    /* a long output keeps its end */
    CHECK(run(&p, "much", NULL, environ, NULL));
    wait_end(&p, 20000);
    CHECK_EQ_INT(p.finished, 1);
    CHECK_EQ_INT(p.log_cut, 1);
    CHECK(p.log_len <= PROC_LOG_MAX);
    CHECK(logged(&p, "the last line"));
    proc_free(&p);

    /* Stop ends it, and what it started */
    remove(MARKER);
    CHECK(run(&p, "family", NULL, environ, NULL));
    for (int t = 0; t < 10000 && !logged(&p, "spawned") && proc_poll(&p); t += 20) nap(20);
    CHECK(logged(&p, "spawned"));
    proc_stop(&p);
    wait_end(&p, 5000);
    CHECK_EQ_INT(p.finished, 1);
    CHECK_EQ_INT(p.stopped, 1);
    CHECK(p.exit_code != 0);
    nap(3500);
    f = fopen(MARKER, "r");
    CHECK(f == NULL);
    if (f != NULL) fclose(f);
    proc_free(&p);

    return TEST_REPORT();
}
