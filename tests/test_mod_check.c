/* dep59: the install check of a mod's zip (formats/mod_check.h): a good mod passes with its card, kinds and root; every refusal refuses the
 * whole mod and says why (zip-slip names, links, case twins, files the game does not read, bad content, no card); the system's litter is
 * left out; the zip of a folder takes that folder as its root. */
#include "formats/crc32.h"
#include "formats/mod_check.h"
#include "formats/png.h"
#include "test.h"
#include "zip_build.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *const CARD = "id=test-mod\nname=Test Mod\nversion=1.0\nauthor=Tester\n";
static uint8_t buf[1 << 22];
static char why[256];

static int check(const ZbEntry *e, int n, ModCheck *c)
{
    const size_t size = zb_build(e, n, buf, sizeof buf);
    CHECK(size > 0);
    why[0] = '\0';
    const int ok = mod_check_zip(buf, size, c, why, sizeof why);
    if (!ok) CHECK(why[0] != '\0');   /* a refusal always says why */
    return ok;
}

/* a 2 x 2 PNG, `w` x `h` when asked */
static ZbEntry png_entry(const char *name, int w, int h, uint8_t **keep)
{
    static uint8_t px[1024 * 1024];
    uint8_t pal[768] = { 0 };
    size_t len = 0;
    *keep = NULL;
    CHECK_EQ_INT(png_write_indexed(px, w, h, pal, keep, &len), PNG_OK);
    ZbEntry e = { name, *keep, (uint32_t)len, 0, 0, 0, 0, 3, 0100644u << 16 };
    return e;
}

static void test_a_good_mod(void)
{
    uint8_t *png = NULL, *preview = NULL;
    ZbEntry e[] = {
        zb_text("mod.ini", CARD),
        zb_text("track_light/CY1N.txt", "track CY1 N\n"),
        zb_text("track/", ""),
        png_entry("car_masks/NSX/body_mask.png", 2, 2, &png),
        png_entry("preview.png", 512, 256, &preview),
        zb_text("README.md", "# Test\n"),
        zb_text("__MACOSX/._mod.ini", "junk"),
        zb_text("sounds/.DS_Store", "junk"),
    };
    ModCheck c;
    CHECK_EQ_INT(check(e, (int)(sizeof e / sizeof e[0]), &c), 1);
    CHECK(strcmp(c.info.id, "test-mod") == 0 && strcmp(c.info.version, "1.0") == 0);
    CHECK_EQ_INT((int)c.entry_count, 5);   /* the card, the light, the mask, the preview and the README; the folder entry and the litter not */
    CHECK_EQ_INT((int)c.kinds[MOD_KIND_TEXT], 1);
    CHECK_EQ_INT((int)c.kinds[MOD_KIND_PNG], 2);
    CHECK_EQ_INT((int)c.kinds[MOD_KIND_CARD], 1);
    CHECK_EQ_INT((int)c.kinds[MOD_KIND_DOC], 1);
    CHECK_EQ_INT(c.has_preview, 1);
    CHECK(c.root[0] == '\0');
    static const struct { size_t index; const char *path; } WANT[] = {
        { 0, "mod.ini" }, { 1, "track_light/CY1N.txt" }, { 3, "car_masks/NSX/body_mask.png" }, { 4, "preview.png" }, { 5, "README.md" },
    };
    for (size_t i = 0; i < 5; i++) CHECK(c.entries[i].index == WANT[i].index && strcmp(c.entries[i].path, WANT[i].path) == 0);
    mod_check_free(&c);
    CHECK(c.entries == NULL && c.entry_count == 0);
    free(png), free(preview);
}

static void test_the_zip_of_a_folder(void)
{
    ZbEntry e[] = { zb_text("My Mod/", ""), zb_text("My Mod/mod.ini", CARD), zb_text("My Mod/track_light/CY1N.txt", "track CY1\n"),
                    zb_text("__MACOSX/My Mod/._mod.ini", "junk") };
    ModCheck c;
    CHECK_EQ_INT(check(e, 4, &c), 1);
    CHECK(strcmp(c.root, "My Mod/") == 0);
    CHECK_EQ_INT((int)c.entry_count, 2);   /* only the card and the track: never the folder's own entry nor the litter */
    CHECK(c.entries[0].index == 1 && strcmp(c.entries[0].path, "mod.ini") == 0);
    CHECK(c.entries[1].index == 2 && strcmp(c.entries[1].path, "track_light/CY1N.txt") == 0);
    mod_check_free(&c);
    ZbEntry two[] = { zb_text("A/mod.ini", CARD), zb_text("B/track_light/CY1N.txt", "track CY1\n") };   /* a file outside the folder */
    CHECK_EQ_INT(check(two, 2, &c), 0);
}

static void test_refusals(void)
{
    static const struct { const char *name, *text; } BAD[] = {
        { "../evil.txt", "x" },                    /* zip-slip */
        { "track/../../evil.txt", "x" },
        { "/etc/evil", "x" },                      /* absolute */
        { "SIMDATA/../../x", "x" },
        { "run.sh", "#!/bin/sh\n" },               /* nothing the game reads */
        { "lib/evil.dylib", "x" },
        { "track_light/sub/CY1N.txt", "x" },       /* not where the game looks */
        { "track_light/CY1N.dat", "x" },
        { "sounds/thunder.wav", "not a wav" },     /* bad content */
        { "car_envmap.png", "not a png" },
        { "track/CY1.txt", "a\0b" },               /* text with a NUL (cut at the NUL by zb_text: see below) */
    };
    ModCheck c;
    for (size_t i = 0; i < sizeof BAD / sizeof BAD[0]; i++) {
        ZbEntry e[2] = { zb_text("mod.ini", CARD), zb_text(BAD[i].name, BAD[i].text) };
        if (i == sizeof BAD / sizeof BAD[0] - 1) e[1].csize = 3;   /* the NUL kept */
        CHECK_EQ_INT(check(e, 2, &c), 0);
    }
    ZbEntry none[] = { zb_text("track/CY1.txt", "track CY1\n") };   /* no card */
    CHECK_EQ_INT(check(none, 1, &c), 0);
    CHECK(strstr(why, "mod.ini") != NULL);
    ZbEntry bad_card[] = { zb_text("mod.ini", "id=Bad Id\nname=x\nversion=1\n") };
    CHECK_EQ_INT(check(bad_card, 1, &c), 0);
    ZbEntry link[] = { zb_text("mod.ini", CARD), zb_text("track/CY1.txt", "/etc/passwd") };
    link[1].ext_attr = 0120777u << 16;
    CHECK_EQ_INT(check(link, 2, &c), 0);
    ZbEntry twins[] = { zb_text("mod.ini", CARD), zb_text("track/CY1.txt", "a"), zb_text("TRACK/cy1.TXT", "b") };
    CHECK_EQ_INT(check(twins, 3, &c), 0);
    uint8_t *big = NULL;
    ZbEntry wide[] = { zb_text("mod.ini", CARD), png_entry("preview.png", 513, 2, &big) };
    CHECK_EQ_INT(check(wide, 2, &c), 0);   /* the preview over its size */
    free(big);
    ZbEntry game[] = { zb_text("mod.ini", CARD), zb_text("SIMDATA/MISC/TR1.TRI", "too short") };
    CHECK_EQ_INT(check(game, 2, &c), 0);   /* the original would not load it */
    CHECK(strstr(why, "TR1.TRI") != NULL);
    CHECK_EQ_INT(mod_check_zip((const uint8_t *)"PK no", 5, &c, why, sizeof why), 0);
}

