/* test_editor_session.c: the car side of the app (export, masks, undo, installed mods). Part of that file: included there, after its helpers, so one run counts every check. */

/* a synthetic mask: a PNG header and filler; Export original car copies files, it never decodes them */
static void put_mask(const char *name, uint32_t w, uint32_t h)
{
    uint8_t png[40] = { 0x89, 'P', 'N', 'G', 0x0d, 0x0a, 0x1a, 0x0a, 0, 0, 0, 13, 'I', 'H', 'D', 'R' };
    png[19] = (uint8_t)w, png[23] = (uint8_t)h, png[24] = 8;
    char p[700];
    path_in(p, sizeof p, name);
    FILE *f = fopen(p, "wb");
    if (f != NULL) fwrite(png, 1, sizeof png, f), fclose(f);
}

static int remove_entry(const char *path, const struct stat *st, int flag, struct FTW *ftw)
{
    (void)st, (void)flag, (void)ftw;
    return remove(path);
}

/* Export original car through the app (dep100): the car is made a KIT in the current layout, the shape the migration of the originals makes, and opened. A refusal leaves the open
 * project as it was and nothing behind. The fixture game's car files are not real CFMs, so what needs a real one (the kit made, opened, its Build and Install refused with
 * words, the photo, the second export refused) runs on the repository's original/ and data/ when they are given (`real_cd`, `real_data`), as the tests that need the game do */
