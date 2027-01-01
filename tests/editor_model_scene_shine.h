/* test_editor_model_scene.c: the Preview's picture and the body shine. Part of that file: included there, after its helpers, so one run counts every check. */

/* M4: the scene's texels are the Preview's, texture for texture, and its day colours the Preview's palette (6 bits a channel, as the race takes it) */
static void check_same_as_preview(const ModelScene *m, const Orbit *o, ModelScene *mm)
{
    const CarPreview *pv = model_scene_preview(m);
    CHECK(pv != NULL);
    if (pv == NULL) return;
    int compared = 0;
    for (int i = 0; i < pv->count; i++) {
        const PreviewTex *t = &pv->tex[i];
        if (t->info.level != 0 || t->index == NULL) continue;
        int w = 0, h = 0;
        const uint8_t *texels = model_scene_texels(m, t->info.name, &w, &h);
        CHECK(texels != NULL && w == t->info.width && h == t->info.height);
        if (texels != NULL && w == t->info.width && h == t->info.height) {
            CHECK(memcmp(texels, t->index, (size_t)w * (size_t)h) == 0);
            compared++;
        }
    }
    CHECK(compared > 0);
    CHECK(model_scene_render(mm, o, W, H, NULL, rgba));
    int off_palette = 0;
    for (int i = 0; i < W * H; i++) {
        if (rgba[4 * i + 3] == 0) continue;
        int found = 0;
        for (int e = 0; e < 256 && !found; e++) found = memcmp(rgba + 4 * i, pv->palette[0] + 3 * e, 3) == 0;
        off_palette += !found;
    }
    CHECK_EQ_INT(off_palette, 0);   /* every pixel a colour of the Preview's palette: no 8-bit colour of the file the race does not show */
}

static void test_a_synthetic_car(void)
{
    char dir[400], masks[400], path[500];
    snprintf(dir, sizeof dir, "%s/car", base);
    snprintf(masks, sizeof masks, "%s/masks", base);
    mkdir(dir, 0777), mkdir(masks, 0777);
    size_t len = 0;
    uint8_t *cfm = make_cfm(&len);
    CHECK(cfm != NULL);
    if (cfm == NULL) return;
    snprintf(path, sizeof path, "%s/BOX.CFM", dir);
    CHECK(write_file(path, cfm, len));
    free(cfm);
    CHECK(make_mask(masks));
    PreviewIn in;
    memset(&in, 0, sizeof in);
    in.cfm = path, in.stem = "BOX", in.masks_dir = masks, in.added = 1;
    char why[200] = "";
    ModelScene *m = model_scene_open_painted(&in, why, sizeof why);
    CHECK(m != NULL);
    if (m == NULL) {
        fprintf(stderr, "model_scene_open_painted: %s\n", why);
        return;
    }
    Orbit o;
    orbit_init(&o, model_scene_radius(m));
    orbit_set(&o, 60 * 16, 30 * 16);   /* the textured side and two flat faces */
    check_same_as_preview(m, &o, m);
    CarNightState s;
    memset(&s, 0, sizeof s);
    const Picture day = picture(m, &o, &s, "box_day");
    s.reverse = 1;
    const Picture day_lamps = picture(m, &o, &s, NULL);   /* the box has no reversing light: by day nothing glows */
    s.reverse = 0, s.lights = 1;
    const Picture day_switches = picture(m, &o, &s, NULL);   /* head and position lights glow only at night */
    s.brake = 1;
    const Picture day_brake = picture(m, &o, &s, "box_day_brake");   /* the brake lights light by day too, as in the race (car_night.c) */
    s.brake = 0;
    const Picture day_brake_off = picture(m, &o, &s, NULL);  /* and go out again: every switch change remakes the lamps */
    s.brake = 1;
    s.night = 1, s.lit = 1, s.light[0] = s.light[1] = s.light[2] = 0.4f;
    const Picture night = picture(m, &o, &s, "box_night");
    s.brake = 0;
    const Picture night_lights = picture(m, &o, &s, NULL);
    s.lights = 0;
    const Picture night_dark = picture(m, &o, &s, "box_night_dark");
    fprintf(stderr, "box: day %d px light %ld, night %d px light %ld lamps %d, lights only %d, dark %d\n", day.drawn, day.light, night.drawn, night.light, night.lamps,
            night_lights.lamps, night_dark.lamps);
    CHECK(day.drawn > 1000);
    CHECK_EQ_INT(day.lamps, 0);
    CHECK_EQ_INT(day_lamps.lamps, 0);
    CHECK_EQ_INT(day_switches.lamps, 0);
    CHECK(day_brake.lamps > 0);                        /* braking by day: the brake texels only */
    CHECK_EQ_INT(day_brake_off.lamps, 0);
    CHECK_EQ_INT(day_brake_off.hash, day_switches.hash);
    CHECK_EQ_INT(night.drawn, day.drawn);              /* the same car, the same pixels */
    CHECK(night.lamps > 50);                           /* head and brake lights */
    CHECK(day_brake.lamps < night.lamps);
    CHECK_EQ_INT(night_lights.lamps, night.lamps);    /* with the lights on an unlit brake light shows the position light's colour, as in the race */
    CHECK(night_lights.hash != night.hash);           /* braking it shows its own */
    CHECK_EQ_INT(night_dark.lamps, 0);
    CHECK(night_dark.light < day.light / 2);           /* the car in the night's light */
    CHECK(night.light > night_dark.light);
    model_scene_close(m);
}