/* a newer format is what is said, whatever files come with it; and the files of format 2 (files.ini, patches/) are made whole before the check
 * (mod_expand.h), so the check itself does not read them */
/* a refused game file says what is wrong with it, not only that it is wrong: the reason is what was found, whole */
static void test_a_bad_game_file_says_what_is_wrong(void)
{
    static const char *const NAMES[] = { "SIMDATA/ETRACKFM/TR1_001.FAM", "SIMDATA/GTRACKFM/TR1_001.FAM" };
    for (int i = 0; i < 2; i++) {
        ZbEntry game[] = { zb_text("mod.ini", CARD), zb_text(NAMES[i], "too short") };
        ModCheck c;
        CHECK_EQ_INT(check(game, 2, &c), 0);
        char start[96];
        snprintf(start, sizeof start, "%s is not valid for the game: ", NAMES[i]);
        CHECK(strncmp(why, start, strlen(start)) == 0 && strstr(why + strlen(start), " (FILE.READABLE)") > why + strlen(start));
    }
}

static void test_a_newer_format_is_refused(void)
{
    ModCheck c;
    ZbEntry newer[] = { zb_text("mod.ini", "id=test-mod\nname=Test Mod\nversion=1.0\nformat=3\n"), zb_text("later.bin", "x") };
    CHECK_EQ_INT(check(newer, 2, &c), 0);
    CHECK(strcmp(why, "This mod uses format 3; this game reads up to 2. Update the game.") == 0);
    ZbEntry folder[] = { zb_text("My Mod/mod.ini", "id=test-mod\nname=Test Mod\nversion=1.0\nformat=3\n"), zb_text("My Mod/later/a.bin", "x") };
    CHECK_EQ_INT(check(folder, 2, &c), 0);
    CHECK(strstr(why, "format 3") != NULL);
    ZbEntry unnamed[] = { zb_text("mod.ini", CARD), zb_text("files.ini", "x\n") };   /* a game without format= refuses these by their kind */
    CHECK_EQ_INT(check(unnamed, 2, &c), 0);
    CHECK(strstr(why, "files.ini") != NULL);
    ZbEntry patch[] = { zb_text("mod.ini", CARD), zb_text("patches/a.sdp", "SDP1") };
    CHECK_EQ_INT(check(patch, 2, &c), 0);
    CHECK(strstr(why, "patches/a.sdp") != NULL);
}

static void test_kinds(void)
{
    CHECK_EQ_INT(mod_file_kind("SIMDATA/MISC/TR1.TRI"), MOD_KIND_GAME);
    CHECK_EQ_INT(mod_file_kind("simdata/misc/tr1.tri"), MOD_KIND_GAME);   /* the overlay finds either case */
    CHECK_EQ_INT(mod_file_kind("FRONTEND/ART/CONTROL/CITY.QFS"), MOD_KIND_GAME);
    CHECK_EQ_INT(mod_file_kind("SIMDATA"), MOD_KIND_NONE);
    CHECK_EQ_INT(mod_file_kind("track_light/CY1N.txt"), MOD_KIND_TEXT);
    CHECK_EQ_INT(mod_file_kind("car_pipes/TSupra.txt"), MOD_KIND_TEXT);   /* a car's exhaust pipes */
    CHECK_EQ_INT(mod_file_kind("car_popup/TSupra.txt"), MOD_KIND_TEXT);   /* a car's drawn pop-up headlights */
    CHECK_EQ_INT(mod_file_kind("dash_masks/NSX/dash_color.png"), MOD_KIND_PNG);
    CHECK_EQ_INT(mod_file_kind("track_masks/CY1/slot_03.png"), MOD_KIND_PNG);
    CHECK_EQ_INT(mod_file_kind("car_masks/NSX/body_mask.txt"), MOD_KIND_NONE);
    CHECK_EQ_INT(mod_file_kind("sounds/rain_puddle_3.wav"), MOD_KIND_WAV);
    CHECK_EQ_INT(mod_file_kind("LICENSE"), MOD_KIND_DOC);
    CHECK_EQ_INT(mod_file_kind("readme.txt"), MOD_KIND_DOC);
    CHECK_EQ_INT(mod_file_kind("Thumbs.db"), MOD_KIND_SKIP);
    CHECK_EQ_INT(mod_file_kind("notes.txt"), MOD_KIND_NONE);
}

/* the PNG `src` (from png_write_indexed) with its header saying `w` x `h`, its CRC made right: what a bomb's header looks like */
static uint8_t *png_claiming(const uint8_t *src, size_t len, uint32_t w, uint32_t h)
{
    uint8_t *p = malloc(len);
    memcpy(p, src, len);
    for (int i = 0; i < 4; i++) p[16 + i] = (uint8_t)(w >> (24 - 8 * i)), p[20 + i] = (uint8_t)(h >> (24 - 8 * i));
    const uint32_t crc = crc32_update(0, p + 12, 17);
    for (int i = 0; i < 4; i++) p[29 + i] = (uint8_t)(crc >> (24 - 8 * i));
    return p;
}

