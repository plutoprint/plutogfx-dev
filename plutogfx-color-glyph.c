#include "plutogfx-font.h"
#include "plutogfx-image.h"

#include <hb.h>

typedef struct {
    plutogfx_canvas_t* canvas;
    const plutogfx_paint_t* foreground;
} color_glyph_painter_t;

static void color_glyph_push_transform(hb_paint_funcs_t* funcs, void* paint_data,
    float xx, float yx, float xy, float yy, float dx, float dy, void* user_data)
{
    color_glyph_painter_t* painter = paint_data;
    const plutogfx_matrix_t matrix = PLUTOGFX_MAKE_MATRIX(xx, yx, xy, yy, dx, dy);
    plutogfx_canvas_save(painter->canvas);
    plutogfx_canvas_transform(painter->canvas, &matrix);
}

static void color_glyph_pop_transform(hb_paint_funcs_t* funcs, void* paint_data, void* user_data)
{
    color_glyph_painter_t* painter = paint_data;
    plutogfx_canvas_restore(painter->canvas);
}

static hb_bool_t color_glyph_image(hb_paint_funcs_t* funcs, void* paint_data, hb_blob_t* blob,
    unsigned int width, unsigned int height, hb_tag_t format, float slant, hb_glyph_extents_t* extents, void* user_data)
{
    if(format != HB_PAINT_IMAGE_FORMAT_PNG || extents == NULL || extents->width == 0 || extents->height == 0)
        return false;
    unsigned int length = 0;
    const char* data = hb_blob_get_data(blob, &length);
    plutogfx_image_t* image = plutogfx_image_create_from_png((const uint8_t*)(data), length);
    if(image == NULL) {
        return false;
    }

    /* The width and height HarfBuzz reports for PNG glyphs can be wrong, so use the decoded image size. */
    const float image_width = plutogfx_image_get_width(image);
    const float image_height = plutogfx_image_get_height(image);

    /* The extents are in font units with y up, so the negative height flips the image rows. */
    color_glyph_painter_t* painter = paint_data;
    plutogfx_canvas_save(painter->canvas);
    plutogfx_canvas_translate(painter->canvas, extents->x_bearing, extents->y_bearing);
    plutogfx_canvas_scale(painter->canvas, extents->width / image_width, extents->height / image_height);

    const plutogfx_rect_t rect = {0, 0, image_width, image_height};
    plutogfx_canvas_draw_image(painter->canvas, image, &rect, &rect, 1.f, PLUTOGFX_BLEND_MODE_NORMAL);
    plutogfx_canvas_restore(painter->canvas);
    plutogfx_image_destroy(image);
    return true;
}

static hb_paint_funcs_t* color_glyph_paint_funcs_create(void)
{
    hb_paint_funcs_t* funcs = hb_paint_funcs_create();
    hb_paint_funcs_set_push_transform_func(funcs, color_glyph_push_transform, NULL, NULL);
    hb_paint_funcs_set_pop_transform_func(funcs, color_glyph_pop_transform, NULL, NULL);
    hb_paint_funcs_set_image_func(funcs, color_glyph_image, NULL, NULL);
    hb_paint_funcs_make_immutable(funcs);
    return funcs;
}

void plutogfx_paint_color_glyph(hb_font_t* font, uint32_t glyph, plutogfx_canvas_t* canvas, const plutogfx_paint_t* foreground)
{
    color_glyph_painter_t painter = {canvas, foreground};
    hb_paint_funcs_t* funcs = color_glyph_paint_funcs_create();
    hb_font_paint_glyph(font, glyph, funcs, &painter, 0, HB_COLOR(0, 0, 0, 255));
    hb_paint_funcs_destroy(funcs);
}
