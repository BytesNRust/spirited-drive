/* tnfs-studio --help: the usage of each subcommand, each flag it takes (the flags the parsers in the studio sources read). */
#include "studio/help.h"

#include <stdio.h>
#include <string.h>

static const char *const HELP_UNPACK =
    "usage: tnfs-studio unpack FILE DIR [--palette FILE] [--force]   (export = unpack)\n"
    "--palette FILE   a game file (FSH or QFS) whose palette colours bitmaps that carry none\n"
    "--force          overwrite existing files\n";

static const char *const HELP_PACK =
    "usage: tnfs-studio pack DIR OUT --from ORIGINAL [--palette FILE] [--force]   (import = pack)\n"
    "--from ORIGINAL  the file the tree was unpacked from; packing needs it (edits overlay it)\n"
    "--palette FILE   a game file (FSH or QFS) whose palette colours bitmaps that carry none\n"
    "--force          overwrite existing files\n";

static const char *const HELP_VALIDATE =
    "usage: tnfs-studio validate [--compat | --port-only] [--check-install] FILE_OR_DIR\n"
    "  FILE_OR_DIR: a game file, a mod's folder or a mod's zip (studio/mod_validate.h)\n"
    "--compat         refuse what the original executable would mishandle (default)\n"
    "--port-only      the same findings as warnings, exit 0\n"
    "--check-install  also warn when CARSPECS is writable (the original then zeroes every car's power)\n";

static const char *const HELP_SLOT =
    "usage: tnfs-studio slot list track|car\n"
    "       tnfs-studio slot replace track|car SLOT SOURCE_DIR --mods DIR [--data DIR] [--stem OLD] [--also REL]...\n"
    "       tnfs-studio slot undo --mods DIR [--all] [--force]\n"
    "--mods DIR       the mod folder to write (replace) or to undo in\n"
    "--data DIR       the game data the slot's files are read from (default original)\n"
    "--stem OLD       the stem the source's files carry, when it is not the slot's\n"
    "--also REL       one more file of the source, by its path below SOURCE_DIR (up to 8)\n"
    "--all            undo every transaction, not only the last\n"
    "--force          undo even where a file changed since it was written\n";

static const char *const HELP_SLOT_LIST = "usage: tnfs-studio slot list track|car\n";

static const char *const HELP_SLOT_REPLACE =
    "usage: tnfs-studio slot replace track|car SLOT SOURCE_DIR --mods DIR [--data DIR] [--stem OLD] [--also REL]...\n"
    "--mods DIR       the mod folder to write\n"
    "--data DIR       the game data the slot's files are read from (default original)\n"
    "--stem OLD       the stem the source's files carry, when it is not the slot's\n"
    "--also REL       one more file of the source, by its path below SOURCE_DIR (up to 8)\n"
    "A car slot takes the model (CFM) only: the game leaves a mod's PBS and PDN out; a changed car is a car piece (car new).\n";

static const char *const HELP_SLOT_UNDO =
    "usage: tnfs-studio slot undo --mods DIR [--all] [--force]\n"
    "--mods DIR       the mod folder whose last replacement is undone\n"
    "--all            undo every transaction, not only the last\n"
    "--force          undo even where a file changed since it was written\n";

static const char *const HELP_TRACK_KIT =
    "usage: tnfs-studio track kit --from AL|CL|CY --id ID --stem STEM --out DIR [--name TEXT] [--data DIR] [--port-data DIR]\n"
    "       tnfs-studio track build KIT_DIR\n"
    "--from BASE      the CD's track the kit is made from: AL (Alpine), CL (Coastal) or CY (City), its three stages\n"
    "--id ID          the piece's id (a-z 0-9 and '-', not first)\n"
    "--stem STEM      the piece's stem (1..7 of A-Z 0-9, not beginning with AL, CL, CY or TR); its stage 1 is STEM1\n"
    "--out DIR        an empty or new folder for the kit: tables, pictures as PNG, mod.ini (its README.txt says which is which)\n"
    "--name TEXT      the name the game shows (the id when not given)\n"
    "--data DIR       the CD's folder (default original)\n"
    "--port-data DIR  the folder with the port's light and masks (default data)\n"
    "KIT_DIR          track build makes build/piece/ (the piece as the game installs it) and build/<id>.zip from the kit\n";

