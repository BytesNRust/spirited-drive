// See import_popup.h.
#include "colour_edit.h"
#include "import_popup.h"
#include "app_job.h"
#include "import_nfs_tracks.h"

extern "C" {
#include "aw6_list.h"
#include "formats/car_piece.h"
#include "formats/nfs3_fedata.h"
#include "disc_list.h"
#include "studio/nfs3.h"
#include "studio/car_import.h"
#include "sources.h"
}
#include "imgui.h"
#include "imgui_internal.h"
#include "ui_probe.h"
#include "help_marker.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace {

Aw6List g_list;   // read when the window comes up, freed when it goes
char g_why[200];  // why there is no list

// the ticked track being imported, in a thread (app_job.h). Its list is that one row over the folder's scan, which is read only; the list is not freed
// while it runs (read_list waits)
struct TrackImport {
    AppJob job;
    Aw6List list;
    Aw6Row row;
    char aw6[APP_PATH], cd[APP_PATH], data[APP_PATH], tracks[APP_PATH + 16];
    bool pending;   // started, its result not taken yet
};
TrackImport g_track;

// the folder's scan for the list, in a thread: it reads and judges every track
struct Aw6Read {
    AppJob job;
    Aw6List list;
    char aw6[APP_PATH], cd[APP_PATH], why[200];
    bool wanted, pending;   // the list is still to come; a scan was started and not taken yet
};
Aw6Read g_scan;

void scan_work(void *arg)
{
    Aw6Read &j = *static_cast<Aw6Read *>(arg);
    app_job_slow();
    if (aw6_list_open(j.aw6, j.cd, &j.list, j.why, sizeof j.why)) j.why[0] = '\0';
}

// every frame while the list is wanted
void scan_poll(App *a)
{
    bool fresh = false;
    if (!g_scan.pending) {
        snprintf(g_scan.aw6, sizeof g_scan.aw6, "%s", a->source[SOURCE_AW6]);
        snprintf(g_scan.cd, sizeof g_scan.cd, "%s", a->export_src.cd);
        g_scan.pending = fresh = true;
        if (!app_job_start(&g_scan.job, scan_work, &g_scan)) scan_work(&g_scan);
    }
    if (fresh ? app_job_running_after(&g_scan.job, 200) : app_job_running(&g_scan.job)) return;   // a quick disk answers in the same frame
    g_scan.pending = false;
    if (strcmp(g_scan.aw6, a->source[SOURCE_AW6]) != 0 || strcmp(g_scan.cd, a->export_src.cd) != 0) {
        aw6_list_free(&g_scan.list);   // the folders changed meanwhile: scanned again at the next frame
        return;
    }
    g_scan.wanted = false;
    g_list = g_scan.list;
    g_scan.list = {};
    snprintf(g_why, sizeof g_why, "%s", g_scan.why);
}


void read_list(App *a)
{
    app_job_wait(&g_track.job);
    aw6_list_free(&g_list);
    g_why[0] = '\0';
    g_scan.wanted = false;
    if (a->source[SOURCE_AW6][0] == '\0') snprintf(g_why, sizeof g_why, "Choose your Action Ware 6 folder in Settings first: the folder with tracks1 and tracks2.");
    else if (a->workspace[0] == '\0') snprintf(g_why, sizeof g_why, "Choose a workspace first.");
    else if (!a->cd_found) snprintf(g_why, sizeof g_why, "Imported tracks are made over the game's own: choose your CD's folder in Settings first.");
    else g_scan.wanted = true;
}

void track_import_work(void *arg)
{
    TrackImport &j = *static_cast<TrackImport *>(arg);
    const Aw6From from = { j.aw6, j.cd, j.data };
    (void)aw6_list_import_next(&j.list, &from, j.tracks);
}

