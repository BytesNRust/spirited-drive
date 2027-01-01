/* test_editor_model_scene.c: lamps, masks, the card photo and framing. Part of that file: included there, after its helpers, so one run counts every check. */

/* W1 (our test, 2026-11-20): a texel of a texture with no mask (a wheel's) keeps its colour whatever lamps are lit. The box with its other five
 * faces in "tyr1" (all index 1) changes, between every lamps state and the dark night, in the pixels the plain box changes in (its lamps), give or
 * take the faces' edges */
static ModelScene *open_cfm(const char *name, int wheel, const char *masks)
{
    char path[500];
    const int np = snprintf(path, sizeof path, "%s/car/%s.CFM", base, name);
    CHECK(np > 0 && (size_t)np < sizeof path);
    size_t len = 0;
    uint8_t *cfm = make_cfm_of(&len, wheel);
    CHECK(cfm != NULL && write_file(path, cfm, len));
    free(cfm);
    PreviewIn in;
    memset(&in, 0, sizeof in);
    in.cfm = path, in.stem = "BOX", in.masks_dir = masks, in.added = 1;
    char why[200] = "";
    ModelScene *m = model_scene_open_painted(&in, why, sizeof why);
    if (m == NULL) fprintf(stderr, "open_cfm %s: %s\n", name, why);
    return m;
}

static int changed_pixels(ModelScene *m, const Orbit *o, const CarNightState *a, const CarNightState *b, int *lamps)
{
    static uint8_t first[W * H * 4];
    CHECK(model_scene_render(m, o, W, H, a, first));
    CHECK(model_scene_render(m, o, W, H, b, rgba));
    *lamps = model_scene_lamp_pixels(m);
    int changed = 0;
    for (int i = 0; i < W * H; i++) changed += memcmp(first + 4 * i, rgba + 4 * i, 4) != 0;
    return changed;
}

static void test_a_texture_with_no_mask_keeps_its_colours(void)
{
    char dir[400], masks[400];
    const int nd = snprintf(dir, sizeof dir, "%s/car", base), nm = snprintf(masks, sizeof masks, "%s/masks_w1", base);
    CHECK(nd > 0 && (size_t)nd < sizeof dir && nm > 0 && (size_t)nm < sizeof masks);
    mkdir(dir, 0777), mkdir(masks, 0777);
    CHECK(make_mask(masks));
    ModelScene *plain = open_cfm("PLAIN", 0, masks), *wheel = open_cfm("WHEEL", 1, masks);
    CHECK(plain != NULL && wheel != NULL);
    if (plain == NULL || wheel == NULL) {
        model_scene_close(plain), model_scene_close(wheel);
        return;
    }
    Orbit o;
    orbit_init(&o, model_scene_radius(plain));
    orbit_set(&o, 60 * 16, 30 * 16);
    CarNightState dark;
    memset(&dark, 0, sizeof dark);
    dark.night = 1, dark.lit = 1, dark.light[0] = dark.light[1] = dark.light[2] = 0.4f;
    const int states[5][3] = { { 1, 0, 0 }, { 0, 1, 0 }, { 1, 1, 0 }, { 1, 1, 1 }, { 0, 0, 1 } };   /* lights, brake, reverse: our combinations */
    for (int k = 0; k < 5; k++) {
        CarNightState s = dark;
        s.lights = states[k][0], s.brake = states[k][1], s.reverse = states[k][2];
        int plain_lamps = 0, wheel_lamps = 0;
        const int plain_changed = changed_pixels(plain, &o, &dark, &s, &plain_lamps), wheel_changed = changed_pixels(wheel, &o, &dark, &s, &wheel_lamps);
        fprintf(stderr, "W1 state %d: plain %d changed %d lamps, wheel %d changed %d lamps\n", k, plain_changed, plain_lamps, wheel_changed, wheel_lamps);
        CHECK_EQ_INT(wheel_changed - wheel_lamps, plain_changed - plain_lamps);   /* besides the lamps only the side's brake lamp entry (W2), in both */
        CHECK(abs(wheel_lamps - plain_lamps) <= 1 + plain_lamps / 100);   /* and the lamps are the side's: the faces' edges are drawn a pixel apart */
    }
    model_scene_close(plain), model_scene_close(wheel);
}

