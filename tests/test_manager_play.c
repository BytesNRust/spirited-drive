/* SPDX-License-Identifier: GPL-3.0-or-later */
/* M5 PR3 (launcher/play.h): the choice the Manager keeps, the editions it lists, the game's arguments and the game run as a process. The program
 * stands in for the game too: started with --user, it writes its arguments to $TNFS_STUB_OUT and ends with status 7. No window, any system. */
#include "play.h"
#include "test.h"

#include <SDL3/SDL_main.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char base[400];

static const char *in_base(const char *name)
{
    static char path[600];
    snprintf(path, sizeof path, "%s/%s", base, name);
    return path;
}

static void write_file(const char *name, const char *text) { CHECK(SDL_SaveFile(in_base(name), text, strlen(text))); }

static void test_choice(void)
{
    char player[600];
    snprintf(player, sizeof player, "%s", in_base("not there yet"));
    PlayChoice c;
    play_choice_load(player, &c);
    CHECK_EQ_INT(c.mode, PLAY_RESTORED);   /* a fresh install */
    CHECK(strcmp(c.edition, "") == 0);
    c.mode = PLAY_RESTOMOD;   /* the edition is Restomod's: restomod.cfg's edition= */
    snprintf(c.edition, sizeof c.edition, "alpha");
    snprintf(c.game, sizeof c.game, "/games/a b=c/tnfs");
    CHECK(play_choice_save(player, &c));
    PlayChoice read;
    play_choice_load(player, &read);
    CHECK_EQ_INT(read.mode, PLAY_RESTOMOD);   /* through port.cfg's profile= */
    char *cfg = SDL_LoadFile(in_base("not there yet/port.cfg"), NULL);
    CHECK(cfg != NULL && strcmp(cfg, "profile=restomod\n") == 0);
    SDL_free(cfg);
    CHECK(strcmp(read.edition, "alpha") == 0);
    CHECK(strcmp(read.game, "/games/a b=c/tnfs") == 0);
    CHECK(SDL_RemovePath(in_base("not there yet/port.cfg")));   /* the game has no mode of its own yet */
    CHECK(SDL_RemovePath(in_base("not there yet/restomod.cfg")));   /* nor an edition */
    write_file("not there yet/manager.ini", "mode=stock\nedition=../x\n");   /* an old Manager's mode= is not read */
    play_choice_load(player, &read);
    CHECK_EQ_INT(read.mode, PLAY_RESTORED);
    write_file("not there yet/port.cfg", "profile=restomod\npsx_dir=\n");   /* a player of the game: the mode it was left in */
    play_choice_load(player, &read);
    CHECK_EQ_INT(read.mode, PLAY_RESTOMOD);
    CHECK(strcmp(read.edition, "") == 0);
}

/* no player folder (the data folder was not found): nothing is read or written, not even at the root, where "" + "/manager.ini" would be */
static void test_no_player_folder(void)
{
    PlayChoice c = { 0 };
    PlayEdition list[4];
    SDL_ClearError();
    play_choice_load("", &c);
    CHECK_EQ_INT(c.mode, PLAY_RESTORED);
    CHECK(c.game[0] == '\0' && c.edition[0] == '\0');
    CHECK(SDL_GetError()[0] == '\0');   /* no file was tried */
    CHECK(!play_choice_save("", &c));
    CHECK(SDL_GetError()[0] == '\0');
    CHECK_EQ_INT(play_editions("", list, 4), 0);
    CHECK(SDL_GetError()[0] == '\0');
}

static void test_editions(void)
{
    static PlayEdition list[4];
    CHECK_EQ_INT(play_editions(base, list, 4), 0);   /* no editions/ folder */
    CHECK(SDL_CreateDirectory(in_base("editions")));
    write_file("editions/zeta.ini", "name=Zeta\ncars=a\ntracks=b\n");
    write_file("editions/alpha.ini", "name=Alpha\ncars=a\ntracks=b\n");
    write_file("editions/broken.ini", "cars=a\n");
    write_file("editions/original.ini", "name=Mine\n");   /* kept for the game's own */
    write_file("editions/notes.txt", "name=Notes\n");
    CHECK_EQ_INT(play_editions(base, list, 4), 2);
    CHECK(strcmp(list[0].id, "alpha") == 0 && strcmp(list[0].name, "Alpha") == 0);
    CHECK(strcmp(list[1].id, "zeta") == 0 && strcmp(list[1].name, "Zeta") == 0);
    CHECK_EQ_INT(play_editions(base, list, 1), 1);
}

static void check_args(const PlayChoice *c, const char *user, int managed, const char *expected)
{
    const char *args[PLAY_ARGS_MAX];
    play_args("game", user, managed, NULL, c, args);
    char line[300] = "";
    for (int i = 0; i < PLAY_ARGS_MAX && args[i] != NULL; i++) {
        const size_t at = strlen(line);
        snprintf(line + at, sizeof line - at, "%s%s", i != 0 ? "|" : "", args[i]);
    }
    test_checks++;
    if (strcmp(line, expected) != 0) {
        test_failures++;
        fprintf(stderr, "args: '%s', expected '%s'\n", line, expected);
    }
}