static const char *const HELP_TRACK_NEW =
    "usage: tnfs-studio track new LAYOUT --template SLOT --out DIR [--stem NAME] [--data DIR] [--force]\n"
    "       tnfs-studio track kit --from AL|CL|CY --id ID --stem STEM --out DIR | tnfs-studio track build KIT_DIR   (track kit --help)\n"
    "       tnfs-studio track new LAYOUT --template SLOT --piece --id ID --stem STEM --out DIR [--name TEXT]\n"
    "                             [--road asphalt|dirt] [--edge WORD] [--author TEXT] [--description TEXT] [--data DIR] [--force]\n"
    "       tnfs-studio track new LAYOUT --generic ART.FAM --piece --id ID --stem STEM --out DIR   (a track of our own template: no CD data)\n"
    "LAYOUT           the track as text (formats/track_gen.h)\n"
    "--template SLOT  the track slot whose files are the template (tnfs-studio slot list track)\n"
    "--generic ART.FAM  instead of --template: the track is made from our own template and this art file (tnfs-studio fam build); needs --piece\n"
    "--out DIR        where the files go, laid out like the CD (a piece: its mod.ini too)\n"
    "--stem NAME      the stem the files get (1..8 of letters and digits; a piece: STEM, its stage 1 is STEM1)\n"
    "--piece          make a track piece (a mod of type=track) instead of a slot's replacement\n"
    "--id ID          the piece's id (a-z 0-9 and '-', not first); with --piece\n"
    "--name TEXT      the name the game shows; with --piece (the id when not given)\n"
    "--road WORD      asphalt or dirt; with --piece (asphalt when not given)\n"
    "--edge WORD      grass, gravel, sand, snow, dirt or water; with --piece (grass when not given)\n"
    "--author TEXT    the author's name, shown in the piece's card (up to 48 characters); with --piece\n"
    "--description TEXT  what the piece is (up to 400 characters); with --piece\n"
    "--data DIR       the CD's data root the template is read from (default original, relative to the current folder)\n"
    "--force          overwrite existing files; a piece's mod.ini keeps the keys the generator does not write\n";

static const char *const HELP_CAR_NEW =
    "usage: tnfs-studio car new --template CAR --id ID --stem STEM --out DIR [--name NAME] [--author TEXT] [--description TEXT] [--data DIR] [--port-data DIR] [--force]\n"
    "--template CAR   one of the eight race cars: its word (viper) or its stem on the CD (DVIPER)\n"
    "--id ID          the mod's id, what --car takes (a-z 0-9 and '-', not first)\n"
    "--stem STEM      the name its three files go by (1..8 of A-Z and 0-9)\n"
    "--out DIR        the folder to write\n"
    "--name NAME      the name the game shows (the id when not given)\n"
    "--author TEXT    the author's name, up to 48 characters\n"
    "--description TEXT  what the car is, up to 400 characters\n"
    "--data DIR       the CD's data root the template's CFM, PDN and PBS are read from (default original)\n"
    "--port-data DIR  the port's data, for the template's car and dash masks (default data)\n"
    "--force          overwrite existing files\n";

static const char *const HELP_CAR_CARD =
    "usage: tnfs-studio car card PIECE_DIR --generic [--force]\n"
    "       tnfs-studio car card PIECE_DIR --tnfs BIN [--data DIR] [--track TR1] [--node N] [--time day|dawn|dusk|night] [--force]\n"
    "--generic        a plain card.png (a ground the game draws the car's name over)\n"
    "--tnfs BIN       the game program to take the picture from (a race's screenshot)\n"
    "--data DIR       the CD's data root for that race (default original)\n"
    "--track TR1      the track of that race (default TR1)\n"
    "--node N         the node of the track the picture is taken at\n"
    "--time WORD      day, dawn, dusk or night (default day)\n"
    "--force          overwrite an existing card.png\n";

static const char *const HELP_CAR_IMPORT =
    "usage: tnfs-studio car import PIECE_DIR --obj FILE.obj [--low FILE.obj] [--textures DIR] [--low-textures DIR] [--raw]\n"
    "                              [--tables DIR] [--low-tables DIR] [--scale S] [--steer DEGREES] [--donor CAR] [--keep-pdn]\n"
    "                              [--wheel FILE.png] [--wheel-size PERCENT] [--data DIR] [--force]\n"
    "--obj FILE.obj      the model (its high detail, when --low is given too)\n"
    "--low FILE.obj      the low detail model\n"
    "--textures DIR      the high detail model's textures\n"
    "--low-textures DIR  the low detail model's textures\n"
    "--raw               keep the model's own numbers; with --tables and --low-tables\n"
    "--tables DIR        the high detail tables, with --raw\n"
    "--low-tables DIR    the low detail tables, with --raw\n"
    "--scale S           the model's scale (a number above 0; 1 when not given)\n"
    "--steer DEGREES     the wheels' full lock, between 0 and 90 (the CD's cars turn 22 to 37)\n"
    "--donor CAR         the original car whose files the import starts from\n"
    "--keep-pdn          keep the donor's PDN instead of writing one\n"
    "--wheel FILE.png    one picture of a wheel, filling it: the car's own wheels are made from it, spinning, with the dark\n"
    "                    inside of the tyre\n"
    "--wheel-size PCT    with --wheel, the wheels' size, percent of the model's (50 to 150; 100 when not given)\n"
    "--data DIR          the CD's data root (default original)\n"
    "--force             overwrite existing files\n";