/* W2 (our test, 2026-11-20): the texels of entry 0xfe (the brake lamp, phosphor green in the files) show what the race paints there (formats/car_brake_lamp.h):
 * the lamp's unlit colour by day and at night, its lit one with the brake, never the file's green; in the Model and in the Preview alike */
static int count_colour(const uint8_t *px, int n, int r, int g, int b)
{
    int k = 0;
    for (int i = 0; i < n; i++) k += px[4 * i + 3] != 0 && px[4 * i] == r && px[4 * i + 1] == g && px[4 * i + 2] == b;
    return k;
}

static void test_the_brake_lamp_is_the_races(void)
{
    char masks[400];
    const int nm = snprintf(masks, sizeof masks, "%s/masks_w2", base);
    CHECK(nm > 0 && (size_t)nm < sizeof masks);
    mkdir(masks, 0777);
    CHECK(make_mask_lamp_row(masks));   /* Restomod's rule: only what the mask marks as a brake light is lit by the exe's lamp: the fixture's lamp row is marked */
    ModelScene *m = open_cfm("LAMP", 0, masks);
    CHECK(m != NULL);
    if (m == NULL) return;
    Orbit o;
    orbit_init(&o, model_scene_radius(m));
    orbit_set(&o, 60 * 16, 30 * 16);
    CarNightState s;
    memset(&s, 0, sizeof s);
    CHECK(model_scene_render(m, &o, W, H, &s, rgba));
    const int green_day = count_colour(rgba, W * H, 172, 252, 64);
    const int off_day = count_colour(rgba, W * H, 61, 12, 12);   /* (15,3,3) six bits, the standard row of an added car */
    s.brake = 1;
    CHECK(model_scene_render(m, &o, W, H, &s, rgba));
    const int lit_day = count_colour(rgba, W * H, 251, 20, 20);   /* (62,5,5) */
    memset(&s, 0, sizeof s);
    s.night = 1, s.lit = 1, s.light[0] = s.light[1] = s.light[2] = 0.4f;
    CHECK(model_scene_render(m, &o, W, H, &s, rgba));
    const int off_night = count_colour(rgba, W * H, 60, 12, 12);   /* untinted at night: written after the light */
    fprintf(stderr, "W2 box: green %d, off by day %d, lit by day %d, off at night %d\n", green_day, off_day, lit_day, off_night);
    CHECK_EQ_INT(green_day, 0);
    CHECK(off_day > 20);
    CHECK(lit_day >= off_day);
    CHECK_EQ_INT(off_night, off_day);
    const CarPreview *pv = model_scene_preview(m);   /* the Preview's own picture: the lamp unlit, not a pattern */
    int lamp_texels = 0, right = 0;
    for (int i = 0; pv != NULL && i < pv->count; i++)
        for (int k = 0; pv->tex[i].index != NULL && k < pv->tex[i].info.width * pv->tex[i].info.height; k++)
            if (pv->tex[i].index[k] == 0xfe) lamp_texels++, right += memcmp(pv->tex[i].rgba + 4 * k, (const uint8_t[]){ 61, 12, 12 }, 3) == 0;
    CHECK(lamp_texels > 0 && lamp_texels % SIDE == 0 && right == lamp_texels);   /* the row, in each bank */
    model_scene_close(m);
}

/* the same car whose mask does not mark the lamp row (a mask moved away from the texture's own lamp texels): the row is no lamp, in the Preview's picture it stays the unlit colour with the brake on,
 * and nothing of the texture is lit by entry 0xfe any more */
