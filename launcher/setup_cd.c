/* SPDX-License-Identifier: GPL-3.0-or-later */
/* See setup_cd.h. */
#include "setup_cd.h"

#include <string.h>

#include <SDL3/SDL_timer.h>

#include "cd_install.h"

/* one line on `out`, at once (a launcher reads the pipe as it comes); a line end inside `text` would be two lines */
static void say(FILE *out, const char *kind, const char *text)
{
    char line[1500];
    snprintf(line, sizeof line, "%s", text);
    for (char *p = line; *p != '\0'; p++)
        if (*p == '\n' || *p == '\r') *p = ' ';
    fprintf(out, "%s%s\n", kind, line);
    fflush(out);
}

static void progress(FILE *out, double fraction, const char *text)
{
    char line[1500];
    snprintf(line, sizeof line, "%.2f %s", fraction, text);
    say(out, "progress ", line);
}

/* why a CD that was checked is not the PC Special Edition's, as the Manager says it */
static void why_wrong(const CdInstallSnapshot *s, char *out, size_t cap)
{
    if (s->state == CD_INSTALL_UNREADABLE) snprintf(out, cap, "That image cannot be read: %s", s->error);
    else if (s->check.first_different) snprintf(out, cap, "NFS_WIN.EXE is not the PC Special Edition's.");
    else if (!s->check.found) snprintf(out, cap, "The game's files are not there.");
    else snprintf(out, cap, "%d files are missing and %d are different. Choose the whole CD, or an .iso of it.", s->check.missing, s->check.different);
}

int setup_cd_run(const char *source, const char *dest, const DataFile *files, int count, FILE *out)
{
    progress(out, 0, "Checking the CD");
    CdInstall *const job = cd_install_start(source, dest, files, count);
    if (job == NULL) {
        say(out, "", "The copy could not be started.");
        return SETUP_CD_FAILED;
    }
    int code = SETUP_CD_FAILED, last_percent = -1;
    for (;;) {
        CdInstallSnapshot s;
        cd_install_snapshot(job, &s);
        if (s.state == CD_INSTALL_UNREADABLE || s.state == CD_INSTALL_UNEXPECTED) {   /* nothing is asked here, so nothing is used anyway */
            char why[400];
            why_wrong(&s, why, sizeof why);
            say(out, "wrong-input game ", why);
            code = SETUP_CD_WRONG_INPUT;
            break;
        }
        if (s.state == CD_INSTALL_DONE) {
            progress(out, 1, "The CD is copied");
            code = SETUP_CD_OK;
            break;
        }
        if (s.state == CD_INSTALL_FAILED || s.state == CD_INSTALL_CANCELLED) {
            say(out, "", s.error[0] != '\0' ? s.error : "The copy stopped.");
            break;
        }
        if (s.state == CD_INSTALL_COPYING && s.total > 0) {   /* the check is the first tenth of the bar, the copy the rest */
            const int percent = (int)(s.done * 100 / s.total);
            if (percent != last_percent) {
                last_percent = percent;
                progress(out, 0.1 + 0.9 * (double)s.done / (double)s.total, s.file[0] != '\0' ? s.file : "Copying the CD");
            }
        }
        SDL_Delay(50);
    }
    cd_install_free(job);
    return code;
}
