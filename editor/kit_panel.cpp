// The Card of a whole track (track_kit_project.h): what it is and what it was made from. Its road, scenery and pictures are files.
#include "kit_panel_internal.h"
#include "help_marker.h"
#include "step_nav.h"
#include "ui_probe.h"

#include <cstdio>
#include <cstring>

const char *const PANEL_KIT = "Whole track";

namespace {

const char *base_name(const char *traits)
{
    return strcmp(traits, "alpine") == 0 ? "Alpine" : strcmp(traits, "city") == 0 ? "City" : strcmp(traits, "coastal") == 0 ? "Coastal" : "no track";
}

// mod.ini's name= is printable ASCII: nothing else gets into the box
int name_chars(ImGuiInputTextCallbackData *data)
{
    return data->EventChar < 0x20 || data->EventChar > 0x7e;
}

// the times of day of an imported track: one box each, written back in the order mod.ini lists them
void import_times(App *a)
{
    ModInfo *m = &a->kit_info;
    static const char *const WORD[] = { "dawn", "day", "dusk" };
    static const char *const LABEL[] = { "Dawn", "Day", "Dusk" };
    static const char *const PROBE[] = { "import_dawn", "import_day", "import_dusk" };
    bool on[3], changed = false;
    for (int i = 0; i < 3; ++i) on[i] = strstr(m->times, WORD[i]) != nullptr;
    ImGui::TextUnformatted("Times of day");
    ImGui::SameLine();
    help_marker("When the track can be raced: one at least. Dawn and Dusk need the dusk pictures, which not every imported track has.");
    for (int i = 0; i < 3; ++i) {
        ImGui::BeginDisabled(i != 1 && !a->aw6_dusk);
        if (i > 0) ImGui::SameLine();
        if (ImGui::Checkbox(LABEL[i], &on[i])) changed = true;
        ui_probe(PROBE[i]);
        ImGui::EndDisabled();
    }
    if (!changed) return;
    m->times[0] = '\0';
    for (int i = 0; i < 3; ++i)
        if (on[i]) snprintf(m->times + strlen(m->times), sizeof m->times - strlen(m->times), "%s%s", m->times[0] != '\0' ? "," : "", WORD[i]);
    a->aw6_edited = 1;
}

// a track made from another program's file: its card (name, description and times of day can be changed; the author stays) and what the conversion changed
void import_card(App *a)
{
    ModInfo *m = &a->kit_info;
    ImGui::TextUnformatted("Name");
    if (ImGui::InputText("##import_name", m->name, sizeof m->name, ImGuiInputTextFlags_AutoSelectAll | ImGuiInputTextFlags_CallbackCharFilter, name_chars)) a->aw6_edited = 1;
    ui_probe("import_name");
    ImGui::TextUnformatted("Description");
    if (ImGui::InputText("##import_description", m->description, sizeof m->description)) a->aw6_edited = 1;
    ui_probe("import_description");
    import_times(a);
    if (m->author[0] != '\0') {   // the credits of the imported track: shown, never typed
        ImGui::Text("By %s", m->author);
        ImGui::SameLine();
        help_marker("Comes from the imported track and stays with it, also in the zip you share.");
        ui_probe("import_author_help");
    }
    ImGui::Text("Id  %s", m->id);
    ImGui::Text("Stem  %s", m->stem);
    ImGui::Text("%s  %s", strcmp(m->kind, "circuit") == 0 ? "Circuit, laps" : "Stages", strcmp(m->kind, "circuit") == 0 ? m->laps : m->segments);
    ImGui::Text("Imported");
    ImGui::SameLine();
    help_marker("The road is the one of the imported file and cannot be edited here; its name, description and times of day can. The scenery is not imported. Drive and Deliver > Install for testing build it; "
                "sharing it comes later.");
    if (a->aw6_clamped > 0) ImGui::TextWrapped("%d terrain points were moved to fit the game's format.", a->aw6_clamped);
    if (a->aw6_ring_gap_m > 0) ImGui::TextWrapped("The circuit does not close by %u m: there is a jump at the start line.", a->aw6_ring_gap_m);
    ImGui::TextDisabled("%s", a->dir);
    ui_probe("import_card");
}

// the clone's card, typed as an own track's (panels.cpp card_fields); each is written into mod.ini when the box is left, as the Gameplay step's are
struct CardLines {
    char dir[sizeof App::dir] = "";
    ModInfo seen = {};   // the card as the boxes were last read from it
    char name[MOD_INI_NAME_MAX + 1] = "", author[MOD_INI_AUTHOR_MAX + 1] = "", description[sizeof ModInfo::description] = "";
    char why[APP_MSG] = "";
    bool stale = true;   // a refused value: the box shows the card's again

