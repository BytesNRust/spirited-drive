/* Part of test_mod_store.c, which includes it: edition and tournament mods. */

/* the zip <zips>/<name>.zip of these entries, its path in `path` */
static void zip_of(const char *name, const ZbEntry *e, int n, char path[400])
{
    const size_t size = zb_build(e, n, buf, sizeof buf);
    snprintf(path, 400, "%s/%s.zip", zips, name);
    FILE *f = fopen(path, "wb");
    CHECK(f != NULL && size > 0);
    if (f != NULL) fwrite(buf, 1, size, f), fclose(f);
}

static int listed_edition(const char *id)
{
    static char ids[64][EDITION_ID_MAX + 1];
    const int n = edition_list(ids, 64);
    int found = 0;
    for (int i = 0; i < n; i++) found += strcmp(ids[i], id) == 0;
    return found;
}

/* port (BYTES-685): with Editions as mods switched on, one installs when everything it needs is there, is offered and raced from
 * mods/<id>/, and is not the edition in use until the player picks it */
static void test_an_edition_mod_is_installed_with_what_it_needs(void)
{
    edition_mods_set(1);
    fresh();
    const ZbEntry e[] = { zb_text("mod.ini", "id=night\nname=Night\nversion=1\ntype=edition\nneeds=twk,other\n"),
                          zb_text("edition.ini", "name=Night\ncars=rx7\ntracks=city\ntweaks=twk,other\n") };
    char night[400], twk[400], other[400];
    zip_of("night", e, 2, night);
    snprintf(twk, sizeof twk, "%s", tweak_zip("twk.zip", "twk", "0.1", "track TR1 B\n"));
    snprintf(other, sizeof other, "%s", tweak_zip("other.zip", "other", "0.1", "track TR1 B\n"));

    CHECK(!mod_store_install(night, &got, old, sizeof old, why, sizeof why));
    CHECK(strstr(why, "twk") != NULL && strstr(why, "other") != NULL);
    CHECK(!exists("mods/night") && !exists("mods_backup"));
    CHECK(mod_store_install(twk, &got, old, sizeof old, why, sizeof why));
    CHECK(!mod_store_install(night, &got, old, sizeof old, why, sizeof why));
    CHECK(strstr(why, "other") != NULL && strstr(why, "twk") == NULL);
    CHECK(mod_store_install(other, &got, old, sizeof old, why, sizeof why));
    CHECK(mod_store_install(night, &got, old, sizeof old, why, sizeof why));

    CHECK(listed_edition("night") == 1);
    Edition ed;
    CHECK(edition_load("night", &ed, why, sizeof why) && strcmp(ed.name, "Night") == 0);
    CHECK(strcmp(edition_text(), "") == 0);   /* installing picks nothing */
    CHECK(mod_store_used_in("twk") == 1);

    /* it is the mod's: not changed in place, and a new edition of that name takes another id */
    CHECK(!edition_store_rename("night", "Mine", why, sizeof why));
    CHECK(strstr(why, "mod") != NULL && !exists("editions/night.ini"));
    char id[EDITION_ID_MAX + 1];
    CHECK(edition_store_create("Night", id, why, sizeof why) && strcmp(id, "night-2") == 0);
    CHECK(edition_store_duplicate("night", "Copy", id, why, sizeof why));

    CHECK(mod_store_uninstall("night", why, sizeof why));
    CHECK(listed_edition("night") == 0 && !edition_load("night", &ed, why, sizeof why));
}

/* the player's own edition of that id is never covered */
static void test_an_edition_mod_over_the_players_is_refused(void)
{
    edition_mods_set(1);
    fresh();
    use_edition("night", "");
    const ZbEntry e[] = { zb_text("mod.ini", "id=night\nname=Night\nversion=1\ntype=edition\n"),
                          zb_text("edition.ini", "name=Night\ncars=rx7\ntracks=city\n") };
    char path[400];
    zip_of("night", e, 2, path);
    CHECK(!mod_store_install(path, &got, old, sizeof old, why, sizeof why));
    CHECK(strstr(why, "already") != NULL && !exists("mods/night"));
}