// the next ticked row started; false when it cannot be
bool track_import_start(App *a)
{
    char why[200];
    if (!app_workspace_ready(a, why, sizeof why)) {
        snprintf(g_why, sizeof g_why, "%s", why);
        return false;
    }
    int i = 0;
    while (i < g_list.count && (!g_list.row[i].ticked || g_list.row[i].state[0] != '\0' || g_list.row[i].result[0] != '\0')) ++i;
    if (i == g_list.count) return false;
    g_track.row = g_list.row[i];
    g_track.list = g_list;
    g_track.list.row = &g_track.row, g_track.list.count = 1;
    snprintf(g_track.aw6, sizeof g_track.aw6, "%s", a->source[SOURCE_AW6]);
    snprintf(g_track.cd, sizeof g_track.cd, "%s", a->export_src.cd);
    snprintf(g_track.data, sizeof g_track.data, "%s", a->export_src.data);
    snprintf(g_track.tracks, sizeof g_track.tracks, "%s/tracks", a->workspace);
    g_track.pending = app_job_start(&g_track.job, track_import_work, &g_track);
    if (!g_track.pending) snprintf(g_why, sizeof g_why, "the import could not start");
    return g_track.pending;
}

// every frame while importing: one row at a time
void import_one(App *a)
{
    if (g_track.pending) {
        if (app_job_running(&g_track.job)) return;
        g_track.pending = false;
        for (int i = 0; i < g_list.count; ++i)
            if (g_list.row[i].entry == g_track.row.entry && g_list.row[i].tri == g_track.row.tri) {
                snprintf(g_list.row[i].result, sizeof g_list.row[i].result, "%s", g_track.row.result);
                g_list.row[i].ticked = g_track.row.ticked;
            }
        app_workspace_refresh(a);
        a->library_stale = 1;
    }
    if (aw6_list_waiting(&g_list) > 0 && track_import_start(a)) return;
    a->import_running = 0;
    int in = 0;
    for (int i = 0; i < g_list.count; ++i) in += strncmp(g_list.row[i].result, "imported", 8) == 0;
    snprintf(a->status, sizeof a->status, "%d track%s imported from Action Ware 6", in, in == 1 ? "" : "s");
}

void rows(App *a)
{
    const ImVec2 size(860.0f, 360.0f);
    if (!ImGui::BeginTable("import", 6, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_ScrollY, size)) return;
    ImGui::TableSetupScrollFreeze(0, 1);
    ImGui::TableSetupColumn("##chosen", ImGuiTableColumnFlags_WidthFixed, ImGui::GetFrameHeight());
    ImGui::TableSetupColumn("Title", ImGuiTableColumnFlags_WidthStretch, 1.4f);
    ImGui::TableSetupColumn("Author", ImGuiTableColumnFlags_WidthStretch, 2.4f);
    ImGui::TableSetupColumn("Base", ImGuiTableColumnFlags_WidthStretch, 0.5f);
    ImGui::TableSetupColumn("Stages", ImGuiTableColumnFlags_WidthStretch, 0.6f);
    ImGui::TableSetupColumn("State", ImGuiTableColumnFlags_WidthStretch, 2.0f);
    ImGui::TableHeadersRow();
    for (int i = 0; i < g_list.count; ++i) {
        Aw6Row &r = g_list.row[i];
        const Aw6Entry &e = g_list.scan.entry[r.entry];
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::PushID(i);
        ImGui::BeginDisabled(r.state[0] != '\0' || r.result[0] != '\0' || a->import_running != 0);
        bool ticked = r.ticked != 0;
        if (ImGui::Checkbox("##tick", &ticked)) r.ticked = ticked;
        char probe[32];
        snprintf(probe, sizeof probe, "import_row_%d", i);
        ui_probe(probe);
        ImGui::EndDisabled();
        ImGui::PopID();
        ImGui::TableNextColumn();
        ImGui::TextWrapped("%s", e.title);   // a long one takes two lines: read whole
        snprintf(probe, sizeof probe, "import_title_%d", i);
        ui_probe(probe);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s/%s", e.folder, e.tri[r.tri].file);
        ImGui::TableNextColumn();
        ImGui::TextUnformatted(e.author);
        snprintf(probe, sizeof probe, "import_author_%d", i);
        ui_probe(probe);
        ImGui::TableNextColumn();
        ImGui::TextUnformatted(r.base);
        ImGui::TableNextColumn();
        ImGui::TextUnformatted(r.stages);
        ImGui::TableNextColumn();
        const char *state = r.result[0] != '\0' ? r.result : r.state[0] != '\0' ? r.state : "ready";
        ImGui::TextWrapped("%s", state);   // a refusal says why: read whole
    }
    ImGui::EndTable();
}