    void follow(const App *a)
    {
        const ModInfo &m = a->kit_info;
        if (!stale && std::strcmp(dir, a->dir) == 0 && std::strcmp(seen.name, m.name) == 0 && std::strcmp(seen.author, m.author) == 0 && std::strcmp(seen.description, m.description) == 0) return;
        if (std::strcmp(dir, a->dir) != 0) why[0] = '\0';
        std::snprintf(dir, sizeof dir, "%s", a->dir);
        std::snprintf(name, sizeof name, "%s", m.name);
        std::snprintf(author, sizeof author, "%s", m.author);
        std::snprintf(description, sizeof description, "%s", m.description);
        seen = m;
        stale = false;
    }
};

// mod.ini's name= is printable ASCII: nothing else gets into the box
int plain_name_only(ImGuiInputTextCallbackData *data)
{
    return data->EventChar < 0x20 || data->EventChar > 0x7e;
}

void card_keep(App *a, CardLines &l, const char *key, const char *value)
{
    if (app_kit_card_set(a, key, value, l.why, sizeof l.why)) l.why[0] = '\0';
    else l.stale = true;   // the reason stays
}

void card_boxes(App *a)
{
    static CardLines l;
    l.follow(a);
    if (!ImGui::BeginTable("##card", 4)) return;   // one row: the plan below keeps its height
    ImGui::TableNextColumn();
    gameplay_label("Name", "card_name_help", "The name players see in the menus: plain letters, digits and signs (no accents).");
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::InputText("##card_name", l.name, sizeof l.name, ImGuiInputTextFlags_AutoSelectAll | ImGuiInputTextFlags_CallbackCharFilter, plain_name_only);
    const bool name_done = ImGui::IsItemDeactivatedAfterEdit();
    ui_probe("card_name");
    if (name_done) card_keep(a, l, "name", l.name);
    ImGui::TableNextColumn();
    gameplay_label("Author", "card_author_help", "Your name or nickname, shown with the track.");
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::InputText("##card_author", l.author, sizeof l.author);
    const bool author_done = ImGui::IsItemDeactivatedAfterEdit();
    ui_probe("card_author");
    if (author_done) card_keep(a, l, "author", l.author);
    ImGui::TableNextColumn();
    gameplay_label("Description", "card_description_help", "A line or two about the track, shown with it in the catalogue.");
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::InputText("##card_description", l.description, sizeof l.description);
    const bool description_done = ImGui::IsItemDeactivatedAfterEdit();
    ui_probe("card_description");
    if (description_done) card_keep(a, l, "description", l.description);
    ImGui::TableNextColumn();
    gameplay_label("Licence", "card_licence_help", "What others may do with your track. Left out, the card says nothing; sending to the catalogue asks for one.");
    const char *licence = a->kit_info.licence;
    ImGui::SetNextItemWidth(-FLT_MIN);
    const bool open = ImGui::BeginCombo("##card_licence", licence[0] != '\0' ? mod_ini_licence_label(licence) : "Not given");
    ui_probe("card_licence");
    if (open) {
        if (ImGui::Selectable("Not given", licence[0] == '\0')) card_keep(a, l, "licence", "");
        ui_probe("card_lic_none");
        for (int i = 0; mod_ini_licence(i) != nullptr; ++i) {
            char probe[24];
            std::snprintf(probe, sizeof probe, "card_lic_%d", i);
            if (ImGui::Selectable(mod_ini_licence_label(mod_ini_licence(i)), std::strcmp(licence, mod_ini_licence(i)) == 0)) card_keep(a, l, "licence", mod_ini_licence(i));
            ui_probe(probe);
        }
        ImGui::EndCombo();
    }
    ImGui::EndTable();
    if (l.why[0] != '\0') {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), "Not kept: %s", l.why);
        ImGui::PopTextWrapPos();
        ui_probe("kit_card_refused");
    }
}

}   // namespace

using namespace kit_ui;

void kit_panel(App *a)
{
    if (ImGui::Begin(PANEL_KIT)) {
        if (a->kind == APP_KIND_IMPORT) {
            import_card(a);
            ImGui::End();
            return;
        }
        const ModInfo &m = a->kit_info;
        if (std::strcmp(step_nav_active(a), "Edges and scenery") != 0) {   // on the Edges and scenery step the plan takes the window
            card_boxes(a);
            ImGui::Text("Id  %s    Stem  %s    Made from  %s    Stages  %s", m.id, m.stem, a->kit_made_from != nullptr ? a->kit_made_from : base_name(m.traits_from), m.segments);
            ImGui::SameLine();
            help_marker("A whole copy of the track: every stage with its road, scenery, pictures, light and masks. They are files in the stage folders of the project; change them with your own "
                        "programs, then Drive or Deliver > Zip.");
            ImGui::TextDisabled("%s", a->dir);
            ui_probe("kit_card");
            ImGui::Separator();
        }
        plan_view(a);
    }
    ImGui::End();
}