/* a 2 x 2 indexed PNG whose IDAT (one stored block) inflates to `raw` zero bytes: its rows are 6 */
static uint8_t *png_inflating_to(uint32_t raw, size_t *len)
{
    uint8_t *p = calloc(8 + 25 + 12 + 3 + 12 + 2 + 5 + raw + 4 + 12, 1);
    static const uint8_t sig[8] = { 0x89, 'P', 'N', 'G', 0x0d, 0x0a, 0x1a, 0x0a };
    memcpy(p, sig, 8);
    size_t at = 8;
    const struct { const char *type; uint32_t n; } CHUNKS[4] = { { "IHDR", 13 }, { "PLTE", 3 }, { "IDAT", 2 + 5 + raw + 4 }, { "IEND", 0 } };
    for (int c = 0; c < 4; c++) {
        uint8_t *q = p + at, *body = q + 8;
        for (int i = 0; i < 4; i++) q[i] = (uint8_t)(CHUNKS[c].n >> (24 - 8 * i));
        memcpy(q + 4, CHUNKS[c].type, 4);
        if (c == 0) body[3] = 2, body[7] = 2, body[8] = 8, body[9] = 3;   /* 2 x 2, 8-bit, indexed */
        if (c == 2) {   /* zlib, a final stored block of `raw` zeros, Adler-32: a = 1, b = raw */
            body[0] = 0x78, body[1] = 0x01, body[2] = 1;
            body[3] = (uint8_t)raw, body[4] = (uint8_t)(raw >> 8), body[5] = (uint8_t)~raw, body[6] = (uint8_t)(~raw >> 8);
            uint8_t *adler = body + 7 + raw;
            adler[0] = (uint8_t)(raw >> 8), adler[1] = (uint8_t)raw, adler[2] = 0, adler[3] = 1;
        }
        const uint32_t crc = crc32_update(0, q + 4, 4 + CHUNKS[c].n);
        for (int i = 0; i < 4; i++) body[CHUNKS[c].n + i] = (uint8_t)(crc >> (24 - 8 * i));
        at += 12 + CHUNKS[c].n;
    }
    *len = at;
    return p;
}

/* a picture whose data runs past its rows (an odd encoder, or a bomb) is refused, and the reason says so: the author re-saves it */
static void test_picture_data_past_the_rows(void)
{
    ModCheck c;
    for (uint32_t raw = 6; raw <= 7; raw++) {
        size_t len = 0;
        uint8_t *png = png_inflating_to(raw, &len);
        ZbEntry e[2] = { zb_text("mod.ini", CARD), { "car_masks/NSX/body_mask.png", png, (uint32_t)len, 0, 0, 0, 0, 3, 0100644u << 16 } };
        const int ok = check(e, 2, &c);
        CHECK_EQ_INT(ok, raw == 6);
        if (ok) mod_check_free(&c);
        else CHECK(strstr(why, "body_mask.png is not a readable PNG (png: data past the image rows") != NULL);
        free(png);
    }
}

/* review of 4977a5c5, 1: a picture's size is read from its header and refused before it is unpacked: the preview over 512 x 256, any
 * other over MOD_PNG_MAX_SIDE a side, and all of them together over MOD_PNG_MAX_PIXELS */
static void test_pictures_are_measured_before_they_are_read(void)
{
    uint8_t *small = NULL;
    ZbEntry s = png_entry("x", 2, 2, &small);
    ModCheck c;
    static const struct { const char *name; uint32_t w, h; } HUGE[] = {
        { "preview.png", 16384, 16384 }, { "car_envmap.png", 16384, 16384 }, { "car_masks/NSX/body_mask.png", 16384, 16384 },
        { "track_masks/CY1/slot_03.png", MOD_PNG_MAX_SIDE + 1, 1 }, { "dash_masks/NSX/dash_color.png", 1, MOD_PNG_MAX_SIDE + 1 },
    };
    for (size_t i = 0; i < sizeof HUGE / sizeof HUGE[0]; i++) {
        uint8_t *bomb = png_claiming(s.data, s.csize, HUGE[i].w, HUGE[i].h);
        ZbEntry e[2] = { zb_text("mod.ini", CARD), { HUGE[i].name, bomb, s.csize, 0, 0, 0, 0, 3, 0100644u << 16 } };
        CHECK_EQ_INT(check(e, 2, &c), 0);
        CHECK(strstr(why, "larger than") != NULL);   /* refused by its header, not as a picture that would not read */
        free(bomb);
    }
    uint8_t *edge = NULL;   /* a real picture at the side's limit passes */
    ZbEntry at_limit[2] = { zb_text("mod.ini", CARD), png_entry("car_masks/NSX/body_mask.png", MOD_PNG_MAX_SIDE, 2, &edge) };
    CHECK_EQ_INT(check(at_limit, 2, &c), 1);
    mod_check_free(&c);
    free(edge);
    enum { N = MOD_PNG_MAX_PIXELS / (MOD_PNG_MAX_SIDE * MOD_PNG_MAX_SIDE) + 1 };   /* headers at the side's limit, more than the total */
    uint8_t *tile = png_claiming(s.data, s.csize, MOD_PNG_MAX_SIDE, MOD_PNG_MAX_SIDE);
    static char names[N][40];
    ZbEntry many[N + 1];
    many[0] = zb_text("mod.ini", CARD);
    for (int i = 0; i < N; i++) {
        snprintf(names[i], sizeof names[i], "car_masks/C%02d/body_mask.png", i);
        ZbEntry e = { names[i], tile, s.csize, 0, 0, 0, 0, 3, 0100644u << 16 };
        many[i + 1] = e;
    }
    CHECK_EQ_INT(check(many, N + 1, &c), 0);
    CHECK(strstr(why, "add up") != NULL);   /* measured all before any is read */
    free(tile);
    free(small);
}

/* a car's wide dash (dash_wide/<stem>*): its pictures are 1344 x 576, nothing else; only its own car's names */
static void test_wide_dash_art(void)
{
    static const char *const OK[] = { "dash_wide/F40.png", "DASH_WIDE/f40_body.png", "dash_wide/F40_wiper.png", "dash_wide/F40_wiper4.png",
                                      "dash_wide/F40.txt", "dash_wide/F40_mask.png",
                                      "dash_wide/F40_wiper_side.png", "dash_wide/F40_wiper_top.png" };
    for (size_t i = 0; i < sizeof OK / sizeof OK[0]; i++) {
        CHECK_EQ_INT(mod_file_rule(MOD_TYPE_CAR, "F40", OK[i]), MOD_FILE_OK);
        CHECK(mod_file_of_piece(MOD_TYPE_CAR, "F40", OK[i]));
        CHECK_EQ_INT(mod_file_rule(MOD_TYPE_TWEAK, "", OK[i]), MOD_FILE_OK);
    }
    static const char *const BAD[] = { "dash_wide/DVIPER.png", "dash_wide/F400.png", "dash_wide/F40_other.png", "dash_wide/F40_wiper5.png",
                                       "dash_wide/F40_body.txt", "dash_wide/F40/F40.png" };
    for (size_t i = 0; i < sizeof BAD / sizeof BAD[0]; i++) {
        CHECK_EQ_INT(mod_file_rule(MOD_TYPE_CAR, "F40", BAD[i]), MOD_FILE_FOREIGN);
        CHECK(!mod_file_of_piece(MOD_TYPE_CAR, "F40", BAD[i]));
    }
    ModCheck c;
    uint8_t *png = NULL, *small = NULL;
    ZbEntry good[] = { zb_text("mod.ini", CARD), png_entry("dash_wide/F40.png", 1344, 576, &png), zb_text("dash_wide/F40.txt", "mirror=1 2 3\n") };
    CHECK_EQ_INT(check(good, 3, &c), 1);
    mod_check_free(&c);
    ZbEntry bad[] = { zb_text("mod.ini", CARD), png_entry("dash_wide/F40.png", 640, 480, &small) };
    CHECK_EQ_INT(check(bad, 2, &c), 0);
    CHECK(strstr(why, "not 1344 x 576") != NULL);
    uint8_t *arm = NULL, *wide = NULL;   /* the wiper's two drawings are small pictures of their own, at most 1024 x 256 */
    ZbEntry drawn[] = { zb_text("mod.ini", CARD), png_entry("dash_wide/F40_wiper_side.png", 1024, 99, &arm), png_entry("dash_wide/F40_wiper_top.png", 200, 20, &wide) };
    CHECK_EQ_INT(check(drawn, 3, &c), 1);
    mod_check_free(&c);
    free(arm), free(wide);
    arm = NULL;
    ZbEntry huge[] = { zb_text("mod.ini", CARD), png_entry("dash_wide/F40_wiper_side.png", 1025, 99, &arm) };
    CHECK_EQ_INT(check(huge, 2, &c), 0);
    CHECK(strstr(why, "larger than 1024 x 256") != NULL);
    free(arm);
    free(png);
    free(small);
}