/* M5: the body shine as the race draws it: the masks' paint texels go through the envmap's tables, the kit's car_envmap.png replaces the game's
 * image, it follows the night's palette, and a closed car's class maps are dropped (another car's texels may take their addresses) */
static ModelScene *open_box(const char *masks, int matte, char *path, size_t path_cap, PreviewIn *in)
{
    char dir[400];
    snprintf(dir, sizeof dir, "%s/car", base);
    mkdir(dir, 0777), mkdir(masks, 0777);
    size_t len = 0;
    uint8_t *cfm = make_cfm(&len);
    CHECK(cfm != NULL);
    if (cfm == NULL) return NULL;
    snprintf(path, path_cap, "%s/BOX.CFM", dir);
    CHECK(write_file(path, cfm, len));
    free(cfm);
    CHECK(make_mask_of(masks, matte));
    memset(in, 0, sizeof *in);
    in->cfm = path, in->stem = "BOX", in->masks_dir = masks, in->added = 1;
    char why[200] = "";
    ModelScene *m = model_scene_open_painted(in, why, sizeof why);
    if (m == NULL) fprintf(stderr, "open_box: %s\n", why);
    return m;
}

static void test_the_body_shine(void)
{
    char masks[400], path[500], grey[500], bright[500];
    snprintf(masks, sizeof masks, "%s/shine_masks", base);
    snprintf(grey, sizeof grey, "%s/neutral_envmap.png", base);
    snprintf(bright, sizeof bright, "%s/bright_envmap.png", base);
    CHECK(make_envmap(grey, 128));
    CHECK(make_envmap(bright, 255));
    PreviewIn in;
    ModelScene *m = open_box(masks, 0, path, sizeof path, &in);
    CHECK(m != NULL);
    if (m == NULL) return;
    int sw = 0, sh = 0;
    const uint8_t *side = model_scene_texels(m, "side", &sw, &sh);
    CHECK(side != NULL);
    /* the masks' draft is made when the shine is first on, not before: a car looked at with the shine off never reads it */
    CHECK_EQ_INT(model_scene_shine_textures(m), 0);
    CHECK(shine_class_find(side) == NULL);
    CHECK_EQ_INT(model_scene_shine(m, 0, &in, NULL), 0);
    CHECK_EQ_INT(model_scene_shine_textures(m), 0);
    CHECK(shine_class_find(side) == NULL);
    Orbit o;
    orbit_init(&o, model_scene_radius(m));
    orbit_set(&o, 60 * 16, 30 * 16);
    CarNightState s;
    memset(&s, 0, sizeof s);
    const Picture plain = picture(m, &o, &s, "box_shine_off");
    CHECK(model_scene_shine(m, 1, &in, NULL));
    CHECK_EQ_INT(model_scene_shine_textures(m), 1);   /* the side, a body texture by its mask */
    CHECK(shine_class_find(side) != NULL);
    const Picture shine = picture(m, &o, &s, "box_shine_on");
    CHECK(model_scene_shine(m, 1, &in, grey));
    const Picture neutral = picture(m, &o, &s, NULL);
    CHECK(model_scene_shine(m, 1, &in, bright));
    const Picture lifted = picture(m, &o, &s, "box_shine_bright");
    CHECK_EQ_INT(model_scene_shine(m, 0, &in, NULL), 0);
    const Picture off_again = picture(m, &o, &s, NULL);
    fprintf(stderr, "shine: plain light %ld, procedural %ld, neutral %ld, bright %ld\n", plain.light, shine.light, neutral.light, lifted.light);
    CHECK_EQ_INT(shine.drawn, plain.drawn);
    CHECK(shine.hash != plain.hash);           /* the paint takes the envmap's light */
    CHECK_EQ_INT(neutral.hash, plain.hash);    /* the kit's own image is the one used: all neutral, no change */
    CHECK(lifted.light > plain.light);         /* all sky: lifted toward white */
    /* Shine Soft (the game's Body shine Soft): the paint moves part of the way, between Off and Full */
    CHECK(model_scene_shine(m, 1, &in, bright));
    model_scene_paint_shine(m, 0);
    const Picture soft = picture(m, &o, &s, NULL);
    CHECK(soft.light > plain.light && soft.light < lifted.light);
    model_scene_paint_shine(m, 1);
    CHECK_EQ_INT(picture(m, &o, &s, NULL).hash, lifted.hash);
    CHECK_EQ_INT(model_scene_shine(m, 0, &in, NULL), 0);
    CHECK_EQ_INT(off_again.hash, plain.hash);
    s.night = 1, s.lit = 1, s.light[0] = s.light[1] = s.light[2] = 0.4f;
    CHECK(model_scene_shine(m, 0, &in, NULL) == 0);
    const Picture night = picture(m, &o, &s, NULL);
    CHECK(model_scene_shine(m, 1, &in, bright));
    CHECK_EQ_INT(model_scene_shine_textures(m), 1);   /* on again: the draft made once, not added to */
    const Picture night_shine = picture(m, &o, &s, "box_shine_night");
    CHECK(night_shine.hash != night.hash);     /* the tables follow the night's palette */
    CHECK(night_shine.light < lifted.light);
    CHECK(shine_class_find(side) != NULL);
    const uintptr_t side_at = (uintptr_t)side;   /* the address alone, as the class store keys it: never read after the close */
    model_scene_close(m);
    CHECK(shine_class_find((const uint8_t *)side_at) == NULL);   /* dropped with the car: a later file at that address finds nothing of it */
    /* another car after it: all matte, nothing of the first car's classes is left to find */
    char masks_b[400], path_b[500];
    snprintf(masks_b, sizeof masks_b, "%s/matte_masks", base);
    PreviewIn in_b;
    ModelScene *b = open_box(masks_b, 1, path_b, sizeof path_b, &in_b);
    CHECK(b != NULL);
    if (b == NULL) return;
    memset(&s, 0, sizeof s);
    const Picture b_plain = picture(b, &o, &s, NULL);
    model_scene_shine(b, 1, &in_b, bright);
    const Picture b_shine = picture(b, &o, &s, NULL);
    CHECK_EQ_INT(b_shine.hash, b_plain.hash);   /* all matte: no shine, and none of the closed car's */
    model_scene_close(b);
}

