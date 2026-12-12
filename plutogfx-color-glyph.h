#ifndef PLUTOGFX_COLOR_GLYPH_H
#define PLUTOGFX_COLOR_GLYPH_H

#include "plutogfx-font.h"

typedef struct _plutogfx_color_glyph_painter plutogfx_color_glyph_painter_t;

plutogfx_color_glyph_painter_t* plutogfx_color_glyph_painter_create(void);
void plutogfx_color_glyph_painter_destroy(plutogfx_color_glyph_painter_t* painter);

bool plutogfx_measure_color_glyph(plutogfx_color_glyph_painter_t* painter,
    const plutogfx_unscaled_font_t* unscaled, uint32_t glyph, plutogfx_rect_t* extents);

void plutogfx_paint_color_glyph(plutogfx_color_glyph_painter_t* painter,
    const plutogfx_unscaled_font_t* unscaled, uint32_t glyph,
    plutogfx_canvas_t* canvas, const plutogfx_paint_t* foreground);

#endif // PLUTOGFX_COLOR_GLYPH_H