static void check_export(const char *real_cd, const char *real_data)
{
    char dirs[][40] = { "ex", "ex/cd", "ex/cd/SIMDATA", "ex/cd/SIMDATA/CARFAMS", "ex/cd/SIMDATA/CARSPECS", "ex/data", "ex/data/car_masks", "ex/data/car_masks/Wagon",
                        "ex/data/car_masks/P911", "ex/out" };
    for (size_t i = 0; i < sizeof dirs / sizeof dirs[0]; ++i) dir_in(dirs[i]);
    put("ex/cd/SIMDATA/CARFAMS/WAGON.CFM", "cfm");
    put("ex/cd/SIMDATA/CARFAMS/P911.CFM", "cfm");
    put("ex/cd/SIMDATA/CARFAMS/PROBE.CFM", "cfm");
    put("ex/cd/SIMDATA/CARFAMS/P911.PDN", "pdn");
    uint8_t pbs[PBS_SIZE] = { 0 };
    char pbs_path[700];
    path_in(pbs_path, sizeof pbs_path, "ex/cd/SIMDATA/CARSPECS/P911.PBS");
    FILE *f = fopen(pbs_path, "wb");
    if (f != NULL) fwrite(pbs, 1, sizeof pbs, f), fclose(f);
    put_mask("ex/data/car_masks/Wagon/side_mask.png", 100, 50);
    put_mask("ex/data/car_masks/P911/side_mask.png", 64, 32);
    char out[700], cd[700], data[700];
    path_in(out, sizeof out, "ex/out");
    path_in(cd, sizeof cd, "ex/cd");
    path_in(data, sizeof data, "ex/data");

    App *a = calloc(1, sizeof *a);
    CHECK(a != NULL);
    if (a == NULL) return;
    app_begin(a, "./tnfs", "", NULL);
    CHECK_EQ_INT(a->export_pick, -1);
    ExportSource src;
    snprintf(src.cd, sizeof src.cd, "%s", cd);
    snprintf(src.data, sizeof src.data, "%s", data);
    app_set_export_source(a, &src);
    CHECK(!app_export_car(a, out));                                   /* nothing chosen */
    CHECK(strstr(a->open_error, "no car") != NULL);
    a->open_error[0] = '\0';
    for (int i = 0; car_export_car(i) != NULL; ++i) {
        if (strcmp(car_export_car(i)->folder, "probe") == 0) a->export_pick = i;
    }
    CHECK(!app_export_car(a, out));                                   /* probe has no masks: exported bare, so it gets as far as its car file, which is not a CFM here */
    CHECK(strstr(a->open_error, "Could not export Probe") != NULL && strstr(a->open_error, "not a car model") != NULL);
    CHECK(strstr(a->open_error, "no masks") == NULL);
    CHECK_EQ_INT(a->kind, APP_KIND_NONE);
    a->open_error[0] = '\0';
    for (int i = 0; car_export_car(i) != NULL; ++i) {
        if (strcmp(car_export_car(i)->folder, "Wagon") == 0) a->export_pick = i;
    }
    CHECK(!app_export_car(a, out));                                   /* a car file that is not a CFM: refused with the reason, nothing opened, nothing left */
    CHECK(strstr(a->open_error, "Could not export Wagon") != NULL);
    CHECK_EQ_INT(a->kind, APP_KIND_NONE);
    {
        char left[700];
        snprintf(left, sizeof left, "ls %s | grep -q .", out);
        CHECK(system(left) != 0);   /* out/ is empty: no wagon, wagon.exporting, wagon.project or wagon.piece */
    }
    app_free(a);
    free(a);
    if (real_cd != NULL && real_data != NULL) {
        char real_out[700];
        dir_in("exr");
        dir_in("exr/out");
        path_in(real_out, sizeof real_out, "exr/out");
        a = calloc(1, sizeof *a);
        CHECK(a != NULL);
        if (a == NULL) return;
        app_begin(a, "./tnfs", "", NULL);
        snprintf(src.cd, sizeof src.cd, "%s", real_cd);
        snprintf(src.data, sizeof src.data, "%s", real_data);
        app_set_export_source(a, &src);
        for (int i = 0; car_export_car(i) != NULL; ++i) {
            if (strcmp(car_export_car(i)->folder, "Wagon") == 0) a->export_pick = i;
        }
            CHECK(app_export_car(a, real_out));                           /* a traffic car: a kit, opened (it is no longer a masks project) */
        CHECK_EQ_INT(a->kind, APP_KIND_CAR);
        CHECK(!a->car.masks_only && !a->car.legacy && strcmp(a->car.info.stem, "WAGON") == 0 && a->car.mask_count > 0);
        CHECK(app_car_is_kit(a) && car_piece_stem_is_original(a->car.info.stem));
        CHECK(strstr(a->status, "do not share") != NULL);
        CHECK(a->recent.count == 1 && a->recent.kind[0] == RECENT_CAR);
        CHECK(strcmp(a->export_src.data, real_data) == 0 && a->export_pick >= 0);   /* where the game's files are stays with the window */
        CHECK(!app_modified(a));
        CHECK(car_race_original_of(&a->car) == car_export_car(a->export_pick));      /* the kit's stem finds its original, of any kind */
        CHECK(strcmp(car_race_track(a->race_track)->stem, "CL1") == 0);   /* a traffic car starts on a stage: the circuits have no traffic */
        /* until then the views have no car file to read: they say the car is being built, never that a file cannot be opened */
        CHECK(app_car_building(a) && app_car_wait(a) != NULL && strstr(app_car_wait(a), "Building") != NULL);
        for (int i = 0; i < 4000 && app_car_building(a); ++i) {          /* the car file for the Preview: made as it opens, with no package */
            app_car_build_poll(a);
            usleep(2000);
        }
        CHECK(!app_car_building(a));
        CHECK(app_car_wait(a) == NULL && a->car.built);
        {
            char car_file[900], zip[900];
            snprintf(car_file, sizeof car_file, "%s/wagon/build/piece/SIMDATA/CARFAMS/WAGON.CFM", real_out);
            snprintf(zip, sizeof zip, "%s/wagon/build", real_out);
            CHECK(access(car_file, R_OK) == 0);
            CHECK(a->car.built || access(car_file, R_OK) == 0);
            char cmd[1000];
            snprintf(cmd, sizeof cmd, "ls %s/*.zip >/dev/null 2>&1", zip);
            CHECK(system(cmd) != 0);                                  /* no package */
        }
        CHECK(!app_build(a) && strstr(a->status, "original car") != NULL && !app_car_building(a));   /* Build and Install are refused for it, with words */
        snprintf(a->game, sizeof a->game, "%s", "/bin/sh");
        CHECK(!app_install(a) && strstr(a->status, "original car") != NULL);
        snprintf(a->game, sizeof a->game, "%s", "/nonexistent/tnfs");
        CHECK(!app_race_busy(a) && !app_race(a, 1) && strstr(a->status, "game's program") != NULL);   /* no game where Studio looked */
        {   /* In-game photo through the app, against a fake game: the kit's masks are staged for it */
            char fake[700];
            path_in(fake, sizeof fake, "ex/fake-tnfs");
            put("ex/fake-tnfs", "#!/bin/sh\nuser=; shot=\nwhile [ $# -gt 0 ]; do case \"$1\" in --user) user=$2; shift;; --screenshot) shot=$2; shift;; esac; shift; done\nmkdir -p \"$user/logs\"\n"
                                "printf 'race car: slot 0 is TSupra\\nrace car: slot 3 is Wagon\\n' > \"$user/logs/spirited-drive.log\"\n"
                                "printf 'P6\\n640 480\\n255\\n' > \"$shot\"; if [ -n \"$TNFS_CAR_MASKS\" ]; then head -c 921600 /dev/zero | tr '\\0' 'x' >> \"$shot\"; else head -c 921600 /dev/zero >> \"$shot\"; fi\n");
            chmod(fake, 0755);
            snprintf(a->game, sizeof a->game, "%s", fake);
            a->race_night = 1;
            const int started = app_race(a, 1);
            if (!started) fprintf(stderr, "app_race: %s\n", a->status);
            CHECK(started && app_race_busy(a));
            app_ask(a, APP_ACT_NEW, "");                              /* nothing else is opened while the game runs */
            CHECK_EQ_INT(a->go, APP_ACT_NONE);
            CHECK(strstr(a->status, "race is running") != NULL || strstr(a->status, "photo") != NULL);
            for (int i = 0; i < 2000 && app_race_poll(a); ++i) usleep(5000);
            CHECK(!app_race_busy(a) && a->race.ok && a->race.photo != NULL && strstr(a->status, "slot 3") != NULL);
            /* A/B against the base: the project's photo, then the original's at the same place and time, one window to flip between them */
            CHECK(app_ab_start(a) && app_race_busy(a));
            for (int i = 0; i < 4000 && (app_race_poll(a) || app_ab_busy(a)); ++i) usleep(5000);
            CHECK(a->ab.open && a->ab.project == 1 && a->ab.photo[0].rgba != NULL && a->ab.photo[1].rgba != NULL);
            CHECK(a->ab.photo[0].rgba[0] == 0 && a->ab.photo[1].rgba[0] == 'x');   /* [0] the original (no masks), [1] the project */
            app_ab_flip(a);
            CHECK(a->ab.project == 0);
            app_ab_flip(a);
            CHECK(a->ab.project == 1);
            app_ab_close(a);
            CHECK(!a->ab.open && a->ab.photo[0].rgba == NULL && a->ab.photo[1].rgba == NULL);
            CHECK(app_ab_start(a));
            app_race_stop(a);                                          /* Stop leaves no half pair */
            for (int i = 0; i < 4000 && (app_race_poll(a) || app_ab_busy(a)); ++i) usleep(5000);
            CHECK(!a->ab.open && !app_ab_busy(a) && a->ab.photo[1].rgba == NULL);
            a->race_track = car_race_track_find("TR5");
            CHECK(!app_race(a, 1) && strstr(a->status, "no traffic") != NULL);   /* a circuit has none */
            CHECK(!app_race_busy(a));
        }
        char kit_dir[700];
        snprintf(kit_dir, sizeof kit_dir, "%s/wagon", real_out);
        CHECK(car_project_present(kit_dir));
        a->open_error[0] = '\0';
        CHECK(!app_export_car(a, real_out));                          /* the same car into the same parent again: refused, the kit stays open */
        CHECK(strstr(a->open_error, "already there") != NULL);
        CHECK(a->kind == APP_KIND_CAR && !a->car.masks_only);
        app_free(a);   /* app_open_any begins the App anew (the command line gives it a fresh one): what this one holds is let go first */
        CHECK(app_open_any(a, kit_dir, "./tnfs", "", NULL) && a->kind == APP_KIND_CAR && app_car_is_kit(a));   /* the command line opens it as a car */
        for (int i = 0; car_export_car(i) != NULL; ++i) {
            if (strcmp(car_export_car(i)->folder, "P911") == 0) a->export_pick = i;
        }
        app_set_export_source(a, &src);
        CHECK(app_export_car(a, real_out));                           /* a car you drive: a kit with its specs */
        CHECK(!a->car.masks_only && strcmp(a->car.info.stem, "P911") == 0 && a->car.mask_count > 0);
        CHECK(car_race_original_of(&a->car) == car_export_car(a->export_pick));
        CHECK(!app_modified(a));
        app_free(a);
        free(a);
    }
    char scratch[700];
    path_in(scratch, sizeof scratch, "ex");
    nftw(scratch, remove_entry, 16, FTW_DEPTH | FTW_PHYS);   /* what this check made, and only it */
    path_in(scratch, sizeof scratch, "exr");
    nftw(scratch, remove_entry, 16, FTW_DEPTH | FTW_PHYS);
}