/* the pixels of the last picture whose colour the Preview's palette does not have */
static int off_the_palette(const CarPreview *pv)
{
    int off = 0;
    for (int i = 0; i < W * H; i++) {
        if (rgba[4 * i + 3] == 0) continue;
        int found = 0;
        for (int e = 0; e < 256 && !found; e++) found = memcmp(rgba + 4 * i, pv->palette[0] + 3 * e, 3) == 0;
        off += !found;
    }
    return off;
}

/* With the shine on the car's palette has the paint's lift tones (raster/car_tones.h); off, the texels and colours are the Preview's again */
static void test_the_shine_tones(void)
{
    char masks[400], path[500], bright[500];
    snprintf(masks, sizeof masks, "%s/tone_masks", base);
    snprintf(bright, sizeof bright, "%s/tone_envmap.png", base);
    CHECK(make_envmap(bright, 200));
    PreviewIn in;
    ModelScene *m = open_box(masks, 0, path, sizeof path, &in);
    CHECK(m != NULL);
    if (m == NULL) return;
    const CarPreview *pv = model_scene_preview(m);
    int sw = 0, sh = 0;
    const uint8_t *side = model_scene_texels(m, "side", &sw, &sh);
    CHECK(pv != NULL && side != NULL && sw == SIDE && sh == SIDE);
    if (pv == NULL || side == NULL) {
        model_scene_close(m);
        return;
    }
    uint8_t before[SIDE * SIDE];
    memcpy(before, side, sizeof before);
    Orbit o;
    orbit_init(&o, model_scene_radius(m));
    orbit_set(&o, 60 * 16, 30 * 16);
    CHECK(model_scene_shine(m, 1, &in, bright));
    CHECK(model_scene_render(m, &o, W, H, NULL, rgba));
    CHECK(off_the_palette(pv) > 0);
    CHECK_EQ_INT(model_scene_shine(m, 0, &in, NULL), 0);
    CHECK_MEM(side, before, sizeof before);
    CHECK(model_scene_render(m, &o, W, H, NULL, rgba));
    CHECK_EQ_INT(off_the_palette(pv), 0);
    model_scene_close(m);
}