static void test_unmarked_lamp_texels_stay_dark(void)
{
    char masks[400];
    const int nm = snprintf(masks, sizeof masks, "%s/masks_w3", base);
    CHECK(nm > 0 && (size_t)nm < sizeof masks);
    mkdir(masks, 0777);
    CHECK(make_mask(masks));
    ModelScene *m = open_cfm("LAMP", 0, masks);
    CHECK(m != NULL);
    if (m == NULL) return;
    const CarPreview *pv = model_scene_preview(m);
    int lamp_texels = 0, masked = 0, unmasked_lamps = 0;
    for (int i = 0; pv != NULL && i < pv->count; i++)
        for (int k = 0; pv->tex[i].index != NULL && k < pv->tex[i].info.width * pv->tex[i].info.height; k++) {
            if (pv->tex[i].mask != NULL) lamp_texels += pv->tex[i].index[k] == 0xfe, masked += k == 0;
            else unmasked_lamps += pv->tex[i].index[k] == 0xfe;
        }
    CHECK(masked > 0);   /* the side texture has a mask: the lamp row it does not mark is no lamp */
    CHECK_EQ_INT(lamp_texels, 0);
    CHECK_EQ_INT(unmasked_lamps, SIDE);   /* the low bank's side has no mask file: its lamps are the exe's */
    Orbit o;
    orbit_init(&o, model_scene_radius(m));
    orbit_set(&o, 60 * 16, 30 * 16);
    CarNightState s;
    memset(&s, 0, sizeof s);
    CHECK(model_scene_render(m, &o, W, H, &s, rgba));
    const int lit_off = count_colour(rgba, W * H, 251, 20, 20);
    s.brake = 1;
    CHECK(model_scene_render(m, &o, W, H, &s, rgba));
    const int lit_on_marked = count_colour(rgba, W * H, 251, 20, 20);   /* the bottom rows are marked: those light with the brake */
    CHECK(lit_on_marked >= lit_off);
    model_scene_close(m);
}

/* a mod's police lamps, marked in its masks: with the police lights on the model's picture flashes them, and they go out with the switch */
static void test_marked_police_lamps_flash(void)
{
    char masks[400], path[500];
    const int nm = snprintf(masks, sizeof masks, "%s/masks_police", base);
    CHECK(nm > 0 && (size_t)nm < sizeof masks);
    mkdir(masks, 0777);
    uint8_t mask[SIDE * SIDE], *png = NULL;
    size_t n = 0;
    for (int i = 0; i < SIDE * SIDE; i++) mask[i] = i < 2 * SIDE ? CAR_MASK_POLICE_LEFT : i >= (SIDE - 2) * SIDE ? CAR_MASK_POLICE_RIGHT : CAR_MASK_PAINT;
    CHECK(car_mask_write(mask, SIDE, SIDE, &png, &n));
    snprintf(path, sizeof path, "%s/side_mask.png", masks);
    CHECK(write_file(path, png, n));
    png_free(png);
    ModelScene *m = open_cfm("POLICE", 0, masks);
    CHECK(m != NULL);
    if (m == NULL) return;
    Orbit o;
    orbit_init(&o, model_scene_radius(m));
    orbit_set(&o, 60 * 16, 30 * 16);
    CarNightState off, on;
    memset(&off, 0, sizeof off);
    on = off, on.police = 1;
    int lamps = 0;
    CHECK(changed_pixels(m, &o, &off, &on, &lamps) > 0);
    CHECK(lamps > 0);
    CHECK(changed_pixels(m, &o, &on, &off, &lamps) > 0);
    CHECK_EQ_INT(lamps, 0);
    model_scene_close(m);
}

/* the same on every car of the CD (skipped without original/): each 0xfe texel, in the Preview's picture and at night with the lights off, is the race's unlit lamp of
 * that model; with the brake a red, never the file's colour */