/* app_free of an app that never ran a race must not close descriptor 0 (an all-zero runner holds fd 0) */
/* «Show texture file»: a mask opened in a kit knows its texture's bank PNG (the Mask panel's button shows it); outside a kit, or once closed, it has none */
static void check_mask_texture_file(void)
{
    char kit[600], p[900];
    snprintf(kit, sizeof kit, "%s/tex_file_XXXXXX", getenv("TMPDIR") != NULL ? getenv("TMPDIR") : "/tmp");
    if (mkdtemp(kit) == NULL) { CHECK(0); return; }
    const char *dirs[] = { "art-generated", "art-generated/model", "art-generated/model/near", "art-generated/model/near/bank", "art-generated/car_masks" };
    for (size_t i = 0; i < sizeof dirs / sizeof dirs[0]; i++) snprintf(p, sizeof p, "%s/%s", kit, dirs[i]), mkdir(p, 0777);
    snprintf(p, sizeof p, "%s/art-generated/model/near/bank/entries.tsv", kit);
    FILE *f = fopen(p, "wb");
    if (f != NULL) fputs("# index\tname_hex\tlabel\ttype\tblock_size\twidth\theight\tmisc0\tmisc1\tmisc2\tmisc3\tfile\ttail_hex\tpos\n"
                         "1\t66726e74\tfrnt\t123\t0\t8\t6\t0\t0\t0\t0\t0001_frnt.png\t\t1\n", f), fclose(f);
    snprintf(p, sizeof p, "%s/art-generated/model/near/bank/0001_frnt.png", kit);
    f = fopen(p, "wb");
    if (f != NULL) fputs("x", f), fclose(f);
    uint8_t grey[8 * 6], *png = NULL;
    size_t len = 0;
    memset(grey, 255, sizeof grey);
    snprintf(p, sizeof p, "%s/art-generated/car_masks/frnt_mask.png", kit);
    f = png_write_grey(grey, 8, 6, &png, &len) == PNG_OK ? fopen(p, "wb") : NULL;
    if (f != NULL) fwrite(png, 1, len, f), fclose(f);
    free(png);

    App *a = calloc(1, sizeof *a);
    CHECK(a != NULL);
    if (a == NULL) return;
    app_begin(a, "./tnfs", "", NULL);
    a->kind = APP_KIND_CAR;
    snprintf(a->car.root, sizeof a->car.root, "%s", kit);
    snprintf(a->car.piece, sizeof a->car.piece, "%s", kit);
    snprintf(a->car.folder, sizeof a->car.folder, "KC");
    MaskUi *m = &a->mask;
    m->tex_count = 1;
    m->tex[0] = (MaskTexInfo){ 0, "frnt", "frnt_mask.png", 8, 6 };
    m->has_mask[0] = 1;
    char want[900];
    snprintf(want, sizeof want, "%s/art-generated/model/near/bank/0001_frnt.png", kit);
    CHECK(app_mask_open(a, 0));
    CHECK(strcmp(m->tex_file, want) == 0);
    app_mask_close(a);
    CHECK(m->tex_file[0] == '\0');
    m->tex_count = 1;   /* the far texture of the same name: the kit has no far bank, so no file */
    m->tex[0] = (MaskTexInfo){ 1, "frnt", "frnt_mask.png", 8, 6 };
    m->has_mask[0] = 1;
    CHECK(app_mask_open(a, 0));
    CHECK(m->tex_file[0] == '\0');
    app_free(a);
    free(a);
    snprintf(p, sizeof p, "rm -rf '%s'", kit);
    if (system(p) != 0) fprintf(stderr, "could not remove %s\n", kit);
}

