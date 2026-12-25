/* tnfs-studio: unpacks the game's files into editable trees (PNG, OBJ+MTL, TSV, WAV) and packs them back.
 *   tnfs-studio unpack FILE DIR [--palette FILE] [--force]
 *   tnfs-studio pack   DIR OUT --from ORIGINAL [--palette FILE] [--force]
 *   tnfs-studio validate [--compat | --port-only] [--check-install] FILE_OR_DIR   (a mod's folder or zip: studio/mod_validate.h)
 *   tnfs-studio slot list|replace|undo ...        (studio/slot.h)
 *   tnfs-studio track new LAYOUT --template SLOT --out DIR ...   (studio/track_new.h)
 *   tnfs-studio car new --template CAR --id ID --stem STEM --out DIR ...   (studio/car_new.h)
 *   tnfs-studio car card PIECE_DIR --generic | --tnfs BIN ...   (studio/car_card.h)
 *   tnfs-studio car import PIECE_DIR --obj FILE.obj ...   (studio/car_import.h)
 *   tnfs-studio car resize PIECE_DIR NAME WxH ...   (studio/car_resize.h)
 *   tnfs-studio car texture add PIECE_DIR NAME FILE.png ...   (studio/car_texture.h)
 *   tnfs-studio car masks KIT_DIR [--stem STEM] [--force]   (studio/car_masks.h)
 *   tnfs-studio mod pack DIR OUT.zip [--force]   (studio/mod_pack.h)
 * `export` and `import` are the same two commands. Packing needs the original file: edits overlay it, and
 * an untouched file comes back byte for byte (a packed file keeps its original stream). Nothing is
 * overwritten without --force. validate checks a file or a mod directory against the limits of the original
 * executable (core/formats/limits.c): in compatible mode (the default) a file the original would mishandle
 * ends with exit 1, in port-only mode the same findings are warnings and the exit is 0.
 * Exit status 0 on success, 1 on any error with a message naming the file. */
#include "formats/exchange.h"
#include "formats/fsh.h"
#include "formats/qfs.h"
#include "formats/resource_exchange.h"
#include "formats/validate.h"
#include "studio/fam_command.h"
#include "studio/fsio.h"
#include "studio/gt2.h"
#include "studio/nfs2.h"
#include "studio/nfs3.h"
#include "studio/od1.h"
#include "studio/help.h"
#include "studio/mod_pack.h"
#include "studio/mod_validate.h"
#include "studio/pack_tree.h"
#include "studio/slot.h"
#include "studio/car_new.h"
#include "studio/track_new.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

typedef struct {
    const char *positional[2];
    int positionals;
    const char *from;
    const char *palette;
    int force;
    int port_only;
    int check_install;
} Args;