static void test_a_tournament_mod(void)
{
    edition_mods_set(1);
    fresh();
    const ZbEntry e[] = { zb_text("mod.ini", "id=cup\nname=Cup\nversion=1\ntype=tournament\n"),
                          zb_text("tournament.ini", "name=Cup\nrace=city\n") };
    char path[400];
    zip_of("cup", e, 2, path);
    CHECK(mod_store_install(path, &got, old, sizeof old, why, sizeof why));
    static TournamentIni t;
    CHECK(tournament_load("cup", &t, why, sizeof why) && strcmp(t.name, "Cup") == 0);
    static char ids[64][MOD_INI_ID_MAX + 1];
    const int n = tournament_list(ids, 64);
    int found = 0;
    for (int i = 0; i < n; i++) found += strcmp(ids[i], "cup") == 0;
    CHECK(found == 1);
    CHECK(!tournament_store_save("cup", &t, why, sizeof why));
    CHECK(strstr(why, "mod") != NULL && !exists("tournaments/cup.ini"));
    CHECK(mod_store_uninstall("cup", why, sizeof why));
    CHECK(!tournament_load("cup", &t, why, sizeof why));
}

/* port (BYTES-685): the player's edition made into a mod: the zip in exports/ installs on another player's folder once what it needs
 * is there, and is the edition again */
static void test_an_edition_is_made_into_a_mod(void)
{
    edition_mods_set(1);
    fresh();
    char twk[400];
    snprintf(twk, sizeof twk, "%s", tweak_zip("twk.zip", "twk", "0.3", "track TR1 B\n"));
    CHECK(mod_store_install(twk, &got, old, sizeof old, why, sizeof why));
    use_edition("night", "twk");
    const ModExportCard card = { "night-pack", "1.0", "Ann" };
    char path[MOD_EXPORT_PATH], zip[700];
    CHECK(mod_export(MOD_TYPE_EDITION, "night", &card, path, why, sizeof why));
    CHECK(strcmp(path, "exports/night-pack-1.0.zip") == 0 && exists(path));
    snprintf(zip, sizeof zip, "%s/made.zip", zips);
    {
        char from[700];
        snprintf(from, sizeof from, "%s/%s", pref, path);
        CHECK(rename(from, zip) == 0);
    }
    fresh();   /* another player */
    CHECK(!mod_store_install(zip, &got, old, sizeof old, why, sizeof why));
    CHECK(strstr(why, "twk") != NULL);
    CHECK(mod_store_install(twk, &got, old, sizeof old, why, sizeof why));
    CHECK(mod_store_install(zip, &got, old, sizeof old, why, sizeof why));
    CHECK(strcmp(got.id, "night-pack") == 0 && strcmp(got.author, "Ann") == 0 && got.type == MOD_TYPE_EDITION);
    Edition ed;
    CHECK(edition_load("night-pack", &ed, why, sizeof why) && ed.tweaks == 1 && strcmp(ed.tweak[0], "twk") == 0);
    char made[700];
    snprintf(made, sizeof made, "%s/mods/night-pack/mod.ini", pref);
    char text[600] = "";
    FILE *f = fopen(made, "rb");
    CHECK(f != NULL);
    if (f != NULL) text[fread(text, 1, sizeof text - 1, f)] = '\0', fclose(f);
    CHECK(strstr(text, "needs=twk\n") != NULL && strstr(text, "made_with=twk@0.3\n") != NULL);

    /* refused, and nothing written: an edition that is not there, an id that is no mod's, no version */
    const ModExportCard bad_id = { "Bad Id", "1.0", "" }, no_version = { "ok", "", "" };
    CHECK(!mod_export(MOD_TYPE_EDITION, "nothing", &card, path, why, sizeof why));
    CHECK(!mod_export(MOD_TYPE_EDITION, "night-pack", &bad_id, path, why, sizeof why));
    CHECK(!mod_export(MOD_TYPE_EDITION, "night-pack", &no_version, path, why, sizeof why));
    CHECK(!exists("exports/night-pack-1.0.zip") && !exists("exports/ok-.zip"));
}

static void test_a_tournament_is_made_into_a_mod(void)
{
    edition_mods_set(1);
    fresh();
    static TournamentIni t;
    static const char ini[] = "name=Cup\nrace=city\nrace=coastal\n";
    CHECK(tournament_ini_parse((const uint8_t *)ini, sizeof ini - 1, &t, why, sizeof why));
    CHECK(tournament_store_save("cup", &t, why, sizeof why));
    const ModExportCard card = { "cup", "2", NULL };
    char path[MOD_EXPORT_PATH], zip[700], from[700];
    CHECK(mod_export(MOD_TYPE_TOURNAMENT, "cup", &card, path, why, sizeof why));
    snprintf(from, sizeof from, "%s/%s", pref, path);
    snprintf(zip, sizeof zip, "%s/made_cup.zip", zips);
    CHECK(rename(from, zip) == 0);
    fresh();
    CHECK(mod_store_install(zip, &got, old, sizeof old, why, sizeof why));
    CHECK(tournament_load("cup", &t, why, sizeof why) && t.races == 2);
}