// --- cars of a disc: Need for Speed III, II SE, Over Drivin'

struct CarSource {
    int source;                  // SOURCE_*
    const char *probe;           // the start of its probes' names
    const char *title, *from;    // the tab, and the status line's "imported from"
    const char *choose;          // said without its folder
    DiscList list;               // read when its tab first comes up
    SDL_Texture **pics;          // a showroom picture a row, NULL where the disc has none
    char why[200];
    int read;
};

CarSource g_disc[DISC_KINDS] = {
    { SOURCE_NFS3, "nfs3", "NFS III cars", "Need for Speed III", "Choose your Need for Speed III folder in Settings first: the disc, or the folder that holds GAMEDATA.", {}, nullptr, "", 0 },
    { SOURCE_NFS2, "nfs2", "NFS II SE cars", "Need for Speed II SE", "Choose your Need for Speed II SE folder in Settings first: the disc, or the folder that holds GAMEDATA.", {}, nullptr, "", 0 },
    { SOURCE_OD1, "od1", "Over Drivin' cars", "Over Drivin'", "Choose your Over Drivin' Skyline Memorial folder in Settings first: the folder with the disc's image or its files.", {}, nullptr, "", 0 },
    { SOURCE_GT2, "gt2", "Gran Turismo 2 cars", "Gran Turismo 2", "Choose your Gran Turismo 2 folder in Settings first: the folder with GT2.VOL, or the disc's image.", {}, nullptr, "", 0 },
};
int g_donor;                 // car_piece_word_of_model
int g_wheel_size = 100;
char g_find[48];                                 // Gran Turismo 2 has hundreds of cars: the list shows those that match

// `text` in the car's name or code, whatever the case
bool matches(const DiscCar &car, const char *text)
{
    return text[0] == '\0' || ImStristr(car.name, nullptr, text, nullptr) != nullptr || ImStristr(car.code, nullptr, text, nullptr) != nullptr;
}
int g_keep_interior;                             // High Stakes: the choice, and the glass of a car whose cabin is left out
int g_glass = CAR_GLASS_TEXTURE;
float g_glass_rgb[3] = { 128 / 255.0f, 130 / 255.0f, 136 / 255.0f };   // nfs3_interior_default

CarInterior chosen_interior(const App *a)
{
    CarInterior in = { g_keep_interior, g_glass, {}, a->glass_png };
    for (int i = 0; i < 3; ++i) in.colour[i] = (unsigned char)(g_glass_rgb[i] * 255.0f + 0.5f);
    return in;
}