/* the mask editor in the app: a car with no readable car file has no textures to edit, and what is refused says why; Undo is the card's while no mask is open */
static void check_mask_app(void)
{
    App *a = calloc(1, sizeof *a);
    CHECK(a != NULL);
    if (a == NULL) return;
    app_begin(a, "./tnfs", "", NULL);
    a->kind = APP_KIND_CAR;
    app_mask_scan(a);
    CHECK_EQ_INT(a->mask.tex_count, 0);
    CHECK_EQ_INT(a->mask.sel, -1);
    CHECK(a->mask.show == 1 && a->mask.opacity > 0);
    CHECK(!app_mask_open(a, 0));
    CHECK(!app_mask_open_by_name(a, "side"));
    CHECK(strstr(a->mask.error, "no texture side") != NULL);
    a->mask.focus = 1;
    CHECK(!app_can_undo(a) && !app_can_redo(a));
    CHECK(!app_undo(a));
    CHECK(!app_modified(a));
    app_free(a);
    free(a);
}

/* a track's undo and redo through the app (2026-11-20), and the window's title with its unsaved mark: set by an edit, cleared by Save,
 * back after an undo past the save; an undo of a point added takes the road back with it */
static void check_track_undo_title(void)
{
    char dir[600], title[APP_PATH + 64];
    path_in(dir, sizeof dir, "undo");
    mkdir(dir, 0777);
    App *a = calloc(1, sizeof *a);
    CHECK(a != NULL);
    if (a == NULL) return;
    app_title(a, title, sizeof title);
    CHECK(strcmp(title, "Spirited Drive Studio") == 0);   /* nothing open */
    CHECK(app_open(a, dir, "./tnfs", "", NULL));
    app_title(a, title, sizeof title);
    CHECK(strcmp(title, "Spirited Drive Studio \xe2\x80\x94 undo") == 0);
    CHECK(!app_can_undo(a) && !app_can_redo(a));
    const int points = a->trace.count;
    app_add_point(a);
    app_track_commit(a);
    CHECK_EQ_INT(a->trace.count, points + 1);
    app_title(a, title, sizeof title);
    CHECK(strcmp(title, "Spirited Drive Studio \xe2\x80\x94 undo *") == 0);
    CHECK(app_can_undo(a) && app_undo(a));
    CHECK_EQ_INT(a->trace.count, points);
    CHECK(!app_modified(a));                              /* back to the file: nothing to save */
    CHECK_EQ_INT(a->point_count, points);                 /* the road made again from the points undone */
    CHECK(app_can_redo(a) && app_redo(a));
    CHECK_EQ_INT(a->trace.count, points + 1);
    CHECK(app_modified(a));
    CHECK(app_save(a));
    app_title(a, title, sizeof title);
    CHECK(strcmp(title, "Spirited Drive Studio \xe2\x80\x94 undo") == 0);
    CHECK(app_undo(a));
    CHECK(app_modified(a));                               /* an undo past the save is a change to save */
    snprintf(a->project.edge, sizeof a->project.edge, "sand");
    app_track_commit(a);
    CHECK(!app_can_redo(a));                              /* a new edit: nothing to redo */
    CHECK(app_undo(a) && strcmp(a->project.edge, "grass") == 0);
    snprintf(a->project.times, sizeof a->project.times, "night");
    app_track_commit(a);
    CHECK(app_undo(a) && a->project.times[0] == '\0');
    CHECK(app_redo(a) && strcmp(a->project.times, "night") == 0);
    app_free(a);
    free(a);
    cleanup_project(dir);
}