static int check_cd_car(const char *dir, const char *file)
{
    char path[700], masks[700], stem[64];
    const int np = snprintf(path, sizeof path, "%s/%s", dir, file), ns = snprintf(stem, sizeof stem, "%.*s", (int)(strlen(file) - 4), file);
    const int nm = snprintf(masks, sizeof masks, "%s/data/car_masks/%s", TNFS_SOURCE_DIR, stem);
    CHECK(np > 0 && (size_t)np < sizeof path && ns > 0 && (size_t)ns < sizeof stem && nm > 0 && (size_t)nm < sizeof masks);
    PreviewIn in;
    memset(&in, 0, sizeof in);
    in.cfm = path, in.stem = stem, in.masks_dir = masks;
    char why[200] = "";
    ModelScene *m = model_scene_open_painted(&in, why, sizeof why);
    if (m == NULL) return 0;   /* not a car the Model opens (a far-only file): nothing to show */
    const CarPreview *pv = model_scene_preview(m);
    uint8_t off_day[768] = { 0 }, off6[3], lit6[3];
    car_preview_lamp_entry(pv, 0, off_day);
    car_brake_lamp_colour(car_brake_lamp_row(stem), 0, off6), car_brake_lamp_colour(car_brake_lamp_row(stem), 1, lit6);
    CarNightState dark, brake;
    memset(&dark, 0, sizeof dark);
    dark.night = 1, dark.lit = 1, dark.light[0] = dark.light[1] = dark.light[2] = 0.4f, dark.lamp_row = pv->lamp_row;
    memset(&brake, 0, sizeof brake);
    brake.brake = 1, brake.lamp_row = pv->lamp_row;
    int texels = 0, wrong = 0;
    for (int i = 0; i < pv->count; i++) {
        const PreviewTex *t = &pv->tex[i];
        const int n = t->info.width * t->info.height;
        if (t->index == NULL || memchr(t->index, 0xfe, (size_t)n) == NULL) continue;
        uint8_t *night = malloc((size_t)n * 4), *lit = malloc((size_t)n * 4);
        const int ok = night != NULL && lit != NULL && car_night_texture(t->index, t->mask, t->info.width, t->info.height, pv->palette[t->info.level ? 1 : 0], &dark, night) &&
                       car_night_texture(t->index, t->mask, t->info.width, t->info.height, pv->palette[t->info.level ? 1 : 0], &brake, lit);
        CHECK(ok);
        for (int k = 0; ok && k < n; k++) {
            if (t->index[k] != 0xfe) continue;
            texels++;
            const uint8_t *d = t->rgba + 4 * k, *g = night + 4 * k, *b = lit + 4 * k;
            const int day_ok = memcmp(d, off_day + 3 * 0xfe, 3) == 0;
            const int night_ok = g[0] == (uint8_t)(off6[0] << 2 | off6[0] >> 4) && g[1] == (uint8_t)(off6[1] << 2 | off6[1] >> 4);
            const int brake_ok = b[0] > b[1] && b[0] > b[2] && b[0] >= (uint8_t)(lit6[0] << 2) - 8;   /* the lit row, or the mask's brake light over it */
            wrong += !(day_ok && night_ok && brake_ok);
        }
        free(night), free(lit);
    }
    if (texels > 0) fprintf(stderr, "W2 %s: row %d, %d lamp texels, %d wrong\n", stem, pv->lamp_row, texels, wrong);
    CHECK_EQ_INT(wrong, 0);
    model_scene_close(m);
    return texels > 0;
}

static void test_the_cds_brake_lamps(void)
{
    char dir[600];
    const int nd = snprintf(dir, sizeof dir, "%s/original/SIMDATA/CARFAMS", TNFS_SOURCE_DIR);
    CHECK(nd > 0 && (size_t)nd < sizeof dir);
    DIR *d = opendir(dir);
    if (d == NULL) return;
    int cars = 0;   /* the cars opened that have brake lamp texels: every race car and most traffic (33 on the CD) */
    for (struct dirent *e; (e = readdir(d)) != NULL;) {
        const size_t len = strlen(e->d_name);
        if (len < 5 || len > 40 || strcasecmp(e->d_name + len - 4, ".CFM") != 0) continue;
        cars += check_cd_car(dir, e->d_name);
    }
    closedir(d);
    fprintf(stderr, "W2: %d CD cars checked\n", cars);
    CHECK(cars >= 28);   /* 30 with main's masks: our (2026-11-25) for BMW and CRX cover their 1 and 2 stray 0xfe texels, so those two cars no longer count */
}