// «Interior» and «Glass», shaded on a disc with no High Stakes car
void interior_controls(App *a, const CarSource &c)
{
    bool high_stakes = false;
    for (int i = 0; i < c.list.count; ++i) high_stakes = high_stakes || c.list.row[i].car.high_stakes != 0;
    const char *const why = high_stakes ? nullptr : "Only High Stakes cars keep their cabin apart: these have it inside the body.";
    static const char *const INTERIOR[] = { "Discard", "Keep" };
    static const char *const INTERIOR_PROBE[] = { "nfs3_interior_discard", "nfs3_interior_keep" };
    static const char *const GLASS[] = { "Colour", "Texture", "Own picture" };
    static const char *const GLASS_PROBE[] = { "nfs3_glass_colour", "nfs3_glass_texture", "nfs3_glass_picture" };
    ImGui::BeginDisabled(!high_stakes || a->import_running != 0);
    ImGui::SetNextItemWidth(160.0f);
    if (ImGui::BeginCombo("Interior", INTERIOR[g_keep_interior])) {
        for (int i = 0; i < 2; ++i) {
            if (ImGui::Selectable(INTERIOR[i], i == g_keep_interior)) g_keep_interior = i;
            ui_probe(INTERIOR_PROBE[i]);
        }
        ImGui::EndCombo();
    }
    ui_probe("nfs3_interior");
    ImGui::EndDisabled();
    why_disabled(why);
    ImGui::SameLine();
    help_marker("Discard leaves out the cabin and the driver and paints the windows, as the game's own cars have them; an open car keeps its cabin. "
                "Keep shows the cabin through clear glass.");
    if (!high_stakes || g_keep_interior) return;
    ImGui::BeginDisabled(a->import_running != 0);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(160.0f);
    if (ImGui::BeginCombo("Glass", GLASS[g_glass])) {
        for (int i = 0; i < 3; ++i) {
            if (ImGui::Selectable(GLASS[i], i == g_glass)) g_glass = i;
            ui_probe(GLASS_PROBE[i]);
        }
        ImGui::EndCombo();
    }
    ui_probe("nfs3_glass");
    if (g_glass == CAR_GLASS_COLOUR) {
        ImGui::SameLine();
        colour_edit("##glass_rgb", g_glass_rgb, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel);
    } else if (g_glass == CAR_GLASS_PICTURE) {
        ImGui::SetNextItemWidth(ImGui::GetFontSize() * 14);
        ImGui::InputText("##glass_png", a->glass_png, sizeof a->glass_png);
        ui_probe("nfs3_glass_png");
        ImGui::SameLine();
        if (ImGui::Button("Choose...##glass")) a->import_dialog = 7;
    }
    ImGui::EndDisabled();
}

void cars_free()
{
    for (CarSource &c : g_disc) {
        for (int i = 0; c.pics != nullptr && i < c.list.count; ++i) SDL_DestroyTexture(c.pics[i]);
        free(c.pics);
        c.pics = nullptr;
        disc_list_free(&c.list);
        c.read = 0;
    }
}

bool g_reading;   // the window said it is reading in this frame

void reading(const char *what)
{
    g_reading = true;
    ImGui::Text("%s %c", what, "|/-\\"[static_cast<int>(ImGui::GetTime() * 8.0) & 3]);
    ui_probe("import_reading");
}

// a picture of at most 144 x 90, its pixels averaged down from the slide
struct Pic {
    uint8_t *rgb;
    int w, h;
};

Pic thumbnail(const char *disc, const char *code)
{
    int w = 0, h = 0;
    uint8_t *rgb = nfs3_disc_photo(disc, code, &w, &h);
    if (rgb == nullptr) return {};
    const int tw = 144, th = h * tw / w > 90 ? 90 : h * tw / w > 0 ? h * tw / w : 1;
    uint8_t *small = (uint8_t *)malloc((size_t)tw * th * 3);
    if (small != nullptr) nfs3_picture_cover(rgb, w, h, small, tw, th);
    free(rgb);
    return { small, tw, th };
}

// a disc's cars and their pictures, read in a thread: every car of the disc is opened. One at a time (disc_list_open); the textures are made by the window
struct DiscRead {
    AppJob job;
    DiscList list;
    Pic *pics;
    int kind;
    char disc[APP_PATH], why[200];
    bool pending;   // started, not taken yet
};
DiscRead g_disc_read;

void disc_read_work(void *arg)
{
    DiscRead &j = *static_cast<DiscRead *>(arg);
    app_job_slow();
    if (!disc_list_open(j.kind, j.disc, &j.list, j.why, sizeof j.why)) return;
    j.why[0] = '\0';
    if (j.kind != DISC_NFS3) return;
    j.pics = (Pic *)calloc((size_t)j.list.count, sizeof *j.pics);
    for (int i = 0; j.pics != nullptr && i < j.list.count; ++i) j.pics[i] = thumbnail(j.disc, j.list.row[i].car.code);
}

