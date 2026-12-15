// SPDX-License-Identifier: GPL-3.0-or-later
#include "manager_fonts.h"

#include <stdio.h>

namespace {

ImFont *g_body;
ImFont *g_display;
ImGuiStyle g_base;   // the style at scale 1, kept so a scale change is from it and not on top of the last one
bool g_base_kept;
float g_scale = 1.0f;

const unsigned char MICHROMA[] = {
#include "font_Michroma-Regular.inc"
};
const unsigned char ATKINSON[] = {
#include "font_AtkinsonHyperlegible-Regular.inc"
};

ImFont *add(const unsigned char *data, int size, float px)
{
    ImFontConfig cfg;
    cfg.FontDataOwnedByAtlas = false;   // the bytes are in the program
    cfg.OversampleH = 2;
    return ImGui::GetIO().Fonts->AddFontFromMemoryTTF(const_cast<unsigned char *>(data), size, px, &cfg);
}

}   // namespace

int manager_fonts_load(void)
{
    g_body = add(ATKINSON, (int)sizeof ATKINSON, (float)UI_FONT_BODY);
    g_display = add(MICHROMA, (int)sizeof MICHROMA, (float)UI_FONT_BODY);
    if (g_body == nullptr || g_display == nullptr) return 0;
    ImGui::GetIO().FontDefault = g_body;
    return 1;
}

ImFont *manager_font_display(void) { return g_display; }

void manager_fonts_scale(float scale)
{
    if (scale < 1.0f) scale = 1.0f;
    ImGuiStyle &style = ImGui::GetStyle();
    if (!g_base_kept) g_base = style, g_base_kept = true;
    style = g_base;
    style.ScaleAllSizes(scale);
    style.FontScaleDpi = scale;
    g_scale = scale;
}

float manager_fonts_scale_now(void) { return g_scale; }

void manager_fonts_report(char *out, int cap)
{
    snprintf(out, (size_t)cap, "font: body %d title %d scale %.2f%s", UI_FONT_BODY, UI_FONT_TITLE, g_scale, g_body != nullptr && g_display != nullptr ? "" : " MISSING");
}