/* The box that fills its palette: with the shine on near colours are merged in the textures, off they are the painted ones again, and again after a
 * second on and off */
static void test_the_merged_texels_come_back(void)
{
    char masks[400], path[500];
    snprintf(masks, sizeof masks, "%s/full_masks", base);
    PreviewIn in;
    full_palette_box = 1;
    ModelScene *m = open_box(masks, 0, path, sizeof path, &in);
    full_palette_box = 0;
    CHECK(m != NULL);
    if (m == NULL) return;
    int w = 0, h = 0;
    const uint8_t *tyre = model_scene_texels(m, "tyr1", &w, &h);
    CHECK(tyre != NULL && w == 4 * SIDE && h == 4 * SIDE);
    if (tyre != NULL && w == 4 * SIDE && h == 4 * SIDE) {
        uint8_t before[16 * SIDE * SIDE];
        memcpy(before, tyre, sizeof before);
        for (int again = 0; again < 2; again++) {
            CHECK(model_scene_shine(m, 1, &in, NULL));
            CHECK(memcmp(tyre, before, sizeof before) != 0);
            CHECK_EQ_INT(model_scene_shine(m, 0, &in, NULL), 0);
            CHECK_MEM(tyre, before, sizeof before);
        }
    }
    model_scene_close(m);
}

/* the share, in percent, the commonest blue has of the blue pixels of the last picture */
static int commonest_blue_percent(void)
{
    static uint32_t colour[W * H];
    static int count[W * H];
    int n = 0, blues = 0, most = 0;
    for (int i = 0; i < W * H; i++) {
        const uint8_t *p = rgba + 4 * i;
        if (p[3] == 0 || p[2] < p[0] + 30) continue;
        const uint32_t c = (uint32_t)p[0] << 16 | (uint32_t)p[1] << 8 | p[2];
        int k = 0;
        while (k < n && colour[k] != c) k++;
        if (k == n) colour[n] = c, count[n++] = 0;
        if (++count[k] > most) most = count[k];
        blues++;
    }
    return blues > 0 ? 100 * most / blues : 100;
}

/* our flat blue Corvette (2026-11-29): its palette has no blue lighter than its paint's, and shine on drew the highlights as one colour.
 * Its textures fill the palette, so entries are merged: shine off gives every texel back (skipped without original/) */
static void test_the_cds_corvette_shines(void)
{
    char path[512], masks[512];
    snprintf(path, sizeof path, "%s/original/SIMDATA/CARFAMS/CZR1.CFM", TNFS_SOURCE_DIR);
    snprintf(masks, sizeof masks, "%s/data/car_masks/CZR1", TNFS_SOURCE_DIR);
    if (access(path, R_OK) != 0) return;
    static const uint8_t ADMIRAL_BLUE[3] = { 31, 58, 110 };
    PreviewIn in;
    memset(&in, 0, sizeof in);
    in.cfm = path, in.stem = "CZR1", in.masks_dir = masks, in.paint = ADMIRAL_BLUE;
    char why[200] = "";
    ModelScene *m = model_scene_open_painted(&in, why, sizeof why);
    CHECK(m != NULL);
    if (m == NULL) {
        fprintf(stderr, "CZR1: %s\n", why);
        return;
    }
    const CarPreview *pv = model_scene_preview(m);
    Orbit o;
    orbit_init(&o, model_scene_radius(m));
    orbit_set(&o, 40 * 16, 20 * 16);
    CarNightState s;
    memset(&s, 0, sizeof s);
    const Picture plain = picture(m, &o, &s, "czr1_shine_off");
    CHECK(model_scene_shine(m, 1, &in, NULL));
    picture(m, &o, &s, "czr1_shine_on");
    const int share = commonest_blue_percent();
    fprintf(stderr, "CZR1 blue: the commonest colour has %d%% of the blue pixels with the shine on\n", share);
    CHECK(share < 50);
    CHECK_EQ_INT(model_scene_shine(m, 0, &in, NULL), 0);
    const Picture again = picture(m, &o, &s, NULL);
    CHECK_EQ_INT(again.hash, plain.hash);
    CHECK(pv != NULL);
    for (int i = 0; pv != NULL && i < pv->count; i++) {
        const PreviewTex *tex = &pv->tex[i];
        int w = 0, h = 0;
        if (tex->info.level != 0 || tex->index == NULL) continue;
        const uint8_t *texels = model_scene_texels(m, tex->info.name, &w, &h);
        CHECK(texels != NULL && memcmp(texels, tex->index, (size_t)w * (size_t)h) == 0);
    }
    model_scene_close(m);
}