static const char *const HELP_CAR_RESIZE =
    "usage: tnfs-studio car resize PIECE_DIR NAME WxH [--image FILE.png] [--low]\n"
    "       tnfs-studio car resize PIECE_DIR NAME --image FILE.png [--low]\n"
    "WxH               the new size of the bitmap NAME, in pixels\n"
    "--image FILE.png  the picture to scale into it\n"
    "--low             the low detail bank's bitmap, not the high detail one\n";

static const char *const HELP_CAR_TEXTURE =
    "usage: tnfs-studio car texture add PIECE_DIR NAME FILE.png [--low] [--label LABEL]\n"
    "--low             add to the low detail bank\n"
    "--label LABEL     the text the name is shown as (the name when not given)\n";

static const char *const HELP_CAR_WHEEL =
    "usage: tnfs-studio car wheel PIECE_DIR [FILE.png] [--size PERCENT]\n"
    "FILE.png          a wheel filling the picture: the four tyre frames are made from it\n"
    "--size PERCENT    the wheels 50 to 150 % of their present size, still on the ground\n";

static const char *const HELP_CAR =
    "usage: tnfs-studio car new --template CAR --id ID --stem STEM --out DIR [--name NAME] [--author TEXT] [--description TEXT] [--data DIR] [--port-data DIR] [--force]\n"
    "       tnfs-studio car card PIECE_DIR --generic | --tnfs BIN ... (car card --help)\n"
    "       tnfs-studio car import PIECE_DIR --obj FILE.obj ... (car import --help)\n"
    "       tnfs-studio car resize PIECE_DIR NAME WxH ... (car resize --help)\n"
    "       tnfs-studio car texture add PIECE_DIR NAME FILE.png ... (car texture --help)\n"
    "       tnfs-studio car wheel PIECE_DIR [FILE.png] [--size PERCENT] (car wheel --help)\n"
    "       tnfs-studio car migrate KIT_DIR [--check | --undo] [--cd ORIGINAL_DIR]\n"
    "                                  an older kit's textures and dash masks made PSDs; the old kit stays beside it\n"
    "       tnfs-studio car kit PIECE_DIR KIT_DIR     a car piece laid out as a kit: flat sources (README.txt inside says which)\n"
    "       tnfs-studio car build KIT_DIR             the kit's build/piece/ and build/<id>.zip from its sources alone\n"
    "       tnfs-studio car wide-dash KIT_DIR template | apply PICTURE.png | remove   the car's wide dashboard picture\n"
    "       tnfs-studio car wide-dash KIT_DIR wipers [PX PY RX RY TX TY]...       its wiper points, one set of six per blade\n"
    "       tnfs-studio car dash-new PIECE DIR [--data DIR] [--force]   the car's cockpit from your own dash.png, wheel.png and dash.ini\n"
    "       tnfs-studio car check KIT_DIR             what is wrong with the kit before a build: the model, its wheels, its masks\n"
    "Each form's flags: tnfs-studio car FORM --help\n";

static const char *const HELP_FAM =
    "usage: tnfs-studio fam build SPEC --out FILE.FAM [--force]\n"
    "SPEC             a text file, one picture per line in the order the file takes them (formats/fam_spec.h):\n"
    "                   terrain N [letters=ABC] FILE.png   scenery FILE.png   horizon FILE.png (exactly one)\n"
    "                 paths are relative to the spec's folder; '#' starts a comment\n"
    "--out FILE.FAM   the art file to write (the track's art: track new --generic takes it)\n"
    "--force          overwrite an existing FILE.FAM\n";

static const char *const HELP_MOD =
    "usage: tnfs-studio mod pack DIR OUT.zip [--force]\n"
    "--force           overwrite an existing OUT.zip\n";