// what the thread made moved into the tab, or dropped with `c` null
void disc_read_take(CarSource *c, SDL_Renderer *ren)
{
    DiscRead &j = g_disc_read;
    if (c != nullptr) {
        c->list = j.list;
        snprintf(c->why, sizeof c->why, "%s", j.why);
        c->read = 1;
        if (j.pics != nullptr) c->pics = (SDL_Texture **)calloc((size_t)j.list.count, sizeof *c->pics);
    }
    for (int i = 0; j.pics != nullptr && i < j.list.count; ++i) {
        const Pic &p = j.pics[i];
        if (c != nullptr && c->pics != nullptr && p.rgb != nullptr) {
            c->pics[i] = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGB24, SDL_TEXTUREACCESS_STATIC, p.w, p.h);
            if (c->pics[i] != nullptr) SDL_UpdateTexture(c->pics[i], nullptr, p.rgb, p.w * 3);
        }
        free(p.rgb);
    }
    free(j.pics);
    j.pics = nullptr;
    if (c == nullptr) disc_list_free(&j.list);
    j.list = {};
    j.pending = false;
}

// every frame until the tab has been read
void cars_read(App *a, SDL_Renderer *ren, int kind)
{
    CarSource &c = g_disc[kind];
    const char *const disc = a->source[c.source];
    c.why[0] = '\0';
    if (disc[0] == '\0') snprintf(c.why, sizeof c.why, "%s", c.choose);
    else if (a->workspace[0] == '\0') snprintf(c.why, sizeof c.why, "Choose a workspace first.");
    else if (!a->cd_found) snprintf(c.why, sizeof c.why, "Imported cars are made over the game's own: choose your CD's folder in Settings first.");
    if (c.why[0] != '\0') {
        c.read = 1;
        return;
    }
    DiscRead &j = g_disc_read;
    bool fresh = false;
    if (!j.pending) {
        j.kind = kind;
        snprintf(j.disc, sizeof j.disc, "%s", disc);
        j.pending = fresh = true;
        if (!app_job_start(&j.job, disc_read_work, &j)) disc_read_work(&j);
    }
    if (fresh ? app_job_running_after(&j.job, 200) : app_job_running(&j.job)) return;   // a quick disk answers in the same frame
    disc_read_take(j.kind == kind && strcmp(j.disc, disc) == 0 ? &c : nullptr, ren);
}

// the ticked row being converted, in a thread (app_job.h): a car takes seconds, more on a slow disk. All it reads is its own copy, so the popup and its
// list go on as they were meanwhile; `list` is that one row
struct CarImport {
    AppJob job;
    DiscList list;
    DiscRow row;
    char disc[APP_PATH], cd[APP_PATH], port[APP_PATH], cars[APP_PATH + 16], png[APP_PATH];
    const char *donor;
    int wheel_size, kind;
    CarInterior interior;
    bool pending;   // started, its result not taken yet
};
CarImport g_car;

void car_import_work(void *arg)
{
    CarImport &j = *static_cast<CarImport *>(arg);
    (void)disc_list_import_next(&j.list, j.disc, j.cd, j.port, j.cars, j.donor, j.wheel_size, &j.interior);
}

// the next ticked row started; false when it cannot be
bool car_import_start(App *a, int kind)
{
    CarSource &c = g_disc[kind];
    char why[200];
    if (!app_workspace_ready(a, why, sizeof why)) {
        snprintf(c.why, sizeof c.why, "%s", why);
        return false;
    }
    int i = 0;
    while (i < c.list.count && (!c.list.row[i].ticked || c.list.row[i].result[0] != '\0' || c.list.row[i].car.why[0] != '\0')) ++i;
    if (i == c.list.count) return false;
    g_car.row = c.list.row[i];
    g_car.list = c.list;
    g_car.list.row = &g_car.row, g_car.list.count = 1;
    snprintf(g_car.disc, sizeof g_car.disc, "%s", a->source[c.source]);
    snprintf(g_car.cd, sizeof g_car.cd, "%s", a->export_src.cd);
    snprintf(g_car.port, sizeof g_car.port, "%s", a->data_dir);
    snprintf(g_car.cars, sizeof g_car.cars, "%s/cars", a->workspace);
    g_car.donor = car_piece_word_of_model(g_donor), g_car.wheel_size = g_wheel_size, g_car.kind = kind;
    g_car.interior = chosen_interior(a);
    snprintf(g_car.png, sizeof g_car.png, "%s", a->glass_png);
    g_car.interior.png = g_car.png;
    g_car.pending = app_job_start(&g_car.job, car_import_work, &g_car);
    if (!g_car.pending) snprintf(c.why, sizeof c.why, "the import could not start");
    return g_car.pending;
}