static void usage(FILE *to)
{
    fputs("usage:\n"
          "  tnfs-studio unpack FILE DIR [--palette FILE] [--force]\n"
          "  tnfs-studio pack   DIR OUT --from ORIGINAL [--palette FILE] [--force]\n"
          "  tnfs-studio validate [--compat | --port-only] [--check-install] FILE_OR_DIR\n"
          "  tnfs-studio slot list track|car\n"
          "  tnfs-studio slot replace track|car SLOT SOURCE_DIR --mods DIR [--data DIR] [--stem OLD] [--also REL]...\n"
          "  tnfs-studio slot undo --mods DIR [--all] [--force]\n"
          "  tnfs-studio track new LAYOUT --template SLOT --out DIR [--stem NAME] [--data DIR] [--force]\n"
          "  tnfs-studio car new --template CAR --id ID --stem STEM --out DIR [--name NAME] [--data DIR] [--port-data DIR] [--force]\n"
          "  tnfs-studio car card PIECE_DIR --generic [--force]\n"
          "  tnfs-studio car card PIECE_DIR --tnfs BIN [--data DIR] [--track TR1] [--node N] [--time day|dawn|dusk|night] [--force]\n"
          "  tnfs-studio car import PIECE_DIR --obj FILE.obj [--low FILE.obj] [--textures DIR] [--low-textures DIR] [--raw] [--scale S]\n"
          "                         [--steer DEGREES] [--donor CAR] [--keep-pdn] [--data DIR] [--force]\n"
          "  tnfs-studio car resize PIECE_DIR NAME WxH [--image FILE.png] [--low]\n"
          "  tnfs-studio car texture add PIECE_DIR NAME FILE.png [--low] [--label LABEL]\n"
          "  tnfs-studio car masks KIT_DIR [--stem STEM] [--force]\n"
          "  tnfs-studio fam build SPEC --out FILE.FAM [--force]   (studio/fam_command.h)\n"
          "  tnfs-studio mod pack DIR OUT.zip [--force]\n"
          "  tnfs-studio gt2 list DISC   (the cars of a Gran Turismo 2 disc: its folder, .iso or raw .bin)\n"
          "  tnfs-studio gt2 import DISC CODE PIECE   (one of them as a car mod)\n"
          "  tnfs-studio nfs2 list DISC   (the cars of a Need for Speed II SE disc: its folder or .iso)\n"
          "  tnfs-studio nfs2 import DISC COD PIECE\n"
          "  tnfs-studio nfs2 track DISC TRnn PIECE   (one of its tracks as a circuit mod)\n"
          "  tnfs-studio nfs3 list DISC   (the cars of a Need for Speed III or High Stakes disc: its folder or .iso)\n"
          "  tnfs-studio nfs3 import DISC COD PIECE   (one of them as a car mod)\n"
          "  tnfs-studio nfs3 track DISC TRKnnn|NAME PIECE   (one of its tracks as a circuit mod)\n"
          "  tnfs-studio od1 list DISC   (the cars of an Over Drivin' Skyline Memorial disc: its folder, .iso or raw .bin)\n"
          "  tnfs-studio od1 import DISC COD PIECE   (one of them as a car mod)\n"
          "  (export = unpack, import = pack)\n"
          "Level 1 limit: a replaced car's short name on the results and records screens stays the original model's\n"
          "  (EXE text); its full name on the selection screens is a bitmap and can be replaced (docs/modding/limitations.md)\n"
          "--palette FILE   a game file (FSH or QFS) whose palette colours bitmaps that carry none\n"
          "--force          overwrite existing files\n"
          "--compat         validate: refuse what the original executable would mishandle (default)\n"
          "--port-only      validate: the same findings as warnings, exit 0\n"
          "--check-install  validate: also warn when CARSPECS is writable (the original then zeroes every car's power)\n",
          to);
}

static int parse(int argc, char **argv, Args *a)
{
    memset(a, 0, sizeof *a);
    for (int i = 2; i < argc; ++i) {
        if (strcmp(argv[i], "--force") == 0) a->force = 1;
        else if (strcmp(argv[i], "--compat") == 0) a->port_only = 0;
        else if (strcmp(argv[i], "--port-only") == 0) a->port_only = 1;
        else if (strcmp(argv[i], "--check-install") == 0) a->check_install = 1;
        else if (strcmp(argv[i], "--from") == 0 && i + 1 < argc) a->from = argv[++i];
        else if (strcmp(argv[i], "--palette") == 0 && i + 1 < argc) a->palette = argv[++i];
        else if (argv[i][0] == '-' && argv[i][1] == '-') { fprintf(stderr, "tnfs-studio: unknown option '%s'\n", argv[i]); return 0; }
        else if (a->positionals < 2) a->positional[a->positionals++] = argv[i];
        else { fprintf(stderr, "tnfs-studio: too many arguments\n"); return 0; }
    }
    return 1;
}

