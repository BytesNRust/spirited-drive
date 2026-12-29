#include "model_view.h"

#include <math.h>
#include <stdio.h>

ModelView model_view_of(int card_view, int as_card)
{
    if (!card_view) return MODEL_VIEW_MODEL;
    return as_card ? MODEL_VIEW_GAME : MODEL_VIEW_CARD;
}

void model_view_flags(ModelView view, int *card_view, int *as_card)
{
    *card_view = view != MODEL_VIEW_MODEL;
    *as_card = view == MODEL_VIEW_GAME;
}

int model_view_render_size(int scale, int *w, int *h)
{
    const int s = scale < 1 ? 1 : scale > MODEL_RENDER_SCALE_MAX ? MODEL_RENDER_SCALE_MAX : scale;
    *w = MODEL_GAME_FRAME_W * s, *h = MODEL_GAME_FRAME_H * s;   /* the game's frame at that scale, whatever the panel's size: the panel shows it fitted */
    return s;
}

int model_view_frame_size(int scale, int area_w, int area_h, int max_w, int *w, int *h)
{
    const int s = model_view_render_size(scale, w, h);
    if (area_w < 1 || area_h < 1 || max_w < 1) return 0;
    long fw = ((long)*h * area_w + area_h / 2) / area_h, fh = *h;
    if (fw > max_w) fh = ((long)max_w * area_h + area_w / 2) / area_w, fw = max_w;   /* too wide: the same shape, smaller */
    const long most = (long)MODEL_GAME_FRAME_W * MODEL_GAME_FRAME_H * s * s;   /* no more pixels than the game's frame at that scale: a wide panel costs what a 4:3 one does */
    if (fw * fh > most) {
        const double k = sqrt((double)most / ((double)fw * (double)fh));
        fw = (long)(fw * k), fh = (long)(fh * k);
    }
    *w = fw < 1 ? 1 : (int)fw, *h = fh < 1 ? 1 : (int)fh;
    return 1;
}

int model_view_average_factor(int w, int panel_w)
{
    return panel_w > 0 && w / panel_w > 1 ? w / panel_w : 1;
}

void model_view_average(const uint8_t *src, int w, int h, int k, uint8_t *dst)
{
    for (int y = 0; y < h / k; y++)
        for (int x = 0; x < w / k; x++, dst += 4) {
            unsigned sum[3] = { 0 }, alpha = 0;
            for (int j = 0; j < k; j++) {
                const uint8_t *p = src + 4 * ((size_t)(y * k + j) * (size_t)w + (size_t)(x * k));
                for (int i = 0; i < k; i++, p += 4) {
                    for (int c = 0; c < 3; c++) sum[c] += (unsigned)p[c] * p[3];
                    alpha += p[3];
                }
            }
            for (int c = 0; c < 3; c++) dst[c] = alpha != 0 ? (uint8_t)((sum[c] + alpha / 2) / alpha) : 0;
            dst[3] = (uint8_t)((alpha + (unsigned)(k * k) / 2) / (unsigned)(k * k));
        }
}

void model_view_centre_shift(int w, int h, const int box[4], int *sx, int *sy)
{
    *sx = *sy = 0;
    if (box[2] <= box[0] || box[3] <= box[1]) return;
    *sx = (w - (box[0] + box[2])) / 2, *sy = (h - (box[1] + box[3])) / 2;
}

void model_view_fit(int area_w, int area_h, int w, int h, int *x, int *y, int *fw, int *fh)
{
    if (area_w < 1 || area_h < 1 || w < 1 || h < 1) {
        *x = *y = *fw = *fh = 0;
        return;
    }
    if ((long)area_w * h <= (long)area_h * w) *fw = area_w, *fh = (int)(((long)area_w * h + w / 2) / w);   /* as wide as the panel */
    else *fh = area_h, *fw = (int)(((long)area_h * w + h / 2) / h);                                      /* as tall as the panel */
    *x = (area_w - *fw) / 2, *y = (area_h - *fh) / 2;
}

const char *model_view_name(ModelView view)
{
    static const char *const NAMES[MODEL_VIEWS] = { "Model", "Card", "As the game draws it" };
    return view >= 0 && view < MODEL_VIEWS ? NAMES[view] : "";
}

int model_paint_caption(const char *name, int painted, char *out, size_t cap)
{
    if (cap == 0) return 0;
    const int n = painted && name != NULL ? snprintf(out, cap, "Paint: %s", name[0] != '\0' ? name : "unnamed") : snprintf(out, cap, "Paint: none (base texture)");
    return n >= 0 && (size_t)n < cap;
}

int model_colour_rebuild_due(uint32_t now, uint32_t last)
{
    return last == 0 || now - last >= MODEL_COLOUR_REBUILD_MS;
}

int model_colour_low(uint32_t now, uint32_t last)
{
    return last != 0 && now - last < MODEL_COLOUR_LOW_MS;
}