/* W6: «Use as card photo»: the Model's view at 309 x 166 over a plain backdrop, card.png RGBA with no transparency, written whole or not at all */
static void test_the_card_photo(void)
{
    char dir[400], masks[400], path[500], card[500], why[300] = "";
    snprintf(dir, sizeof dir, "%s/cardcar", base), snprintf(masks, sizeof masks, "%s/cardmasks", base);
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
    ModelScene *m = model_scene_open_painted(&in, why, sizeof why);
    CHECK(m != NULL);
    if (m == NULL) return;
    Orbit o;
    orbit_init(&o, model_scene_radius(m));
    orbit_set(&o, 60 * 16, 30 * 16);
    snprintf(card, sizeof card, "%s/card.png", dir);
    CHECK(!card_photo_exists(dir));
    CardBackdrop plain = card_backdrop_default();
    plain.top[0] = 20, plain.top[1] = 40, plain.top[2] = 60;
    static uint8_t backdrop[CARD_PHOTO_W * CARD_PHOTO_H * 4];
    CHECK(card_backdrop_fill(&plain, CARD_PHOTO_W, CARD_PHOTO_H, backdrop, why, sizeof why));
    const uint8_t *back = plain.top;
    /* the render scale supersamples the card: the same size, the edges mixed with the backdrop */
    static uint8_t one[CARD_PHOTO_W * CARD_PHOTO_H * 4], three[CARD_PHOTO_W * CARD_PHOTO_H * 4];
    CHECK(card_photo_render(m, &o, NULL, backdrop, 1, one));
    CHECK(card_photo_render(m, &o, NULL, backdrop, 3, three));
    CHECK(memcmp(one, three, sizeof one) != 0);
    CHECK(three[0] == back[0] && three[3] == 255);
    CHECK(card_photo_write(m, &o, NULL, backdrop, 1, dir, why, sizeof why));
    CHECK(card_photo_exists(dir));
    FILE *f = fopen(card, "rb");
    CHECK(f != NULL);
    if (f != NULL) {
        static uint8_t data[1 << 20];
        const size_t n = fread(data, 1, sizeof data, f);
        fclose(f);
        PngImage img;
        CHECK(png_read(data, n, &img) == PNG_OK);
        CHECK(img.width == CARD_PHOTO_W && img.height == CARD_PHOTO_H && !img.indexed);   /* 309 x 166, as PIECE.CARD wants */
        int car = 0, clear = 0;
        for (size_t i = 0; i < (size_t)CARD_PHOTO_W * CARD_PHOTO_H; ++i) {
            const uint8_t *px = img.pixels + 4 * i;
            if (px[3] != 255) clear++;   /* never transparent: the card has a backdrop */
            if (px[0] != back[0] || px[1] != back[1] || px[2] != back[2]) car++;
        }
        CHECK_EQ_INT(clear, 0);
        CHECK(car > 500 && car < CARD_PHOTO_W * CARD_PHOTO_H);   /* the car over the backdrop, which shows round it */
        CHECK(img.pixels[0] == back[0] && img.pixels[1] == back[1] && img.pixels[2] == back[2]);   /* the corner is the backdrop's */
        png_free(img.pixels);
    }
    char tmp[600];
    snprintf(tmp, sizeof tmp, "%s.tmp", card);
    CHECK(access(tmp, F_OK) != 0);   /* staged, then renamed */
    char nowhere[500];
    snprintf(nowhere, sizeof nowhere, "%s/no-such-folder", base);
    CHECK(!card_photo_write(m, &o, NULL, backdrop, 1, nowhere, why, sizeof why) && why[0] != '\0');
    CHECK(!card_photo_write(NULL, &o, NULL, backdrop, 1, dir, why, sizeof why));
    model_scene_close(m);
}