/* a car's undo is the card's edits (masks are painted elsewhere): Undo walks them back, Redo forward, a new edit after an undo leaves nothing to redo */
static void check_car_history(void)
{
    char card[600], why[256] = "";
    path_in(card, sizeof card, "common_mod.ini");
    write_file(card, "id=k1\nname=Kit One\nversion=1\ntype=car\nstem=K1\nsound_from=911\n");
    App *a = calloc(1, sizeof *a);
    CHECK(a != NULL);
    if (a == NULL) return;
    app_begin(a, "./tnfs", "", NULL);
    a->kind = APP_KIND_CAR;
    CHECK(car_edit_open(&a->edit, card, why, sizeof why));
    CHECK(car_edit_set_by_text(&a->edit, "year=1990"));
    CHECK(car_edit_set_by_text(&a->edit, "country=Spain"));
    CHECK(app_can_undo(a) && app_undo(a));
    CHECK(car_edit_modified(&a->edit) && app_can_redo(a));
    CHECK(app_undo(a) && !car_edit_modified(&a->edit));
    CHECK(!app_can_undo(a) && !app_undo(a));
    CHECK(app_redo(a) && app_redo(a));
    CHECK(!app_can_redo(a));
    CHECK(app_undo(a));
    CHECK(car_edit_set_by_text(&a->edit, "author=Ana"));   /* a new edit: nothing to redo */
    CHECK(!app_can_redo(a) && !app_redo(a));
    app_free(a);
    free(a);
    remove(card);
}