/* The first palette entry of a game file, as 768 RGB bytes. */
static int load_palette(const char *path, uint8_t rgb[768], ExchangeError *err)
{
    size_t size = 0;
    uint8_t *file = fsio_read_file(path, &size, err);
    if (file == NULL) return 0;
    uint8_t *plain = file;
    size_t plain_size = size, unpacked = 0;
    if (qfs_is_compressed(file, size) && qfs_decompressed_size(file, size, &unpacked) == QFS_OK) {
        plain = malloc(unpacked + 1);
        plain_size = unpacked;
        if (plain == NULL || qfs_decompress(file, size, plain, unpacked) != QFS_OK) {
            exchange_fail(err, "%s: QFS stream is damaged", path);
            free(plain);
            free(file);
            return 0;
        }
    }
    Fsh fsh;
    int found = 0;
    if (fsh_open(&fsh, plain, plain_size) == FSH_OK) {
        for (uint32_t i = 0; i < fsh.count && !found; ++i) {
            FshEntry entry;
            found = fsh_entry(&fsh, i, &entry) == FSH_OK && fsh_palette_rgb(&entry, rgb) == FSH_OK;
        }
    }
    if (!found) exchange_fail(err, "%s: no palette entry found", path);
    if (plain != file) free(plain);
    free(file);
    return found;
}

static int do_unpack(const Args *a, const uint8_t *palette, ExchangeError *err)
{
    size_t size = 0;
    uint8_t *file = fsio_read_file(a->positional[0], &size, err);
    if (file == NULL) return 0;
    FileSet set;
    fileset_init(&set);
    int ok = resource_export(file, size, studio_base_name(a->positional[0]), palette, &set, err);
    if (!ok) studio_name_the_file(err, a->positional[0]);
    if (ok) ok = fsio_write_tree(a->positional[1], &set, a->force, err);
    if (ok) printf("%s: %zu files written to %s\n", a->positional[0], set.count, a->positional[1]);
    fileset_free(&set);
    free(file);
    return ok;
}

static int do_pack(const Args *a, const uint8_t *palette, ExchangeError *err)
{
    return studio_pack(a->positional[0], a->positional[1], a->from, palette, a->force, err);
}