// every frame while importing: one row at a time
void import_one_car(App *a, int kind)
{
    if (g_car.pending) {
        if (app_job_running(&g_car.job)) return;
        g_car.pending = false;
        CarSource &done = g_disc[g_car.kind];
        // by its code: a popup closed by a question of the window's reads its list anew
        for (int i = 0; i < done.list.count; ++i)
            if (strcmp(done.list.row[i].car.code, g_car.row.car.code) == 0) {
                snprintf(done.list.row[i].result, sizeof done.list.row[i].result, "%s", g_car.row.result);
                done.list.row[i].ticked = g_car.row.ticked;
            }
        app_workspace_refresh(a);
        a->library_stale = 1;
    }
    CarSource &c = g_disc[kind];
    if (disc_list_waiting(&c.list) > 0 && car_import_start(a, kind)) return;
    a->import_running = 0;
    int in = 0;
    for (int i = 0; i < c.list.count; ++i) in += strncmp(c.list.row[i].result, "imported", 8) == 0;
    snprintf(a->status, sizeof a->status, "%d car%s imported from %s", in, in == 1 ? "" : "s", c.from);
}

void car_rows(App *a, CarSource &c)
{
    const bool search = c.source == SOURCE_GT2;
    if (search) {
        ImGui::SetNextItemWidth(320.0f);
        ImGui::InputTextWithHint("##find", "Search", g_find, sizeof g_find);
        ui_probe("gt2_find");
    }
    const ImVec2 size(860.0f, search ? 360.0f - ImGui::GetFrameHeightWithSpacing() : 360.0f);
    if (!ImGui::BeginTable("cars", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_ScrollY, size)) return;
    ImGui::TableSetupScrollFreeze(0, 1);
    ImGui::TableSetupColumn("##chosen", ImGuiTableColumnFlags_WidthFixed, ImGui::GetFrameHeight());
    ImGui::TableSetupColumn("Picture", ImGuiTableColumnFlags_WidthFixed | (c.pics == nullptr ? ImGuiTableColumnFlags_Disabled : 0), 144.0f);
    ImGui::TableSetupColumn("Car", ImGuiTableColumnFlags_WidthStretch, 1.6f);
    ImGui::TableSetupColumn("State", ImGuiTableColumnFlags_WidthStretch, 2.0f);
    ImGui::TableHeadersRow();
    for (int i = 0; i < c.list.count; ++i) {
        DiscRow &r = c.list.row[i];
        if (search && !matches(r.car, g_find)) continue;
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::PushID(i);
        ImGui::BeginDisabled(r.car.why[0] != '\0' || r.result[0] != '\0' || a->import_running != 0);
        bool ticked = r.ticked != 0;
        if (ImGui::Checkbox("##tick", &ticked)) r.ticked = ticked;
        char probe[32];
        snprintf(probe, sizeof probe, "%s_row_%d", c.probe, i);
        ui_probe(probe);
        ImGui::EndDisabled();
        ImGui::PopID();
        ImGui::TableNextColumn();
        float w = 0, h = 0;
        if (c.pics != nullptr && c.pics[i] != nullptr && SDL_GetTextureSize(c.pics[i], &w, &h)) ImGui::Image((ImTextureID)c.pics[i], ImVec2(w, h));
        ImGui::TableNextColumn();
        ImGui::TextWrapped("%s", r.car.name);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", r.car.code);
        ImGui::TableNextColumn();
        ImGui::TextWrapped("%s", r.result[0] != '\0' ? r.result : r.car.why[0] != '\0' ? r.car.why : "ready");
    }
    ImGui::EndTable();
}

