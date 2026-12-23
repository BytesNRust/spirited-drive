// SPDX-License-Identifier: GPL-3.0-or-later
#include "manager_fonts.h"

#include <stdio.h>

namespace {

ImFont *g_body;
ImFont *g_display;

const unsigned char COPPERPLATE[] = {
#include "font_CopperplateCC-Bold.inc"
};
const unsigned char ATKINSON[] = {
#include "font_AtkinsonHyperlegible-Regular.inc"
};

ImFont *add(const unsigned char *data, int size)
{
    ImFontConfig cfg;
    cfg.FontDataOwnedByAtlas = false;   // the bytes are in the program
    cfg.OversampleH = 2;
    return ImGui::GetIO().Fonts->AddFontFromMemoryTTF(const_cast<unsigned char *>(data), size, (float)UI_FONT_BODY, &cfg);
}

}   // namespace

int manager_fonts_load(void)
{
    g_body = add(ATKINSON, (int)sizeof ATKINSON);
    g_display = add(COPPERPLATE, (int)sizeof COPPERPLATE);
    if (g_body == nullptr || g_display == nullptr) return 0;
    ImGui::GetIO().FontDefault = g_body;
    ImGui::GetStyle().FontSizeBase = (float)UI_FONT_BODY;
    return 1;
}

ImFont *manager_font_body(void) { return g_body; }

ImFont *manager_font_display(void) { return g_display; }

void manager_fonts_report(char *out, size_t cap)
{
    if (g_body == nullptr || g_display == nullptr) snprintf(out, cap, "font: MISSING");
    else snprintf(out, cap, "font: body Atkinson Hyperlegible %d, titles Copperplate CC %d", UI_FONT_BODY, UI_FONT_TITLE);
}
