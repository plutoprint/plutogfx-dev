#ifndef PLUTOGFX_COLOR_GLYPH_H
#define PLUTOGFX_COLOR_GLYPH_H

#include "plutogfx-font.h"

typedef struct _plutogfx_color_glyph plutogfx_color_glyph_t;

plutogfx_color_glyph_t* plutogfx_color_glyph_create(const plutogfx_unscaled_font_t* unscaled, uint32_t glyph);
void plutogfx_color_glyph_get_extents(const plutogfx_color_glyph_t* color_glyph, plutogfx_rect_t* extents);

void plutogfx_color_glyph_paint(plutogfx_color_glyph_t* color_glyph, plutogfx_canvas_t* canvas);
void plutogfx_color_glyph_destroy(plutogfx_color_glyph_t* color_glyph);

#endif // PLUTOGFX_COLOR_GLYPH_H