/* the car framed (B2): at the home camera the car is small in a short, wide picture (the scale is that of the smaller side); model_scene_frame puts it at the distance
 * where it fills 80 % of the picture's larger share. The share is measured on the picture drawn: the box of the pixels with any alpha */
enum { FRAME_W_MAX = 1280, FRAME_H_MAX = 800 };
static int drawn_share(ModelScene *m, const Orbit *o, int w, int h)
{
    static uint8_t big[FRAME_W_MAX * FRAME_H_MAX * 4];
    CHECK(model_scene_render(m, o, w, h, NULL, big));
    int x0 = w, y0 = h, x1 = -1, y1 = -1;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
            if (big[4 * ((size_t)y * w + x) + 3] != 0) {
                if (x < x0) x0 = x;
                if (x > x1) x1 = x;
                if (y < y0) y0 = y;
                if (y > y1) y1 = y;
            }
    if (x1 < 0) return 0;
    const int by_w = 100 * (x1 - x0 + 1) / w, by_h = 100 * (y1 - y0 + 1) / h;
    return by_w > by_h ? by_w : by_h;
}

static void check_framed(ModelScene *m, const char *what)
{
    static const int SIZES[][2] = { { 640, 200 }, { 1230, 520 }, { 300, 600 }, { 500, 500 } };
    for (size_t i = 0; i < sizeof SIZES / sizeof SIZES[0]; i++) {
        const int w = SIZES[i][0], h = SIZES[i][1];
        Orbit o;
        orbit_init(&o, model_scene_radius(m));
        const int before = drawn_share(m, &o, w, h);
        CHECK(model_scene_frame(m, &o, w, h, 80));
        const int after = drawn_share(m, &o, w, h);
        if (after < 70 || after > 80 || (after < before && before <= 80)) fprintf(stderr, "frame %s %dx%d: %d%% before, %d%% after\n", what, w, h, before, after);
        CHECK(after >= 70 && after <= 80);   /* as large as 80 % lets it be (a car off the middle of the picture is cut by the edge sooner) */
        CHECK(after >= before || before > 80);
        CHECK(o.dist_home == o.dist && o.dist >= o.dist_min && o.dist <= o.dist_max);
        orbit_home(&o);
        CHECK(o.dist == o.dist_home);   /* Home comes back to the framed distance */
    }
    Orbit o;
    orbit_init(&o, model_scene_radius(m));
    CHECK(!model_scene_frame(m, &o, 640, 200, 0) && !model_scene_frame(m, &o, 640, 200, 101) && !model_scene_frame(m, &o, 1, 200, 80));
}

/* the Model view's picture has the panel's shape (model_view_frame_size): the car framed in a small picture of that shape is whole, away from every edge, in the larger one the panel draws, at the home camera,
 * Front and Side, in a wide panel and in a tall one */
static void check_edges_clear(ModelScene *m, const char *what)
{
    static const int SHAPES[][2] = { { 320, 100 }, { 150, 240 }, { 240, 180 } };   /* wide, tall, the game's 4:3 */
    static const OrbitView VIEWS[] = { ORBIT_FRONT, ORBIT_SIDE };
    for (size_t i = 0; i < sizeof SHAPES / sizeof SHAPES[0]; i++)
        for (size_t v = 0; v < 3; v++) {
            const int fw = SHAPES[i][0], fh = SHAPES[i][1], w = 2 * fw, h = 2 * fh;
            Orbit o;
            orbit_init(&o, model_scene_radius(m));
            if (v > 0) orbit_view(&o, VIEWS[v - 1]);
            CHECK(model_scene_frame(m, &o, fw, fh, 80));
            static uint8_t pic[FRAME_W_MAX * FRAME_H_MAX * 4];
            CHECK(model_scene_render(m, &o, w, h, NULL, pic));
            int drawn = 0, edge = 0;
            for (int y = 0; y < h; y++)
                for (int x = 0; x < w; x++) {
                    if (pic[4 * ((size_t)y * w + x) + 3] == 0) continue;
                    drawn++;
                    if (x == 0 || y == 0 || x == w - 1 || y == h - 1) edge++;
                }
            if (drawn == 0 || edge != 0) fprintf(stderr, "edges %s %dx%d view %zu: %d drawn, %d on the edge\n", what, w, h, v, drawn, edge);
            CHECK(drawn > 0 && edge == 0);
        }
}