static void test_args(void)
{
    PlayChoice c = { PLAY_STOCK, "alpha", "" };
    check_args(&c, NULL, 0, "game");
    c.mode = PLAY_RESTORED;
    check_args(&c, "p q", 0, "game|--user|p q");
    c.mode = PLAY_RESTOMOD;
    check_args(&c, NULL, 0, "game");
    c.edition[0] = '\0';   /* the standard edition is asked for by name: the game would else use the last one picked in it */
    check_args(&c, NULL, 0, "game");
    check_args(&c, "u", 1, "game|--user|u|--managed-updates");   /* what the game was started with goes back to it */
}

static void test_run(const char *self)
{
    char out[600];
    snprintf(out, sizeof out, "%s", in_base("stub out"));
    CHECK(SDL_SetEnvironmentVariable(SDL_GetEnvironment(), "TNFS_STUB_OUT", out, true));
    const PlayChoice c = { PLAY_RESTOMOD, "alpha", "" };
    const char *args[PLAY_ARGS_MAX];
    play_args(self, "a folder", 0, NULL, &c, args);
    PlayRun run = { 0 };
    char why[200] = "";
    CHECK(play_start(&run, args, why, sizeof why));
    for (int i = 0; i < 1000 && play_poll(&run); i++) SDL_Delay(10);
    CHECK(!play_poll(&run));
    CHECK_EQ_INT(run.exit_code, 7);
    char *got = SDL_LoadFile(out, NULL);
    CHECK(got != NULL && strcmp(got, "--user\na folder\n") == 0);
    SDL_free(got);
    const char *none[PLAY_ARGS_MAX] = { in_base("no such program"), NULL };
    CHECK(!play_start(&run, none, why, sizeof why));
    CHECK(why[0] != '\0');
    CHECK(!play_poll(&run));
    play_free(&run);
}

/* leaving the Manager while the game runs: under --managed-updates it waits for the game, else it lets the game go on */
static void test_leave(const char *self)
{
    char out[600];
    snprintf(out, sizeof out, "%s", in_base("late stub out"));
    CHECK(SDL_SetEnvironmentVariable(SDL_GetEnvironment(), "TNFS_STUB_OUT", out, true));
    CHECK(SDL_SetEnvironmentVariable(SDL_GetEnvironment(), "TNFS_STUB_MS", "1000", true));
    const PlayChoice c = { PLAY_STOCK, "", "" };
    const char *args[PLAY_ARGS_MAX];
    play_args(self, "a folder", 0, NULL, &c, args);   /* --user first: it is what the stand-in game is known by (no --mode any more: a start with none would run this test again) */
    char why[200] = "";
    CHECK(SDL_UnsetEnvironmentVariable(SDL_GetEnvironment(), "APPIMAGE"));
    for (int managed = 1; managed >= 0; managed--) {
        SDL_RemovePath(out);
        PlayRun run = { 0 };
        CHECK(play_start(&run, args, why, sizeof why));
        play_leave(&run, managed);
        CHECK(run.process == NULL);
        CHECK_EQ_INT(SDL_GetPathInfo(out, NULL), managed);
    }
    for (int i = 0; i < 500 && !SDL_GetPathInfo(out, NULL); i++) SDL_Delay(10);   /* the game let go ends before the folder goes */
    SDL_Delay(100);
    SDL_RemovePath(out);
}

int main(int argc, char **argv)
{
    if (argc > 1 && strcmp(argv[1], "--user") == 0) {   /* the stand-in game */
        const char *const late = SDL_getenv("TNFS_STUB_MS");
        if (late != NULL) SDL_Delay((Uint32)atoi(late));
        const char *const out = SDL_getenv("TNFS_STUB_OUT");
        FILE *f = out != NULL ? fopen(out, "wb") : NULL;
        if (f == NULL) return 1;
        for (int i = 1; i < argc; i++) fprintf(f, "%s\n", argv[i]);
        fclose(f);
        return 7;
    }
    const char *const tmp = SDL_getenv("TMPDIR") != NULL ? SDL_getenv("TMPDIR") : SDL_getenv("TEMP") != NULL ? SDL_getenv("TEMP") : "/tmp";
    snprintf(base, sizeof base, "%s/tnfs_manager_play_%llu", tmp, (unsigned long long)SDL_GetTicksNS() ^ (unsigned long long)SDL_GetPerformanceCounter());
    CHECK(SDL_CreateDirectory(base));
    test_choice();
    test_no_player_folder();
    test_editions();
    test_args();
    test_run(argv[0]);
    test_leave(argv[0]);
    static const char *const MADE[] = { "not there yet/manager.ini", "not there yet/port.cfg", "not there yet/restomod.cfg", "not there yet", "editions/zeta.ini", "editions/alpha.ini", "editions/broken.ini",
                                        "editions/original.ini", "editions/notes.txt", "editions", "stub out" };
    for (size_t i = 0; i < sizeof MADE / sizeof MADE[0]; i++) SDL_RemovePath(in_base(MADE[i]));
    SDL_RemovePath(base);
    return TEST_REPORT();
}
