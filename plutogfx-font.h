#ifndef PLUTOGFX_FONT_H
#define PLUTOGFX_FONT_H

#include "plutogfx.h"
#include "plutogfx-ref-count.h"

typedef struct hb_face_t hb_face_t;

struct _plutogfx_font_face {
    plutogfx_ref_count_t ref_count;
    hb_face_t* hb;
    bool has_color;
};

typedef struct hb_font_t hb_font_t;

struct _plutogfx_font {
    plutogfx_ref_count_t ref_count;
    plutogfx_font_face_t* face;
    hb_font_t* hb;
    float size;
    float slant;
    float embolden;
    plutogfx_font_metrics_t metrics;
};

void plutogfx_paint_color_glyph(hb_font_t* font, uint32_t glyph, plutogfx_canvas_t* canvas, const plutogfx_paint_t* foreground);

#endif // PLUTOGFX_FONT_H