/* review of 4977a5c5, 2: a file of the game's tree only in a folder the CD has, with an extension that folder holds there */
static void test_game_files_only_where_the_cd_has_them(void)
{
    static const char *const BAD[] = { "SIMDATA/x.dll", "SIMDATA/MISC/x.dll", "FRONTEND/ART/evil.exe", "SIMDATA/TR1.TRI",
                                       "SIMDATA/NEW/TR1.TRI", "GAMEDATA/CONFIG/x.sav", "FRONTEND/MUSIC/x.QFS", "SIMDATA/MISC/sub/TR1.TRI",
                                       "GAMEDATA/CONFIG/CONFIG.DAT", "GAMEDATA/REPLAY/x.RPL", "gamedata/modem/x.cfg" };   /* the player's own (dep59 step 2) */
    for (size_t i = 0; i < sizeof BAD / sizeof BAD[0]; i++) CHECK_EQ_INT(mod_file_kind(BAD[i]), MOD_KIND_NONE);
    static const char *const GOOD[] = { "SIMDATA/MISC/TR1.TRI", "simdata/misc/tr1.tri", "SIMDATA/MISC/TR1INFO", "SIMDATA/MISC/X.B21",
                                        "SIMDATA/CARSPECS/BY_R&T", "FRONTEND/ART/IART/x.TXT", "FRONTEND/GART/FONTS/a.ffn",
                                        "FRONTEND/MUSIC/x.as4", "SIMDATA/GDASH/x.FMM", "FRONTEND/MOVIE/x.TGV" };
    for (size_t i = 0; i < sizeof GOOD / sizeof GOOD[0]; i++) CHECK_EQ_INT(mod_file_kind(GOOD[i]), MOD_KIND_GAME);
}

/* review of 4977a5c5, 7: a file and a folder of the same name could not both be unpacked */
static void test_a_file_and_a_folder_of_one_name(void)
{
    ModCheck c;
    ZbEntry dir[] = { zb_text("mod.ini", CARD), zb_text("track/CY1.txt", "track CY1\n"), zb_text("TRACK/cy1.txt/", "") };
    CHECK_EQ_INT(check(dir, 3, &c), 0);
    ZbEntry card_dir[] = { zb_text("mod.ini", CARD), zb_text("mod.ini/", "") };
    CHECK_EQ_INT(check(card_dir, 2, &c), 0);
}


/* an installed tweak acts on the original game only: the files named by a piece's stem, and the track light facts that change the race */
static void test_piece_files_and_race_facts(void)
{
    CHECK(mod_file_of_piece(MOD_TYPE_CAR, "F40", "SIMDATA/CARFAMS/F40.CFM") && mod_file_of_piece(MOD_TYPE_CAR, "F40", "simdata/carspecs/f40.pbs"));
    CHECK(mod_file_of_piece(MOD_TYPE_CAR, "F40", "car_masks/F40/body.png") && mod_file_of_piece(MOD_TYPE_CAR, "F40", "dash_masks/F40/dash.png"));
    CHECK(mod_file_of_piece(MOD_TYPE_CAR, "F40", "SIMDATA/DASH/F40DH.FSH") && mod_file_of_piece(MOD_TYPE_CAR, "F40", "simdata/gdash/f40dh.fmm"));
    CHECK(!mod_file_of_piece(MOD_TYPE_CAR, "F40", "SIMDATA/DASH/DVIPERDH.FSH"));
    CHECK_EQ_INT(mod_file_rule(MOD_TYPE_CAR, "F40", "SIMDATA/DASH/F40DH.FSH"), MOD_FILE_OK);
    CHECK_EQ_INT(mod_file_rule(MOD_TYPE_CAR, "F40", "SIMDATA/GDASH/F40DH.FMM"), MOD_FILE_OK);
    CHECK_EQ_INT(mod_file_rule(MOD_TYPE_CAR, "F40", "SIMDATA/DASH/F40DL.FSH"), MOD_FILE_FOREIGN);   /* the port draws the 640x480 one only */
    CHECK_EQ_INT(mod_file_rule(MOD_TYPE_CAR, "F40", "SIMDATA/DASH/DVIPERDH.FSH"), MOD_FILE_FOREIGN);
    CHECK(!mod_file_of_piece(MOD_TYPE_CAR, "F40", "SIMDATA/CARFAMS/DVIPER.CFM") && !mod_file_of_piece(MOD_TYPE_CAR, "F40", "car_envmap.png"));   /* another car's, a shared one */
    CHECK(!mod_file_of_piece(MOD_TYPE_CAR, "F40", "mod.ini") && !mod_file_of_piece(MOD_TYPE_CAR, "", "SIMDATA/CARFAMS/.CFM") && !mod_file_of_piece(MOD_TYPE_TWEAK, "F40", "SIMDATA/CARFAMS/F40.CFM"));
    CHECK(mod_file_of_piece(MOD_TYPE_TRACK, "XTRK", "track_light/XTRK1.txt") && mod_file_of_piece(MOD_TYPE_TRACK, "XTRK", "SIMDATA/MISC/XTRK1.TRI"));
    CHECK(!mod_file_of_piece(MOD_TYPE_TRACK, "XTRK", "track_light/TR1B.txt") && !mod_file_of_piece(MOD_TYPE_TRACK, "XTRK", "preview.png"));
    CHECK(!mod_track_light_changes_race("", 0));
    CHECK(mod_track_light_changes_race("tunnel 1 2\n", 11) && mod_track_light_changes_race("track TR1 B\n  \tsnow 1\n", 22));
    CHECK(mod_track_light_changes_race("snow_map 1 2", 12) && mod_track_light_changes_race("a\r\ntunnel 5 6 lit", 17));
    CHECK(!mod_track_light_changes_race("# tunnel 1 2\n", 13) && !mod_track_light_changes_race("tunnel_look 100\ntunnel_lamp 50\ntunnel_tone 80\nsnowy\n", 49));
    CHECK(!mod_track_light_changes_race("track TR1 B\nbrightness 1 5 80\nsun 90\nlamp 10 50\nrows 1\n", 53));
}

