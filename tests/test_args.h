#ifndef TNFS_TEST_ARGS_H
#define TNFS_TEST_ARGS_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* A long file list in a file: when the only argument is "@list", the arguments become the lines of that file (a CRLF is dropped, empty lines skipped). A Windows command
 * line holds 32 767 characters and the CD's file lists are thousands of paths, so four of the CD tests could not start there (the Windows pilot). Returns 1 when argv was
 * replaced (its memory is kept until the next call or the end), 0 when there was nothing to expand, -1 when the list could not be read. */
static inline int test_args_expand(int *argc, char ***argv)
{
    /* the text and the list stay reachable from here until the next call or the end: LeakSanitizer (the night's Linux shards) reports unreachable memory only */
    static char *kept_text;
    static char **kept_list;
    if (*argc != 2 || (*argv)[1][0] != '@') return 0;
    FILE *f = fopen((*argv)[1] + 1, "rb");
    if (f == NULL) return -1;
    size_t cap = 0, len = 0;
    char *text = NULL;
    char block[4096];
    size_t got;
    while ((got = fread(block, 1, sizeof block, f)) > 0) {
        if (len + got + 1 > cap) {
            cap = (len + got + 1) * 2;
            char *grown = realloc(text, cap);
            if (grown == NULL) { free(text); fclose(f); return -1; }
            text = grown;
        }
        memcpy(text + len, block, got);
        len += got;
    }
    fclose(f);
    if (text == NULL) text = calloc(1, 1);
    else text[len] = '\0';
    if (text == NULL) return -1;
    size_t lines = 1;
    for (size_t i = 0; i < len; i++) if (text[i] == '\n') lines++;
    char **list = calloc(lines + 2, sizeof *list);
    if (list == NULL) { free(text); return -1; }
    int n = 0;
    list[n++] = (*argv)[0];
    for (char *line = strtok(text, "\n"); line != NULL; line = strtok(NULL, "\n")) {
        size_t l = strlen(line);
        if (l > 0 && line[l - 1] == '\r') line[--l] = '\0';
        if (l > 0) list[n++] = line;
    }
    list[n] = NULL;
    free(kept_text);
    free(kept_list);
    kept_text = text;
    kept_list = list;
    *argc = n;
    *argv = list;
    return 1;
}

#endif
