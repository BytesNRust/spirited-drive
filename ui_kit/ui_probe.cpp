#include "ui_probe.h"

#include "imgui.h"

#include <stdio.h>
#include <string.h>

namespace {

struct Entry { char name[48]; float x, y, w, h; int frame; ImGuiID id; };
Entry g_table[2048];   // a window of grids marks a few hundred, and the Track light window's Rows list 13 for each row in view
int g_count = 0;
char g_scope[32] = "";
int g_same_ids = -1;
char g_why[200] = "";
char g_project[160] = "";
char g_check[64] = "";
static char g_label[256];
char g_focus[48] = "";   // the last item drawn with the keyboard or pad focus, and the frame
int g_focus_frame = -1;

}   // namespace

void ui_probe_scope(const char *scope)
{
    snprintf(g_scope, sizeof g_scope, "%s", scope);
}

static void probe_set(const char *full, float x, float y, float w, float h);

/* two named widgets of one frame with the same ImGui ID answer the pointer together ("conflicting ID"): said on stderr, where the tests look */
static void probe_id(const char *full, ImGuiID id)
{
    const int frame = ImGui::GetFrameCount();
    Entry *own = nullptr;
    for (int i = 0; i < g_count && own == nullptr; ++i)
        if (strcmp(g_table[i].name, full) == 0) own = &g_table[i];
    if (own == nullptr) return;
    for (int i = 0; id != 0 && i < g_count; ++i) {
        const Entry &e = g_table[i];
        if (&e != own && e.frame == frame && e.id == id && (e.x != own->x || e.y != own->y))
            fprintf(stderr, "ui_probe: %s and %s share an ImGui ID\n", e.name, full);
    }
    own->id = id;
}

void ui_probe_rect(const char *name, float x, float y, float w, float h)
{
    probe_set(name, x, y, w, h);
}

void ui_probe(const char *name)
{
    char full[48];
    if (g_scope[0] != '\0') snprintf(full, sizeof full, "%s_%s", g_scope, name);
    else snprintf(full, sizeof full, "%s", name);
    const ImVec2 lo = ImGui::GetItemRectMin(), hi = ImGui::GetItemRectMax();
    probe_set(full, lo.x, lo.y, hi.x - lo.x, hi.y - lo.y);
    probe_id(full, ImGui::GetItemID());
    if (ImGui::IsItemFocused()) {
        snprintf(g_focus, sizeof g_focus, "%s", full);
        g_focus_frame = ImGui::GetFrameCount();
    }
}

const char *ui_probe_focused(void)
{
    return g_focus_frame == ImGui::GetFrameCount() ? g_focus : "none";
}

static void probe_set(const char *full, float x, float y, float w, float h)
{
    const int frame = ImGui::GetFrameCount();
    Entry *e = nullptr;
    for (int i = 0; i < g_count && e == nullptr; ++i)
        if (strcmp(g_table[i].name, full) == 0) e = &g_table[i];
    for (int i = 0; i < g_count && e == nullptr; ++i)
        if (g_table[i].frame < frame - 1) e = &g_table[i];   // a name that has gone
    if (e == nullptr && g_count < static_cast<int>(sizeof g_table / sizeof g_table[0])) e = &g_table[g_count++];
    if (e == nullptr) return;
    snprintf(e->name, sizeof e->name, "%s", full);
    e->x = x, e->y = y, e->w = w, e->h = h, e->frame = frame, e->id = 0;
}

extern "C" int ui_probe_find(const char *name, float *x, float *y, float *w, float *h)
{
    const int frame = ImGui::GetFrameCount();
    for (int i = 0; i < g_count; ++i) {
        if (strcmp(g_table[i].name, name) != 0 || g_table[i].frame < frame - 1) continue;
        *x = g_table[i].x, *y = g_table[i].y, *w = g_table[i].w, *h = g_table[i].h;
        return 1;
    }
    return 0;
}

extern "C" void ui_probe_same_ids(int list) { g_same_ids = list; }

extern "C" int ui_probe_row_id(int list, int row) { return list == g_same_ids ? 0 : row; }

extern "C" void ui_probe_focus(const char *window)
{
    ImGui::SetWindowFocus(window);
}

void why_disabled_keep(const char *text) { snprintf(g_why, sizeof g_why, "%s", text); }
void why_disabled_forget(void) { g_why[0] = '\0'; }
const char *why_disabled_seen(void) { return g_why[0] != '\0' ? g_why : "none"; }
void project_line_keep(const char *line) { snprintf(g_project, sizeof g_project, "%s", line); }
const char *project_line_seen(void) { return g_project[0] != '\0' ? g_project : "not drawn"; }
void project_bar_label_keep(const char *line) { snprintf(g_label, sizeof g_label, "%s", line); }
const char *project_bar_label_seen(void) { return g_label[0] != '\0' ? g_label : "not drawn"; }
void check_line_keep(const char *line) { snprintf(g_check, sizeof g_check, "%s", line); }
const char *check_line_seen(void) { return g_check[0] != '\0' ? g_check : "not drawn"; }