static void test_the_car_is_framed(void)
{
    char masks[400];
    snprintf(masks, sizeof masks, "%s/masks", base);
    ModelScene *m = open_cfm("FRAMED", 0, masks);
    CHECK(m != NULL);
    if (m == NULL) return;
    check_framed(m, "the synthetic car");
    check_edges_clear(m, "the synthetic car");
    model_scene_close(m);
}

/* the same on every car of the CD (skipped without original/): the 911, the other racers, the traffic cars and the police car */
static void test_the_cds_cars_are_framed(void)
{
    char dir[600];
    const int nd = snprintf(dir, sizeof dir, "%s/original/SIMDATA/CARFAMS", TNFS_SOURCE_DIR);
    CHECK(nd > 0 && (size_t)nd < sizeof dir);
    DIR *d = opendir(dir);
    if (d == NULL) return;
    int cars = 0;
    for (struct dirent *e; (e = readdir(d)) != NULL;) {
        const size_t len = strlen(e->d_name);
        if (len < 5 || len > 40 || strcasecmp(e->d_name + len - 4, ".CFM") != 0) continue;
        char path[700], why[200] = "";
        CHECK(snprintf(path, sizeof path, "%s/%s", dir, e->d_name) < (int)sizeof path);
        ModelScene *m = model_scene_open(path, why, sizeof why);
        if (m == NULL) continue;   /* not a car the Model opens */
        check_framed(m, e->d_name);
        model_scene_close(m);
        cars++;
    }
    closedir(d);
    fprintf(stderr, "B2: %d CD cars framed\n", cars);
    CHECK(cars >= 19);
}