static const char *const HELP_GT2 =
    "usage: tnfs-studio gt2 list DISC\n"
    "       tnfs-studio gt2 import DISC CODE PIECE [--donor CAR] [--id ID] [--name NAME]\n"
    "                                   [--wheel-size PERCENT] [--data DIR] [--port-data DIR] [--force]\n"
    "DISC             your own Gran Turismo 2 disc: the folder that holds GT2.VOL, its .iso or its raw .bin. Read only; list prints one line a car\n"
    "CODE             the car's code, as list prints it\n"
    "PIECE            the car piece to make: that car's shape, wheels, first paint, name and physics; sounds and dashboard are the donor's\n"
    "--donor CAR      the car of your CD it grips, steers and sounds like (default viper)\n"
    "--id ID          the mod's id (default gt2-CODE)\n"
    "--name NAME      the car's name (default the disc's)\n"
    "--wheel-size PERCENT  how big the wheels are drawn, 50 to 150 (default 100)\n"
    "--data DIR       the game's data (default original)\n"
    "--port-data DIR  the port's data, for the masks (default data)\n"
    "--force          overwrite an existing piece\n";

static const char *const HELP_NFS3 =
    "usage: tnfs-studio nfs3 list DISC\n"
    "       tnfs-studio nfs3 import DISC COD PIECE [--donor CAR] [--id ID] [--name NAME]\n"
    "                                  [--wheel-size PERCENT] [--data DIR] [--port-data DIR] [--force]\n"
    "       tnfs-studio nfs3 dash DISC COD PIECE [--dials SPEED,RPM] [--data DIR] [--art DIR] [--force]\n"
    "       tnfs-studio nfs3 track DISC TRKnnn|NAME PIECE [--donor SLOT] [--id ID] [--name NAME] [--data DIR] [--force]\n"
    "DISC             your own Need for Speed III or High Stakes disc: the folder that holds GAMEDATA (III) or DATA (High Stakes),\n"
    "                 or its .iso. Read only; list prints one line a car\n"
    "COD              the car's folder under GAMEDATA/CARMODEL (High Stakes: DATA/CARS), as list names it\n"
    "PIECE            the car piece to make: that car's shape, colours, engine, names and photos, with everything else the donor's\n"
    "--dials S,RPM    High Stakes: what the painted dials end at, as 180,8000 (mph) or 260kmh,8000; known for BMW5\n"
    "--donor CAR      the car of your CD it grips, steers and sounds like (default viper)\n"
    "--id ID          the mod's id (default nfs3-COD)\n"
    "--wheel-size PERCENT  how big the wheels are drawn, 50 to 150 (default 100)\n"
    "--name NAME      the car's name (default the disc's, else COD)\n"
    "--data DIR       the game's data (default original)\n"
    "--port-data DIR  the port's data, for the masks (default data)\n"
    "--force          overwrite an existing piece\n"
    "dash             PIECE (a car piece or kit) gets its own cockpit: the car's dashboard and wheel from a Need for Speed III disc, with the\n"
    "                 gear stick and warning lights of the cockpit of the piece's dash_from car in --data\n"
    "--art DIR        dash: also write DIR/<stem>.png, the dashboard in true colour on a 1344 x 576 canvas, to paint a wide one on\n"
    "track            PIECE becomes a Studio project (project.ini, piece/): in your workspace's tracks folder My projects lists it; the game drives piece/\n"
    "TRKnnn           nfs3 track: a folder under GAMEDATA/TRACKS. The piece is a circuit with that road (bends, climbs, banking); its ground\n"
    "                 and roadside art are those of --donor SLOT, a track of your CD (default AL1). The id defaults to nfs3-trknnn\n"
    "NAME             nfs3 track: a folder of a High Stakes disc under DATA/TRACKS (PARK, AQUATICA...). The piece also takes the disc's land\n"
    "                 and its ground's pictures; the id defaults to hs-name\n";

static const char *const HELP_NFS2 =
    "usage: tnfs-studio nfs2 list DISC\n"
    "       tnfs-studio nfs2 track DISC TRnn PIECE [--donor SLOT] [--id ID] [--name NAME] [--data DIR] [--force]\n"
    "       tnfs-studio nfs2 import DISC COD PIECE [--donor CAR] [--id ID] [--name NAME] [--data DIR] [--port-data DIR] [--wheel-size PERCENT] [--force]\n"
    "       tnfs-studio nfs2 dash DISC COD PIECE [--paint RRGGBB] [--data DIR] [--art DIR] [--force]\n"
    "DISC             your own Need for Speed II SE disc: the folder that holds GAMEDATA, or its .iso. Read only; list prints one line a car\n"
    "track            PIECE becomes a Studio project (project.ini, piece/): in your workspace's tracks folder My projects lists it; the game drives piece/\n"
    "TRnn             track: a .COL under GAMEDATA/TRACKS/SE. The piece is a circuit with that road (bends, climbs, banking, width); its ground\n"
    "                 and roadside art are those of --donor SLOT, a track of your CD (default AL1). The id defaults to nfs2-trnn. Ramps too steep\n"
    "                 for the game are eased; a track that goes over itself is imported with a warning\n"
    "import           a new car piece in PIECE from the donor (--donor, default viper) with the car COD of the disc: mesh, wheels, picture,\n"
    "                 colours, gearbox, torque and top speed; mass and sounds stay the donor's\n"
    "dash             PIECE (a car piece or kit) gets its own cockpit: the car's dashboard, mirror and wheel from the disc, with the gear stick\n"
    "                 and warning lights of the cockpit of the piece's dash_from car in --data\n"
    "--paint RRGGBB   dash: the colour of the Mach III's bodywork (default A01818)\n"
    "--art DIR        dash: also write DIR/<stem>.png, the dashboard in true colour on a 1344 x 576 canvas, to paint a wide one on\n";