/* the CD's 911 with the game's own masks of it (skipped without original/): the front at night shows its headlights, the rear its brake lights */
/* Our police question (2026-11-23): the police car is not painted in the race, but its masks' shine (the green class) is drawn in the Model window as on the other cars: its body textures
 * (frnt, rear, side, bott of the high bank) are registered with the shine on, and a mask's texels of the body class make a different picture shine on than off. */
static void test_the_cds_police_shines(void)
{
    char path[512], masks[512];
    snprintf(path, sizeof path, "%s/original/SIMDATA/CARFAMS/COPMUST.CFM", TNFS_SOURCE_DIR);
    snprintf(masks, sizeof masks, "%s/tests/fixtures/car_masks/COPMUST", TNFS_SOURCE_DIR);   /* main's masks of cd627f90: this checks the code, not our bott mask (all matte since 2026-11-25) */
    if (access(path, R_OK) != 0) return;
    PreviewIn in;
    memset(&in, 0, sizeof in);
    in.cfm = path, in.stem = "COPMUST", in.masks_dir = masks;
    char why[200] = "";
    ModelScene *m = model_scene_open_painted(&in, why, sizeof why);
    CHECK(m != NULL);
    if (m == NULL) {
        fprintf(stderr, "COPMUST: %s\n", why);
        return;
    }
    CHECK(model_scene_shine(m, 1, &in, NULL));
    fprintf(stderr, "COPMUST shine textures: %d\n", model_scene_shine_textures(m));
    CHECK(model_scene_shine_textures(m) >= 3);   /* frnt, rear, side (bott too) */
    Orbit o;
    orbit_init(&o, model_scene_radius(m));
    orbit_set(&o, 60 * 16, 20 * 16);
    CarNightState s;
    memset(&s, 0, sizeof s);
    CHECK_EQ_INT(model_scene_shine(m, 0, &in, NULL), 0);
    const Picture plain = picture(m, &o, &s, "police_shine_off");
    CHECK(model_scene_shine(m, 1, &in, NULL));
    const Picture shine = picture(m, &o, &s, "police_shine_on");
    fprintf(stderr, "COPMUST shine: plain light %ld, shine %ld, hashes %s\n", plain.light, shine.light, shine.hash != plain.hash ? "differ" : "SAME");
    CHECK(shine.hash != plain.hash);   /* the green (body) texels reflect the sky on the unpainted car too */
    model_scene_close(m);
}

static void test_the_cds_911(void)
{
    char path[512], masks[512];
    snprintf(path, sizeof path, "%s/original/SIMDATA/CARFAMS/P911.CFM", TNFS_SOURCE_DIR);
    snprintf(masks, sizeof masks, "%s/data/car_masks/P911", TNFS_SOURCE_DIR);
    if (access(path, R_OK) != 0) return;
    PreviewIn in;
    memset(&in, 0, sizeof in);
    in.cfm = path, in.stem = "P911", in.masks_dir = masks;
    char why[200] = "";
    ModelScene *m = model_scene_open_painted(&in, why, sizeof why);
    CHECK(m != NULL);
    if (m == NULL) {
        fprintf(stderr, "P911: %s\n", why);
        return;
    }
    Orbit o;
    orbit_init(&o, model_scene_radius(m));
    check_same_as_preview(m, &o, m);
    CarNightState s;
    memset(&s, 0, sizeof s);
    s.night = 1, s.lights = 1, s.brake = 1, s.lit = 1, s.light[0] = s.light[1] = s.light[2] = 0.4f;
    orbit_view(&o, ORBIT_FRONT);
    const Picture front = picture(m, &o, &s, "p911_night_front");
    orbit_view(&o, ORBIT_REAR);
    const Picture rear = picture(m, &o, &s, "p911_night_rear");
    orbit_home(&o);
    picture(m, &o, &s, "p911_night_home");
    memset(&s, 0, sizeof s);
    const Picture day = picture(m, &o, &s, "p911_day_home");
    fprintf(stderr, "P911 night: front %d lamp px, rear %d; day %d\n", front.lamps, rear.lamps, day.lamps);
    CHECK(front.lamps > 20);
    CHECK_EQ_INT(day.lamps, 0);
    model_scene_close(m);
}