// the tab's text and controls above Close; 1 when it has the list
bool cars_tab(App *a, int kind)
{
    CarSource &c = g_disc[kind];
    char probe[32];
    if (c.why[0] != '\0') {
        ImGui::TextUnformatted(c.why);
        ui_probe("import_why");
        if (ImGui::Button("Settings")) a->settings_dialog = 1, a->import_tracks = 0;
        ui_probe("import_settings");
        ImGui::SameLine();
        return false;
    }
    car_rows(a, c);
    ImGui::BeginDisabled(a->import_running != 0);
    ImGui::SetNextItemWidth(160.0f);
    if (ImGui::BeginCombo("Grips and sounds like", car_piece_word_of_model(g_donor))) {
        for (int i = 0; car_piece_word_of_model(i) != nullptr; ++i)
            if (ImGui::Selectable(car_piece_word_of_model(i), i == g_donor)) g_donor = i;
        ImGui::EndCombo();
    }
    snprintf(probe, sizeof probe, "%s_donor", c.probe);
    ui_probe(probe);
    if (kind != DISC_OD1) {
        ImGui::SameLine();
        ImGui::SetNextItemWidth(160.0f);
        ImGui::SliderInt("Wheel size", &g_wheel_size, CAR_IMPORT_WHEEL_SIZE_MIN, CAR_IMPORT_WHEEL_SIZE_MAX, "%d %%", ImGuiSliderFlags_AlwaysClamp);
        snprintf(probe, sizeof probe, "%s_wheel_size", c.probe);
        ui_probe(probe);
    }
    ImGui::EndDisabled();
    if (kind == DISC_NFS3) interior_controls(a, c);
    const int waiting = disc_list_waiting(&c.list);
    if (a->import_running) ImGui::Text("Importing, %d to go... %c", waiting, "|/-\\"[static_cast<int>(ImGui::GetTime() * 8.0) & 3]);
    else ImGui::TextUnformatted("Imported cars appear in My projects, to retouch like a clone.");
    char label[48];
    snprintf(label, sizeof label, "Import %d car%s###go", waiting, waiting == 1 ? "" : "s");
    // a picture still to be chosen: nothing to paint the glass with
    const bool no_picture = kind == DISC_NFS3 && !g_keep_interior && g_glass == CAR_GLASS_PICTURE && a->glass_png[0] == '\0';
    ImGui::BeginDisabled(waiting == 0 || a->import_running != 0 || no_picture);
    if (ImGui::Button(label)) a->import_running = 1;
    snprintf(probe, sizeof probe, "%s_go", c.probe);
    ui_probe(probe);
    ImGui::EndDisabled();
    ImGui::SameLine();
    return true;
}

}   // namespace

void import_popup_close()
{
    app_job_wait(&g_car.job);
    g_car.pending = false;
    app_job_wait(&g_track.job);
    g_track.pending = false;
    nfs_tracks_close();
}

int import_popup_reading(void)
{
    return g_reading;
}