/* dep59 step 2: what each kind of piece may carry (mod_file_rule) */
static void test_rules(void)
{
    static const char *const TWEAK_OK[] = { "track_light/CY1N.txt", "car_masks/DVIPER/topv_mask.png", "FRONTEND/ART/CONTROL/RX71.QFS",
                                            "SIMDATA/SOUNDBNK/VIPERSW.BNK", "SIMDATA/DASH/DVIPERDH.FSH", "mod.ini", "preview.png", "README.md",
                                            "SIMDATA/MISC/TR1INFO", "simdata/misc/cy1info", "SIMDATA/CARFAMS/DVIPER.CFM", "SIMDATA/CARFAMS/TRAFFC.CFM", "SIMDATA/ETRACKFM/TR1_001.FAM" };
    for (size_t i = 0; i < sizeof TWEAK_OK / sizeof TWEAK_OK[0]; i++) CHECK_EQ_INT(mod_file_rule(MOD_TYPE_TWEAK, "", TWEAK_OK[i]), MOD_FILE_OK);
    static const char *const TWEAK_RACE[] = { "SIMDATA/MISC/TR1.TRI", "simdata/misc/tr1.tri", "SIMDATA/CARSPECS/DVIPER.PBS",
                                              "SIMDATA/CARFAMS/DVIPER.PDN", "track/CY1.txt", "TRACK/cy1.TXT",
                                              "SIMDATA/MISC/X.B21", "SIMDATA/MISC/TR1.FSB", "SIMDATA/MISC/TR1.MMB", "SIMDATA/CARSPECS/BY_R&T",
                                              /* a traffic or police car's model: its PDN has no size, so the collision takes the model's */
                                              "SIMDATA/CARFAMS/WAGON.CFM", "simdata/carfams/pickup.cfm", "SIMDATA/CARFAMS/AXXESS.CFM", "SIMDATA/CARFAMS/COPMUST.CFM" };
    for (size_t i = 0; i < sizeof TWEAK_RACE / sizeof TWEAK_RACE[0]; i++) CHECK_EQ_INT(mod_file_rule(MOD_TYPE_TWEAK, "", TWEAK_RACE[i]), MOD_FILE_RACE);
    static const char *const CAR_OK[] = { "SIMDATA/CARFAMS/F40.CFM", "simdata/carfams/f40.pdn", "SIMDATA/CARSPECS/F40.PBS",
                                          "car_masks/F40/topv_mask.png", "dash_masks/f40/dash_color.png", "preview.png", "mod.ini", "LICENSE" };
    for (size_t i = 0; i < sizeof CAR_OK / sizeof CAR_OK[0]; i++) CHECK_EQ_INT(mod_file_rule(MOD_TYPE_CAR, "F40", CAR_OK[i]), MOD_FILE_OK);
    static const char *const CAR_FOREIGN[] = { "SIMDATA/CARFAMS/DVIPER.CFM", "track_light/CY1N.txt", "car_masks/DVIPER/x_mask.png",
                                               "SIMDATA/CARSPECS/F400.PBS", "SIMDATA/CARFAMS/F40.FSH", "car_masks/F40.png" };
    for (size_t i = 0; i < sizeof CAR_FOREIGN / sizeof CAR_FOREIGN[0]; i++) CHECK_EQ_INT(mod_file_rule(MOD_TYPE_CAR, "F40", CAR_FOREIGN[i]), MOD_FILE_FOREIGN);
    CHECK_EQ_INT(mod_file_rule(MOD_TYPE_CAR, "", "SIMDATA/CARFAMS/.CFM"), MOD_FILE_FOREIGN);   /* no stem: none of its files is its own */
    CHECK_EQ_INT(mod_file_rule(MOD_TYPE_TRACK, "X", "mod.ini"), MOD_FILE_OK);
    /* dep59 step 5: a track piece's own files (track_piece_owns), nothing of another track, a car or the CD's tracks */
    static const char *const TRACK_OK[] = { "SIMDATA/MISC/XTRK1.TRI", "simdata/misc/xtrk2info", "SIMDATA/ETRACKFM/XTRK3_001.FAM",
                                            "SIMDATA/NTRACKFM/XTRK1_R01.FAM", "track/XTRK1.txt", "track_masks/XTRK2/lamp.png", "preview.png", "README.md" };
    for (size_t i = 0; i < sizeof TRACK_OK / sizeof TRACK_OK[0]; i++) CHECK_EQ_INT(mod_file_rule(MOD_TYPE_TRACK, "XTRK", TRACK_OK[i]), MOD_FILE_OK);
    static const char *const TRACK_FOREIGN[] = { "SIMDATA/MISC/CY1.TRI", "SIMDATA/MISC/XTRK4.TRI", "SIMDATA/CARFAMS/XTRK1.CFM", "track/CY1.txt",
                                                 "car_masks/XTRK1/x.png", "sounds/x.wav" };
    for (size_t i = 0; i < sizeof TRACK_FOREIGN / sizeof TRACK_FOREIGN[0]; i++)
        CHECK_EQ_INT(mod_file_rule(MOD_TYPE_TRACK, "XTRK", TRACK_FOREIGN[i]), MOD_FILE_FOREIGN);
    CHECK_EQ_INT(mod_file_rule(MOD_TYPE_TRACK, "", "SIMDATA/MISC/1.TRI"), MOD_FILE_FOREIGN);   /* no stem: none is its own */
    /* dep59 step 5, T7e: a track piece's card (Control Central's track slot, the page's box), at its root, in lower case, and no other picture */
    CHECK_EQ_INT(mod_file_rule(MOD_TYPE_TRACK, "XTRK", "card.png"), MOD_FILE_OK);
    CHECK_EQ_INT(mod_file_rule(MOD_TYPE_TRACK, "XTRK", "CARD.PNG"), MOD_FILE_FOREIGN);
    CHECK_EQ_INT(mod_file_rule(MOD_TYPE_TRACK, "XTRK", "pics/card.png"), MOD_FILE_FOREIGN);
    CHECK_EQ_INT(mod_file_rule(MOD_TYPE_TRACK, "XTRK", "rival.png"), MOD_FILE_FOREIGN);
    CHECK_EQ_INT(mod_file_rule(MOD_TYPE_TRACK, "XTRK", "gallery.png"), MOD_FILE_FOREIGN);
    CHECK_EQ_INT(mod_file_kind("GAMEDATA/CONFIG/CONFIG.DAT"), MOD_KIND_NONE);
    /* dep59 step 3: a car piece's card.png (Control Central's picture), at its root only, and only in a car */
    CHECK_EQ_INT(mod_file_kind("card.png"), MOD_KIND_PNG);
    CHECK_EQ_INT(mod_file_rule(MOD_TYPE_CAR, "F40", "card.png"), MOD_FILE_OK);
    CHECK_EQ_INT(mod_file_rule(MOD_TYPE_CAR, "F40", "CARD.PNG"), MOD_FILE_FOREIGN);   /* Task 4: by its name in lower case, as the game reads it */
    CHECK_EQ_INT(mod_file_rule(MOD_TYPE_CAR, "F40", "pics/card.png"), MOD_FILE_FOREIGN);
    CHECK_EQ_INT(mod_file_rule(MOD_TYPE_TWEAK, "", "card.png"), MOD_FILE_FOREIGN);
    /* Task 4: rival.png, gallery.png and the skins' PNGs too: a car's alone (their names and sizes are car_piece_check's) */
    static const char *const PICTURES[] = { "rival.png", "gallery.png", "skins/race/topv.png", "skins/race/topv_lo_mask.png", "skins/Bad/x.png" };   /* Bad: PIECE.SKIN's */
    for (size_t i = 0; i < sizeof PICTURES / sizeof PICTURES[0]; i++) {
        CHECK_EQ_INT(mod_file_kind(PICTURES[i]), MOD_KIND_PNG);
        CHECK_EQ_INT(mod_file_rule(MOD_TYPE_CAR, "F40", PICTURES[i]), MOD_FILE_OK);
        CHECK_EQ_INT(mod_file_rule(MOD_TYPE_TWEAK, "", PICTURES[i]), MOD_FILE_FOREIGN);
    }
    static const char *const ENGINES[] = { "engine.wav", "engine_off.wav", "shift.wav" };   /* port (piece 2): a car piece's own engine and gear click */
    for (size_t i = 0; i < sizeof ENGINES / sizeof ENGINES[0]; i++) {
        CHECK_EQ_INT(mod_file_kind(ENGINES[i]), MOD_KIND_WAV);
        CHECK_EQ_INT(mod_file_rule(MOD_TYPE_CAR, "F40", ENGINES[i]), MOD_FILE_OK);
        CHECK_EQ_INT(mod_file_rule(MOD_TYPE_TWEAK, "", ENGINES[i]), MOD_FILE_FOREIGN);
        CHECK_EQ_INT(mod_file_rule(MOD_TYPE_TRACK, "XTRK", ENGINES[i]), MOD_FILE_FOREIGN);
    }
    CHECK_EQ_INT(mod_file_kind("horn.wav"), MOD_KIND_NONE);
    CHECK_EQ_INT(mod_file_rule(MOD_TYPE_CAR, "F40", "ENGINE.WAV"), MOD_FILE_FOREIGN);   /* by its name in lower case, as the game reads it */
    CHECK_EQ_INT(mod_file_kind("skins/race/readme.txt"), MOD_KIND_NONE);
    CHECK_EQ_INT(mod_file_kind("skins/topv.png"), MOD_KIND_NONE);
    CHECK_EQ_INT(mod_file_kind("skins/a/b/topv.png"), MOD_KIND_NONE);
    CHECK_EQ_INT(mod_file_kind("skins//topv.png"), MOD_KIND_NONE);
    CHECK_EQ_INT(mod_file_rule(MOD_TYPE_CAR, "F40", "SKINS/race/topv.png"), MOD_FILE_FOREIGN);   /* the security review of Task 4: no case past the checks */
    CHECK_EQ_INT(mod_file_rule(MOD_TYPE_CAR, "F40", "Rival.png"), MOD_FILE_FOREIGN);
    CHECK_EQ_INT(mod_file_rule(MOD_TYPE_CAR, "F40", "skins/race/topv.PNG"), MOD_FILE_FOREIGN);
}