static void check_free_keeps_stdin(void)
{
    const int saved = dup(0);
    const int null = open("/dev/null", O_RDONLY);
    CHECK(null >= 0);
    dup2(null, 0);   /* make sure 0 is open whatever the test runs under */
    close(null);
    App *a = calloc(1, sizeof *a);   /* calloc, not app_begin: the all-zero state is what is guarded */
    CHECK(a != NULL);
    if (a != NULL) {
        app_free(a);
        free(a);
    }
    CHECK(fcntl(0, F_GETFD) != -1);
    App *b = calloc(1, sizeof *b);
    if (b != NULL) {
        app_begin(b, "./tnfs", "", NULL);
        app_free(b);
        free(b);
    }
    CHECK(fcntl(0, F_GETFD) != -1);
    if (saved >= 0) {
        dup2(saved, 0);
        close(saved);
    }
}

/* a kit with no car file is built as it opens, in a thread: the window is not held, the end is told in the status, the car is read again. This kit has no Blender
 * OBJ, so the build says why it cannot; an old-shape piece and a built kit start nothing */
static void check_kit_builds_on_open(void)
{
    dir_in("bk");
    dir_in("bk/model");
    put("bk/mod.ini", "id=bk\nname=B\nversion=1\ntype=car\nstem=BK\n");
    dir_in("bp");   /* a piece: mod.ini and SIMDATA */
    dir_in("bp/SIMDATA");
    dir_in("bp/SIMDATA/CARFAMS");
    put("bp/mod.ini", "id=bp\nname=B\nversion=1\ntype=car\nstem=BP\n");
    put("bp/SIMDATA/CARFAMS/BP.CFM", "cfm");
    char kit[700], piece[700];
    path_in(kit, sizeof kit, "bk");
    path_in(piece, sizeof piece, "bp");
    App *a = calloc(1, sizeof *a);
    CHECK(a != NULL);
    if (a == NULL) return;
    app_begin(a, "./tnfs", "", NULL);
    CHECK(app_open_car(a, piece) && !app_car_building(a) && a->car.legacy && a->car.built);   /* nothing to build: it is the car as it is */
    CHECK(app_open_car(a, kit));
    CHECK(!a->car.built && !a->car.legacy);
    for (int i = 0; i < 4000 && app_car_build_poll(a); ++i) usleep(2000);
    CHECK(!app_car_building(a));
    CHECK(strstr(a->status, "could not be built") != NULL && strstr(a->status, "near.obj") != NULL);
    CHECK(!a->car.built && a->kind == APP_KIND_CAR);   /* the car stays open, with no car file */
    /* Build and Install on a kit: Install wants a package first; Build is refused with changes not saved, and says why it fails; a piece folder has no build */
    CHECK(app_car_is_kit(a));
    CHECK(!app_install(a) && (strstr(a->status, "Zip first (Deliver > Zip)") != NULL || strstr(a->status, "game was not found") != NULL));
    CHECK(car_edit_set(&a->edit, CE_YEAR, "1990") == 1 && !app_build(a) && strstr(a->status, "not saved") != NULL && !app_car_building(a));
    car_edit_undo(&a->edit);
    CHECK(app_build(a) && app_car_building(a));
    CHECK(!app_build(a) && !app_install(a));                     /* one build at a time; nothing is installed while it runs */
    for (int i = 0; i < 4000 && app_car_build_poll(a); ++i) usleep(2000);
    CHECK(strstr(a->status, "could not be built") != NULL && a->zip[0] == '\0');
    CHECK(app_open_car(a, piece) && !app_car_is_kit(a));
    CHECK(!app_build(a) && strstr(a->status, "for a car kit") != NULL && !app_car_building(a));
    CHECK(!app_install(a) && strstr(a->status, "for a car kit") != NULL);
    app_free(a);
    free(a);
    char cmd[1500];
    snprintf(cmd, sizeof cmd, "rm -rf '%s/bk' '%s/bp'", root, root);
    if (system(cmd) != 0) fprintf(stderr, "could not clean up\n");
}

/* 2026-11-24: Studio opens projects, not installed mods: a folder with a mod.ini directly in mods/ or mods_backup/ of the player is refused by Open, Open car and the command line's folder, with the words, and
 * nothing is written in it (no project.ini, trace.json); the same folder anywhere else, or one inside the workspace, is no installed mod */
