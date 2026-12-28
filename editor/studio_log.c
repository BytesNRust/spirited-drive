#include "studio_log.h"

#include "game/sys/port_log.h"

#include <stdio.h>
#include <time.h>

static int open_;

static void line(const char *text)
{
    if (!open_) return;
    char at[16] = "";
    const time_t now = time(NULL);
    const struct tm *const local = localtime(&now);
    if (local != NULL) strftime(at, sizeof at, "%H:%M:%S", local);
    port_log("%s %s\n", at, text);
}

int studio_log_open(const char *settings_dir, const char *version, const char *commit, const char *system)
{
    open_ = port_log_open_named(settings_dir, STUDIO_LOG_FILE);
    if (!open_) return 0;
    char when[32] = "unknown";
    const time_t now = time(NULL);
    const struct tm *const local = localtime(&now);
    if (local != NULL) strftime(when, sizeof when, "%Y-%m-%d %H:%M:%S", local);
    port_log("Spirited Drive Studio %s\n", version);
    port_log("started: %s (local time)\n", when);   /* the line the run kept beside takes its name from */
    if (commit[0] != '\0') port_log("commit: %s\n", commit);
    if (system[0] != '\0') port_log("system: %s\n", system);
    return 1;
}

void studio_log_place(const char *name, const char *path, int found)
{
    char text[2200];
    if (path == NULL || path[0] == '\0') snprintf(text, sizeof text, "%s: none", name);
    else snprintf(text, sizeof text, "%s: %s (%s)", name, path, found ? "found" : "not found");
    line(text);
}

void studio_log_action(const char *name, const char *path)
{
    char text[2200];
    snprintf(text, sizeof text, "action: %s%s%s", name, path != NULL && path[0] != '\0' ? " " : "", path != NULL ? path : "");
    line(text);
}

int studio_log_result(const char *name, int ok, const char *said)
{
    char text[2200];
    snprintf(text, sizeof text, "result: %s: %s%s%s", name, ok ? "done" : "refused", said != NULL && said[0] != '\0' ? ": " : "", said != NULL ? said : "");
    line(text);
    return ok;
}

void studio_log_message(const char *text_)
{
    char text[2200];
    snprintf(text, sizeof text, "message: %s", text_);
    line(text);
}