static const char CAR_CARD[] = "id=test-car\nname=Test Car\nversion=0.1\ntype=car\nstem=TESTCAR\nsound_from=viper\n";

/* the Viper's file `rel` from the CD (NULL without it) */
static uint8_t *read_cd(const char *rel, size_t *size)
{
    char path[512];
    snprintf(path, sizeof path, "%s/original/%s", TNFS_SOURCE_DIR, rel);
    FILE *f = fopen(path, "rb");
    if (f == NULL) return NULL;
    fseek(f, 0, SEEK_END);
    const long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *d = n > 0 ? malloc((size_t)n) : NULL;
    if (d != NULL && fread(d, 1, (size_t)n, f) != (size_t)n) free(d), d = NULL;
    fclose(f);
    *size = d != NULL ? (size_t)n : 0;
    return d;
}

static ZbEntry raw(const char *name, const uint8_t *data, size_t size)
{
    ZbEntry e = { name, data, (uint32_t)size, 0, 0, 0, 0, 3, 0100644u << 16 };
    return e;
}

/* the rules in the zip check: a tweak's race file and a car's foreign file refuse the mod, a track is not installed yet */
static void test_rules_in_the_zip(void)
{
    ModCheck c;
    ZbEntry light[] = { zb_text("mod.ini", CARD), zb_text("track_light/CY1N.txt", "track CY1 N\n") };
    CHECK_EQ_INT(check(light, 2, &c), 1);
    CHECK_EQ_INT(c.info.type, MOD_TYPE_TWEAK);
    mod_check_free(&c);
    ZbEntry tri[] = { zb_text("mod.ini", CARD), zb_text("track_light/CY1N.txt", "track CY1 N\n"), zb_text("SIMDATA/MISC/TR1.TRI", "x") };
    CHECK_EQ_INT(check(tri, 3, &c), 0);
    CHECK(strstr(why, "TR1.TRI") != NULL && strstr(why, "race") != NULL);
    /* dep59 step 5: a track piece is checked as the game checks it before it races: a stem the CD's roots take, and a card with no files, are refused */
    ZbEntry track[] = { zb_text("mod.ini", "id=a-track\nname=A Track\nversion=1\ntype=track\nstem=XTRK\n") };
    CHECK_EQ_INT(check(track, 1, &c), 0);
    CHECK(strstr(why, "PIECE.FILE_MISSING") != NULL && strstr(why, "XTRK1.TRI") != NULL);   /* the first fatal finding */
    ZbEntry stolen[] = { zb_text("mod.ini", "id=a-track\nname=A Track\nversion=1\ntype=track\nstem=CYBER\n") };
    CHECK_EQ_INT(check(stolen, 1, &c), 0);
    CHECK(strstr(why, "PIECE.STEM") != NULL);
    ZbEntry circuit[] = { zb_text("mod.ini", "id=a-track\nname=A Track\nversion=1\ntype=track\nstem=XTRK\nkind=circuit\n") };
    CHECK_EQ_INT(check(circuit, 1, &c), 0);
    CHECK(strstr(why, "PIECE.FILE_MISSING") != NULL && strstr(why, "XTRK1.TRI") != NULL);   /* a circuit is looked into as a stage is */
    ZbEntry foreign[] = { zb_text("mod.ini", "id=a-track\nname=A Track\nversion=1\ntype=track\nstem=XTRK\n"), zb_text("SIMDATA/MISC/TR1.TRI", "x") };
    CHECK_EQ_INT(check(foreign, 2, &c), 0);
    CHECK(strstr(why, "TR1.TRI") != NULL && strstr(why, "not one of the files of the track XTRK") != NULL);
    uint8_t *tcard = NULL, *tbad = NULL;   /* the track's card: 208 x 127 or refused by its size (the files' own check comes after) */
    ZbEntry good_card[] = { zb_text("mod.ini", "id=a-track\nname=A Track\nversion=1\ntype=track\nstem=XTRK\n"), png_entry("card.png", 208, 127, &tcard) };
    check(good_card, 2, &c);
    CHECK(strncmp(why, "card.png is", 11) != 0);   /* the picture is no reason to refuse it (the files missing are) */
    ZbEntry bad_card[] = { zb_text("mod.ini", "id=a-track\nname=A Track\nversion=1\ntype=track\nstem=XTRK\n"), png_entry("card.png", 100, 100, &tbad) };
    CHECK_EQ_INT(check(bad_card, 2, &c), 0);
    CHECK(strstr(why, "card.png is 100 x 100, not 208 x 127") != NULL);
    free(tcard), free(tbad);
    size_t cfm_n = 0, pdn_n = 0, pbs_n = 0, other_n = 0;
    uint8_t *cfm = read_cd("SIMDATA/CARFAMS/DVIPER.CFM", &cfm_n), *pdn = read_cd("SIMDATA/CARFAMS/DVIPER.PDN", &pdn_n),
            *pbs = read_cd("SIMDATA/CARSPECS/DVIPER.PBS", &pbs_n), *other = read_cd("SIMDATA/CARSPECS/CZR1.PBS", &other_n);
    if (cfm != NULL && pdn != NULL && pbs != NULL && other != NULL) {   /* the CD's files: the car piece as tnfs-studio car new makes it */
        uint8_t *card_png = NULL, *topv_png = NULL;
        const ZbEntry card = png_entry("card.png", 309, 166, &card_png), topv = png_entry("skins/race/topv.png", 297, 105, &topv_png);
        ZbEntry car[] = { zb_text("mod.ini", CAR_CARD), raw("SIMDATA/CARFAMS/TESTCAR.CFM", cfm, cfm_n), raw("SIMDATA/CARFAMS/TESTCAR.PDN", pdn, pdn_n),
                          raw("SIMDATA/CARSPECS/TESTCAR.PBS", pbs, pbs_n), card, topv };
        CHECK_EQ_INT(check(car, 6, &c), 1);
        CHECK_EQ_INT(c.info.type, MOD_TYPE_CAR);
        mod_check_free(&c);
        CHECK_EQ_INT(check(car, 4, &c), 0);   /* no card.png: car_piece_check's PIECE.CARD */
        CHECK(strstr(why, "card.png") != NULL);
        uint8_t *zzzz_png = NULL;
        ZbEntry skin[] = { car[0], car[1], car[2], car[3], card, png_entry("skins/race/zzzz.png", 297, 105, &zzzz_png) };
        CHECK_EQ_INT(check(skin, 6, &c), 0);   /* a texture the CFM has not */
        CHECK(strstr(why, "PIECE.SKIN") != NULL && strstr(why, "zzzz") != NULL);
        /* port (piece 2): the engine loops are checked at install as the game checks them: a readable WAV of 100 frames is too short */
        uint8_t shortw[44 + 200] = "RIFF\xec\0\0\0WAVEfmt \x10\0\0\0\x01\0\x01\0\x22\x56\0\0\x44\xac\0\0\x02\0\x10\0data\xc8\0\0\0";
        ZbEntry engine[] = { car[0], car[1], car[2], car[3], car[4], raw("engine.wav", shortw, sizeof shortw) };
        CHECK_EQ_INT(check(engine, 6, &c), 0);
        CHECK(strstr(why, "PIECE.SOUND") != NULL && strstr(why, "engine.wav") != NULL);
        engine[5] = raw("shift.wav", shortw, sizeof shortw);
        CHECK_EQ_INT(check(engine, 6, &c), 0);
        CHECK(strstr(why, "PIECE.SOUND") != NULL && strstr(why, "shift.wav") != NULL);
        free(card_png), free(topv_png), free(zzzz_png);
        ZbEntry foreign[] = { zb_text("mod.ini", CAR_CARD), raw("SIMDATA/CARFAMS/TESTCAR.CFM", cfm, cfm_n), raw("SIMDATA/CARFAMS/TESTCAR.PDN", pdn, pdn_n),
                              raw("SIMDATA/CARSPECS/TESTCAR.PBS", pbs, pbs_n), raw("SIMDATA/CARSPECS/CZR1.PBS", other, other_n) };
        CHECK_EQ_INT(check(foreign, 5, &c), 0);   /* a PBS of another stem */
        CHECK(strstr(why, "CZR1.PBS") != NULL);
        ZbEntry missing[] = { zb_text("mod.ini", CAR_CARD), raw("SIMDATA/CARFAMS/TESTCAR.CFM", cfm, cfm_n), raw("SIMDATA/CARFAMS/TESTCAR.PDN", pdn, pdn_n) };
        CHECK_EQ_INT(check(missing, 3, &c), 0);   /* car_piece_check: its PBS is not there */
        CHECK(strstr(why, "PIECE") != NULL);
    } else {
        printf("test_rules_in_the_zip: no CD in original/: the car piece's zip not checked\n");
    }
    free(cfm), free(pdn), free(pbs), free(other);
}