static void mod_put(const char *dir, const char *name, const char *text)
{
    char path[900];
    snprintf(path, sizeof path, "%s/%s", dir, name);
    FILE *f = fopen(path, "wb");
    CHECK(f != NULL);
    if (f != NULL) fputs(text, f), fclose(f);
}

static int mod_has(const char *dir, const char *name)
{
    char path[900];
    struct stat st;
    snprintf(path, sizeof path, "%s/%s", dir, name);
    return stat(path, &st) == 0;
}

static void check_installed_mod(void)
{
    char user[600], mods[600], car[700], track[700], ws[600], inws[700], elsewhere[700], backup[700], id[64];
    path_in(user, sizeof user, "player"), path_in(ws, sizeof ws, "wsmod");
    snprintf(mods, sizeof mods, "%s/mods", user), snprintf(car, sizeof car, "%s/zzcar", mods), snprintf(track, sizeof track, "%s/zztrk", mods);
    snprintf(backup, sizeof backup, "%s/mods_backup/old", user), snprintf(inws, sizeof inws, "%s/mods/kit", ws), snprintf(elsewhere, sizeof elsewhere, "%s/elsewhere", user);
    const char *const dirs[] = { user, mods, car, track, ws, user, backup, inws, elsewhere };
    char path[700];
    mkdir(user, 0777), mkdir(mods, 0777), mkdir(car, 0777), mkdir(track, 0777), mkdir(ws, 0777), snprintf(path, sizeof path, "%s/mods_backup", user), mkdir(path, 0777), mkdir(backup, 0777);
    snprintf(path, sizeof path, "%s/mods", ws), mkdir(path, 0777), mkdir(inws, 0777), mkdir(elsewhere, 0777);
    (void)dirs;
    snprintf(path, sizeof path, "%s/SIMDATA", car), mkdir(path, 0777), snprintf(path, sizeof path, "%s/SIMDATA/CARFAMS", car), mkdir(path, 0777);
    mod_put(car, "mod.ini", "id=zzcar\nname=Z\nversion=1\ntype=car\nstem=ZZCAR\nsound_from=viper\n");
    mod_put(path, "ZZCAR.CFM", "x");
    mod_put(track, "mod.ini", "id=zztrk\nname=T\nversion=1\ntype=track\nstem=XTRK\n");
    mod_put(backup, "mod.ini", "id=old\nname=O\nversion=1\n");
    mod_put(inws, "mod.ini", "id=kit\nname=K\nversion=1\ntype=car\nstem=KIT\n");
    mod_put(elsewhere, "mod.ini", "id=else\nname=E\nversion=1\n");
    CHECK(installed_mod_of(car, "", id, sizeof id) && strcmp(id, "zzcar") == 0);
    CHECK(installed_mod_of(track, ws, id, sizeof id) && strcmp(id, "zztrk") == 0);
    CHECK(installed_mod_of(backup, "", id, sizeof id) && strcmp(id, "old") == 0);   /* mods_backup/ too */
    CHECK(!installed_mod_of(inws, ws, id, sizeof id));        /* inside the workspace: the player's own */
    CHECK(!installed_mod_of(elsewhere, "", id, sizeof id));   /* not directly in a mods folder */
    CHECK(!installed_mod_of(mods, "", id, sizeof id));        /* the mods folder itself has no card */
    CHECK(!installed_mod_of("/no/such/folder", "", id, sizeof id) && !installed_mod_of(NULL, "", id, sizeof id));
    App *a = calloc(1, sizeof *a);
    CHECK(a != NULL);
    if (a == NULL) return;
    app_begin(a, "", user, NULL);
    CHECK(!app_open_car(a, car) && strstr(a->status, "installed mods are not edited here") != NULL && strstr(a->open_error, "zzcar") != NULL);
    CHECK(!app_open_project(a, track) && strstr(a->status, "installed mods are not edited here") != NULL);
    CHECK(!app_open_any(a, track, "", user, NULL) && strstr(a->status, "installed mods are not edited here") != NULL);   /* the command line's folder: no project.ini, no trace.json */
    app_free(a);
    CHECK(!app_open_any(a, car, "", user, NULL) && strstr(a->status, "installed mods are not edited here") != NULL);
    app_free(a);
    free(a);
    CHECK(!mod_has(track, "project.ini") && !mod_has(track, "trace.json") && !mod_has(car, "project.ini") && !mod_has(car, "trace.json"));
    CHECK(mod_has(track, "mod.ini") && mod_has(car, "mod.ini"));
}