void import_popup(App *a, SDL_Renderer *ren)
{
    g_reading = false;
    static const char *const NAME = "Import";
    static int tab;   // 0 Action Ware 6, then 1 + DISC_*, then the NFS tracks: the one whose import runs
    const int tracks_tab = 1 + DISC_KINDS;
    const bool want = a->import_tracks != 0 && a->kind == APP_KIND_NONE && !a->settings_dialog && a->confirm == APP_ACT_NONE && a->open_error[0] == '\0';
    if (want && !ImGui::IsPopupOpen(NAME)) ImGui::OpenPopup(NAME);
    // centred every frame: it grows when a list comes in, and must not grow past the bottom of the screen
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    // a tab with no folder chosen has three lines: not a strip
    ImGui::SetNextWindowSizeConstraints(ImVec2(0.0f, 200.0f * ImGui::GetFontSize() / 13.0f), ImVec2(FLT_MAX, FLT_MAX));
    if (!ImGui::BeginPopupModal(NAME, nullptr, ImGuiWindowFlags_AlwaysAutoResize)) return;
    ui_probe_rect("import_window", ImGui::GetWindowPos().x, ImGui::GetWindowPos().y, ImGui::GetWindowSize().x, ImGui::GetWindowSize().y);
    if (!want) {
        ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
        return;
    }
    if (ImGui::IsWindowAppearing()) read_list(a), cars_free(), nfs_tracks_free();
    else if (a->import_running) tab == 0 ? import_one(a) : tab == tracks_tab ? nfs_tracks_import_one(a) : import_one_car(a, tab - 1);
    // with no Action Ware 6, the first car disc that is set comes up
    int first = -1;
    for (int k = DISC_KINDS - 1; ImGui::IsWindowAppearing() && a->source[SOURCE_AW6][0] == '\0' && k >= 0; --k)
        if (a->source[g_disc[k].source][0] != '\0') first = k;
    if (ImGui::BeginTabBar("import_from")) {
        ImGui::BeginDisabled(a->import_running != 0);
        const bool aw6 = ImGui::BeginTabItem("Action Ware 6 tracks");
        ui_probe("import_tab_aw6");
        if (aw6) tab = 0;
        ImGui::EndDisabled();
        if (aw6) ImGui::EndTabItem();
        for (int k = 0; k < DISC_KINDS; ++k) {
            ImGui::BeginDisabled(a->import_running != 0);
            const bool open = ImGui::BeginTabItem(g_disc[k].title, nullptr, first == k ? ImGuiTabItemFlags_SetSelected : 0);
            char probe[32];
            snprintf(probe, sizeof probe, "import_tab_%s", g_disc[k].probe);
            ui_probe(probe);
            if (open) tab = 1 + k;
            ImGui::EndDisabled();
            if (open) ImGui::EndTabItem();
        }
        ImGui::BeginDisabled(a->import_running != 0);
        const bool nfs_tracks = ImGui::BeginTabItem("Need for Speed tracks");
        ui_probe("import_tab_nfstrk");
        if (nfs_tracks) tab = tracks_tab;
        ImGui::EndDisabled();
        if (nfs_tracks) ImGui::EndTabItem();
        ImGui::EndTabBar();
    }
    if (tab == tracks_tab) {
        nfs_tracks_tab(a);
    } else if (tab > 0) {
        if (!g_disc[tab - 1].read) cars_read(a, ren, tab - 1);
        if (g_disc[tab - 1].read) cars_tab(a, tab - 1);
        else reading("Reading the disc...");
    } else if (g_scan.wanted && (scan_poll(a), g_scan.wanted)) {
        reading("Reading the folder...");
    } else if (g_why[0] != '\0') {
        ImGui::TextUnformatted(g_why);
        ui_probe("import_why");
        if (ImGui::Button("Settings")) a->settings_dialog = 1, a->import_tracks = 0;
        ui_probe("import_settings");
        ImGui::SameLine();
    } else {
        rows(a);
        const int waiting = aw6_list_waiting(&g_list);
        if (a->import_running) ImGui::Text("Importing, %d to go... %c", waiting, "|/-\\"[static_cast<int>(ImGui::GetTime() * 8.0) & 3]);
        else ImGui::TextUnformatted("Imported tracks appear in My projects. Their road cannot be edited.");
        char label[48];
        snprintf(label, sizeof label, "Import %d track%s###go", waiting, waiting == 1 ? "" : "s");
        ImGui::BeginDisabled(waiting == 0 || a->import_running != 0);
        if (ImGui::Button(label)) a->import_running = 1;
        ui_probe("import_go");
        ImGui::EndDisabled();
        ImGui::SameLine();
    }
    ImGui::BeginDisabled(a->import_running != 0);
    if (ImGui::Button("Close") || (!a->import_running && ImGui::IsKeyPressed(ImGuiKey_Escape, false))) a->import_tracks = 0;
    ui_probe("import_close");
    ImGui::EndDisabled();
    if (a->import_tracks == 0) {
        aw6_list_free(&g_list);
        cars_free();
        nfs_tracks_free();
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}