static uint32_t le_at(const uint8_t *b) { return (uint32_t)b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24; }

/* the first shape of `bank` named `name` (NULL: the first that is neither a palette nor named !xxx) */
static uint8_t *shape_at(uint8_t *bank, const char *name)
{
    for (uint32_t i = 0; i < le_at(bank + 8); i++)
        if (name == NULL ? bank[16 + 8 * i] != '!' : memcmp(bank + 16 + 8 * i, name, 4) == 0) return bank + le_at(bank + 20 + 8 * i);
    return NULL;
}

static int check_one(const char *rel, const uint8_t *data, size_t size)
{
    ModCheck c;
    ZbEntry e[] = { zb_text("mod.ini", CARD), raw(rel, data, size) };
    const int ok = check(e, 2, &c);
    if (ok) mod_check_free(&c);
    return ok;
}

/* what the race's readers would refuse when it loads is refused at install: a car's shape banks, a dashboard's shapes and points */
static void test_banks_the_race_would_refuse(void)
{
    size_t cfm_n = 0, dash_n = 0;
    uint8_t *cfm = read_cd("SIMDATA/CARFAMS/CZR1.CFM", &cfm_n), *dash = read_cd("SIMDATA/DASH/CZR1DH.FSH", &dash_n);
    if (cfm == NULL || dash == NULL) {
        printf("test_banks_the_race_would_refuse: no CD in original/: not checked\n");
        free(cfm), free(dash);
        return;
    }
    CHECK_EQ_INT(check_one("SIMDATA/CARFAMS/CZR1.CFM", cfm, cfm_n), 1);
    CHECK_EQ_INT(check_one("SIMDATA/DASH/CZR1DH.FSH", dash, dash_n), 1);
    for (int child = 1; child <= 3; child += 2) {   /* the high and the low bank */
        uint8_t *shape = shape_at(cfm + le_at(cfm + 8 + 4 * child), NULL);
        const uint8_t width[2] = { shape[4], shape[5] };
        shape[4] = shape[5] = 0xff;
        CHECK_EQ_INT(check_one("SIMDATA/CARFAMS/CZR1.CFM", cfm, cfm_n), 0);
        CHECK(strstr(why, "CZR1.CFM") != NULL);
        memcpy(shape + 4, width, 2);
    }
    uint8_t *shape = shape_at(dash, "dash");
    const uint8_t hotspot[2] = { shape[8], shape[9] };
    shape[8] = 0x00, shape[9] = 0x40;   /* every point moves 16384 to the right: off the screen */
    CHECK_EQ_INT(check_one("SIMDATA/DASH/CZR1DH.FSH", dash, dash_n), 0);
    CHECK(strstr(why, "CZR1DH.FSH") != NULL);
    CHECK_EQ_INT(check_one("SIMDATA/GDASH/CZR1DH.FSH", dash, dash_n), 0);
    memcpy(shape + 8, hotspot, 2);
    shape = shape_at(dash, NULL);
    shape[4] = shape[5] = 0xff;
    CHECK_EQ_INT(check_one("SIMDATA/DASH/CZR1DH.FSH", dash, dash_n), 0);
    free(cfm), free(dash);
}