/* BYTES-595: the lids Studio's rows draw are on the car as they are changed; the face under the mouse and its outline, for marking them */
static void test_drawn_pop_up_lids(void)
{
    size_t len = 0;
    uint8_t *cfm = make_cfm(&len);
    CHECK(cfm != NULL);
    if (cfm == NULL) return;
    char path[320], why[200] = "";
    snprintf(path, sizeof path, "%s/lids.cfm", base);
    CHECK(write_file(path, cfm, len));
    free(cfm);
    ModelScene *m = model_scene_open(path, why, sizeof why);
    CHECK(m != NULL);
    if (m == NULL) return;
    static uint8_t own[4 * W * H], now[4 * W * H];
    Orbit o;
    orbit_init(&o, model_scene_radius(m));
    CarNightState down = { 0 }, up = { 0 };
    up.raised = 1;
    orbit_view(&o, ORBIT_SIDE);
    CHECK(model_scene_render(m, &o, W, H, &up, own));
    const CarPopup popup = { .angle = 45, .hinge = 0, .count = 1, .face = { 4 } }, none = { .angle = 45, .count = 1, .face = { 99 } };
    CHECK_EQ_INT(model_scene_popup(m, &popup, why, sizeof why), 1);
    CHECK_EQ_INT(model_scene_popup(m, &popup, why, sizeof why), 0);   /* asked again: nothing to do */
    CHECK(model_scene_render(m, &o, W, H, &up, now));
    CHECK(memcmp(own, now, sizeof own) != 0);
    CHECK_EQ_INT(model_scene_popup(m, &none, why, sizeof why), -1);   /* a face that is not there: said why, the car stays as it was */
    CHECK(strstr(why, "face 99") != NULL);
    static uint8_t still[4 * W * H];
    CHECK(model_scene_render(m, &o, W, H, &up, still));
    CHECK(memcmp(now, still, sizeof now) == 0);
    /* a lid placed inside the face, then moved: each is another car, and so is another lamp */
    CarPopup lid = { .angle = 45, .count = 1, .face = { 4 }, .has_box = 1, .box = { 20, 80, 20, 80 } };
    CHECK_EQ_INT(model_scene_popup(m, &lid, why, sizeof why), 1);
    CHECK_EQ_INT(model_scene_popup(m, &lid, why, sizeof why), 0);
    lid.box[1] = 60;
    CHECK_EQ_INT(model_scene_popup(m, &lid, why, sizeof why), 1);
    snprintf(lid.lamp_name, sizeof lid.lamp_name, "lamp");
    CHECK_EQ_INT(model_scene_popup(m, &lid, why, sizeof why), 1);
    lid.lamp[2] = 8;
    CHECK_EQ_INT(model_scene_popup(m, &lid, why, sizeof why), 1);
    CHECK_EQ_INT(model_scene_popup(m, &popup, why, sizeof why), 1);   /* the whole face again */
    orbit_view(&o, ORBIT_TOP);
    CHECK(model_scene_render(m, &o, W, H, &down, now));
    CHECK_EQ_INT(model_scene_pick(m, W / 2, H / 2), 4);
    CHECK_EQ_INT(model_scene_pick(m, 0, 0), -1);
    int32_t xy[8] = { 0 };
    CHECK_EQ_INT(model_scene_face(m, 4, xy), 4);
    CHECK((xy[0] + xy[2] + xy[4] + xy[6]) / 4 > W / 2 - 20 && (xy[0] + xy[2] + xy[4] + xy[6]) / 4 < W / 2 + 20);
    CHECK_EQ_INT(model_scene_face(m, 6, xy), 0);   /* the box has faces 0 to 5 */
    CHECK_EQ_INT(model_scene_popup(m, NULL, why, sizeof why), 1);
    orbit_view(&o, ORBIT_SIDE);
    CHECK(model_scene_render(m, &o, W, H, &up, now));
    CHECK(memcmp(own, now, sizeof own) == 0);
    model_scene_close(m);
}

/* «In race»: the car in the colours of a race's screen palette (here one red entry: all of the car is that red), and its own again with none */
static void test_the_race_colours(void)
{
    char dir[400], path[500], why[200] = "";
    snprintf(dir, sizeof dir, "%s/race", base);
    mkdir(dir, 0777);
    size_t len = 0;
    uint8_t *cfm = make_cfm(&len);
    CHECK(cfm != NULL);
    if (cfm == NULL) return;
    snprintf(path, sizeof path, "%s/BOX.CFM", dir);
    CHECK(write_file(path, cfm, len));
    free(cfm);
    ModelScene *m = model_scene_open(path, why, sizeof why);
    CHECK(m != NULL);
    if (m == NULL) return;
    Orbit o;
    orbit_init(&o, model_scene_radius(m));
    const Picture own = picture(m, &o, NULL, NULL);
    CHECK(own.drawn > 0);
    static RaceColours red;
    red.enabled[10] = 1;
    red.bgra[4 * 10 + 2] = 200;
    model_scene_race_colours(m, &red);
    const Picture in_race = picture(m, &o, NULL, NULL);
    int red_ones = 0, others = 0;
    for (int i = 0; i < W * H; i++) {
        const uint8_t *px = rgba + 4 * i;
        if (px[3] == 0) continue;
        if (px[0] == 200 && px[1] == 0 && px[2] == 0) red_ones++;
        else others += !(px[1] >= 250 && px[0] < 200);   /* the box's row of brake lamp (entry 0xfe) is a special entry: not a colour of the car's */
    }
    CHECK(red_ones > in_race.drawn / 2);
    CHECK_EQ_INT(others, 0);
    CHECK_EQ_INT(in_race.drawn, own.drawn);
    model_scene_race_colours(m, NULL);
    CHECK(picture(m, &o, NULL, NULL).hash == own.hash);
    model_scene_close(m);
}