static const char *const HELP_OD1 =
    "usage: tnfs-studio od1 list DISC\n"
    "       tnfs-studio od1 import DISC COD PIECE [--donor CAR] [--id ID] [--name NAME]\n"
    "                                             [--data DIR] [--port-data DIR] [--force]\n"
    "DISC             your own Over Drivin' Skyline Memorial (PlayStation) disc: its folder, .iso or raw .bin. Read only; list prints one line a car\n"
    "COD              the car's code, as list prints it\n"
    "PIECE            the folder of the new car mod\n"
    "--donor CAR      the car it is made from (default viper)\n"
    "--id ID          the mod's id (default od1-COD)\n"
    "--name NAME      the car's name (default Skyline COD)\n"
    "--data DIR       the game's data (default original)\n"
    "--port-data DIR  the port's data, for the masks (default data)\n"
    "--force          overwrite an existing piece\n"
    "The car gets the disc's engine and gear change as engine.wav and shift.wav; horn, crashes and dashboard stay the donor's\n";

static const struct {
    const char *key, *text;
} HELP[] = {
    { "unpack", HELP_UNPACK },      { "export", HELP_UNPACK },        { "pack", HELP_PACK },
    { "import", HELP_PACK },        { "validate", HELP_VALIDATE },    { "slot", HELP_SLOT },
    { "slot list", HELP_SLOT_LIST }, { "slot replace", HELP_SLOT_REPLACE }, { "slot undo", HELP_SLOT_UNDO },
    { "track", HELP_TRACK_NEW },    { "track new", HELP_TRACK_NEW },  { "track kit", HELP_TRACK_KIT },  { "track build", HELP_TRACK_KIT },
     { "car", HELP_CAR },
    { "car new", HELP_CAR_NEW },    { "car card", HELP_CAR_CARD },    { "car import", HELP_CAR_IMPORT },
    { "car resize", HELP_CAR_RESIZE }, { "car texture", HELP_CAR_TEXTURE }, { "car wheel", HELP_CAR_WHEEL }, { "mod", HELP_MOD },
    { "mod pack", HELP_MOD },
    { "fam", HELP_FAM },            { "fam build", HELP_FAM },
    { "nfs2", HELP_NFS2 },          { "nfs2 list", HELP_NFS2 },   { "nfs2 import", HELP_NFS2 }, { "nfs2 track", HELP_NFS2 }, { "nfs2 dash", HELP_NFS2 },
    { "od1", HELP_OD1 },            { "od1 list", HELP_OD1 },   { "od1 import", HELP_OD1 },
    { "gt2", HELP_GT2 },            { "gt2 list", HELP_GT2 },     { "gt2 import", HELP_GT2 },
    { "nfs3", HELP_NFS3 },          { "nfs3 list", HELP_NFS3 },   { "nfs3 import", HELP_NFS3 },   { "nfs3 track", HELP_NFS3 },
};

static int asks_for_help(int argc, char **argv)
{
    for (int i = 2; i < argc; ++i)
        if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) return 1;
    return 0;
}

static const char *lookup(const char *key)
{
    for (size_t i = 0; i < sizeof HELP / sizeof HELP[0]; ++i)
        if (strcmp(HELP[i].key, key) == 0) return HELP[i].text;
    return NULL;
}

const char *studio_help_for(int argc, char **argv)
{
    if (argc < 2 || !asks_for_help(argc, argv)) return NULL;
    const char *command = argv[1];
    if (argc > 2 && argv[2][0] != '-') {
        char key[32];
        snprintf(key, sizeof key, "%s %s", command, argv[2]);
        const char *text = lookup(key);
        if (text != NULL) return text;
    }
    return lookup(command);
}