/* port (BYTES-685): an Edition or a tournament as a mod: its card and its recipe (edition.ini or tournament.ini); every piece the recipe names that
 * is not the game's own is in the card's needs */
static void test_editions_and_tournaments_as_mods(void)
{
    static const char ED_CARD[] = "id=night-run\nname=Night Run\nversion=1\ntype=edition\nneeds=f40,monaco,pink\n";
    static const char ED[] = "name=Night\ncars=rx7,f40\ntracks=city,monaco\ntweaks=pink\n";
    static const char T_CARD[] = "id=cup\nname=Cup\nversion=1\ntype=tournament\nneeds=f40,monaco\n";
    static const char T[] = "name=Cup\ncars=rx7,f40\nrace=city\nrace=monaco\n";
    ModCheck c;
    ZbEntry e[] = { zb_text("mod.ini", ED_CARD), zb_text("edition.ini", ED), zb_text("README.md", "# x\n") };
    CHECK_EQ_INT(check(e, 3, &c), 1);
    CHECK_EQ_INT(c.info.type, MOD_TYPE_EDITION);
    CHECK_EQ_INT((int)c.kinds[MOD_KIND_RECIPE], 1);
    CHECK_EQ_INT((int)c.entry_count, 3);
    mod_check_free(&c);
    ZbEntry t[] = { zb_text("mod.ini", T_CARD), zb_text("tournament.ini", T) };
    CHECK_EQ_INT(check(t, 2, &c), 1);
    CHECK_EQ_INT(c.info.type, MOD_TYPE_TOURNAMENT);
    mod_check_free(&c);

    struct {
        const char *card, *file, *text, *says;
    } const BAD[] = {
        { ED_CARD, "README.md", "x", "edition.ini" },                                  /* no recipe */
        { ED_CARD, "tournament.ini", T, "tournament.ini" },                            /* the other type's */
        { "id=a\nname=A\nversion=1\ntype=edition\nneeds=f40,monaco\n", "edition.ini", ED, "pink" },   /* a piece missing from needs */
        { "id=a\nname=A\nversion=1\ntype=edition\nneeds=f40,pink\n", "edition.ini", ED, "monaco" },
        { "id=a\nname=A\nversion=1\ntype=tournament\nneeds=monaco\n", "tournament.ini", T, "f40" },
        { "id=a\nname=A\nversion=1\ntype=tournament\nneeds=f40\n", "tournament.ini", T, "monaco" },
        { "id=pink\nname=A\nversion=1\ntype=edition\nneeds=f40,monaco,pink\n", "edition.ini", ED, "itself" },
        { ED_CARD, "edition.ini", "cars=rx7\n", "edition.ini" },                      /* not a good edition: no name */
        { T_CARD, "tournament.ini", "name=Cup\n", "tournament.ini" },                  /* no race */
        { CARD, "edition.ini", ED, "edition.ini" },                                    /* a tweak carries no recipe */
    };
    for (size_t i = 0; i < sizeof BAD / sizeof BAD[0]; i++) {
        ZbEntry b[] = { zb_text("mod.ini", BAD[i].card), zb_text(BAD[i].file, BAD[i].text) };
        CHECK_EQ_INT(check(b, 2, &c), 0);
        CHECK(strstr(why, BAD[i].says) != NULL);
    }
    /* and no file of the game's: it would be laid over it */
    ZbEntry f[] = { zb_text("mod.ini", ED_CARD), zb_text("edition.ini", ED), zb_text("track_light/CY1N.txt", "track CY1\n") };
    CHECK_EQ_INT(check(f, 3, &c), 0);
    CHECK(strstr(why, "CY1N.txt") != NULL);
}

int main(void)
{
    test_banks_the_race_would_refuse();
    test_rules();
    test_piece_files_and_race_facts();
    test_rules_in_the_zip();
    test_kinds();
    test_a_good_mod();
    test_the_zip_of_a_folder();
    test_refusals();
    test_a_bad_game_file_says_what_is_wrong();
    test_a_newer_format_is_refused();
    test_pictures_are_measured_before_they_are_read();
    test_wide_dash_art();
    test_picture_data_past_the_rows();
    test_game_files_only_where_the_cd_has_them();
    test_a_file_and_a_folder_of_one_name();
    test_editions_and_tournaments_as_mods();
    return TEST_REPORT();
}