static int is_directory(const char *path)
{
    struct stat st;
    return stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

/* The CARSPECS directory of an installation, writable or not (004400f4 opens By_R&T there for writing). */
static void check_carspecs(const char *root, const FileSet *set, Report *r)
{
    for (size_t i = 0; i < set->count; ++i) {
        const char *name = set->file[i].name;
        const char *dir = strstr(name, "CARSPECS/");
        if (dir == NULL) dir = strstr(name, "carspecs/");
        if (dir == NULL || (dir != name && dir[-1] != '/')) continue;
        char path[1024];
        snprintf(path, sizeof path, "%s/%.*s", root, (int)(dir - name) + 8, name);
        if (access(path, W_OK) == 0) {
            report_add(r, "MOD.CARSPECS_WRITABLE", 0, "%s is writable", path);
            return;
        }
        return;
    }
}

static int do_validate(const Args *a, ExchangeError *err)
{
    Report report;
    report_init(&report);
    const char *target = a->positional[0];
    if (is_directory(target)) {
        FileSet set;
        fileset_init(&set);
        if (!fsio_read_tree(target, &set, err) || !mod_validate_tree(&set, &report, err)) { fileset_free(&set); report_free(&report); return 0; }
        if (a->check_install) check_carspecs(target, &set, &report);
        printf("%s: %zu files checked\n", target, set.count);
        fileset_free(&set);
    } else {
        size_t size = 0;
        uint8_t *file = fsio_read_file(target, &size, err);
        if (file == NULL) { report_free(&report); return 0; }
        const size_t len = strlen(target);
        const int zip = len > 4 && strcasecmp(target + len - 4, ".zip") == 0;
        if (zip && !mod_validate_zip(file, size, &report, err)) { free(file); report_free(&report); return 0; }
        if (!zip) validate_file(file, size, target, &report);
        printf("%s: checked\n", target);
        free(file);
    }
    const ValidateMode mode = a->port_only ? VALIDATE_PORT_ONLY : VALIDATE_COMPATIBLE;
    report_print(&report, mode, stdout);
    const size_t fatal = report_fatal_count(&report);
    if (report.count == 0) printf("no findings\n");
    else printf("%zu findings, %zu of them errors in compatible mode\n", report.count, fatal);
    report_free(&report);
    if (mode == VALIDATE_COMPATIBLE && fatal > 0) {
        exchange_fail(err, "%zu limits of the original executable are exceeded", fatal);
        return 0;
    }
    return 1;
}

int main(int argc, char **argv)
{
    if (argc < 2) { usage(stderr); return 1; }
    const char *help = studio_help_for(argc, argv);
    if (help != NULL) { fputs(help, stdout); return 0; }
    const char *command = argv[1];
    if (strcmp(command, "slot") == 0) {
        ExchangeError slot_err = {{0}};
        if (slot_command(argc - 1, argv + 1, &slot_err)) return 0;
        fprintf(stderr, "tnfs-studio: %s\n", slot_err.message);
        return 1;
    }
    if (strcmp(command, "track") == 0) {
        ExchangeError track_err = {{0}};
        if (track_command(argc - 1, argv + 1, &track_err)) return 0;
        fprintf(stderr, "tnfs-studio: %s\n", track_err.message);
        return 1;
    }
    if (strcmp(command, "fam") == 0) {
        ExchangeError fam_err = {{0}};
        if (fam_command(argc - 1, argv + 1, &fam_err)) return 0;
        fprintf(stderr, "tnfs-studio: %s\n", fam_err.message);
        return 1;
    }
    if (strcmp(command, "mod") == 0) {
        ExchangeError mod_err = {{0}};
        if (mod_command(argc - 1, argv + 1, &mod_err)) return 0;
        fprintf(stderr, "tnfs-studio: %s\n", mod_err.message);
        return 1;
    }
    if (strcmp(command, "nfs2") == 0) {
        ExchangeError nfs2_err = {{0}};
        if (nfs2_command(argc - 1, argv + 1, &nfs2_err)) return 0;
        fprintf(stderr, "tnfs-studio: %s\n", nfs2_err.message);
        return 1;
    }
    if (strcmp(command, "od1") == 0) {
        ExchangeError od1_err = {{0}};
        if (od1_command(argc - 1, argv + 1, &od1_err)) return 0;
        fprintf(stderr, "tnfs-studio: %s\n", od1_err.message);
        return 1;
    }
    if (strcmp(command, "gt2") == 0) {
        ExchangeError gt2_err = {{0}};
        if (gt2_command(argc - 1, argv + 1, &gt2_err)) return 0;
        fprintf(stderr, "tnfs-studio: %s\n", gt2_err.message);
        return 1;
    }
    if (strcmp(command, "nfs3") == 0) {
        ExchangeError nfs3_err = {{0}};
        if (nfs3_command(argc - 1, argv + 1, &nfs3_err)) return 0;
        fprintf(stderr, "tnfs-studio: %s\n", nfs3_err.message);
        return 1;
    }
    if (strcmp(command, "car") == 0) {
        ExchangeError car_err = {{0}};
        if (car_command(argc - 1, argv + 1, &car_err)) return 0;
        fprintf(stderr, "tnfs-studio: %s\n", car_err.message);
        return 1;
    }
    const int unpack = strcmp(command, "unpack") == 0 || strcmp(command, "export") == 0;
    const int pack = strcmp(command, "pack") == 0 || strcmp(command, "import") == 0;
    const int validate = strcmp(command, "validate") == 0;
    if (strcmp(command, "--help") == 0 || strcmp(command, "-h") == 0 || strcmp(command, "help") == 0) { usage(stdout); return 0; }
    if (!unpack && !pack && !validate) { fprintf(stderr, "tnfs-studio: unknown command '%s'\n", command); usage(stderr); return 1; }
    Args a;
    if (!parse(argc, argv, &a) || a.positionals != (validate ? 1 : 2)) { usage(stderr); return 1; }

    ExchangeError err = {{0}};
    uint8_t palette[768];
    const uint8_t *palette_ptr = NULL;
    if (a.palette != NULL) {
        if (!load_palette(a.palette, palette, &err)) { fprintf(stderr, "tnfs-studio: %s\n", err.message); return 1; }
        palette_ptr = palette;
    }
    const int ok = validate ? do_validate(&a, &err) : unpack ? do_unpack(&a, palette_ptr, &err) : do_pack(&a, palette_ptr, &err);
    if (!ok) { fprintf(stderr, "tnfs-studio: %s\n", err.message); return 1; }
    return 0;
}
