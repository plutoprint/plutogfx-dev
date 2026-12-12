#include "plutogfx-color-glyph.h"
#include "plutogfx-array.h"

#include <hb-ot.h>

typedef struct {
    hb_blob_t* blob;
    plutogfx_image_t* image;
} color_glyph_entry_t;

PLUTOGFX_ARRAY_TYPEDEF(color_glyph_entry_t, color_glyph_entry_array_t);

struct _plutogfx_color_glyph_painter {
    plutogfx_canvas_t* canvas;
    hb_paint_funcs_t* funcs;
    color_glyph_entry_array_t entries;
};

static plutogfx_image_t* color_glyph_painter_get_image(plutogfx_color_glyph_painter_t* painter, hb_blob_t* blob)
{
    for(int i = 0; i < painter->entries.size; i++) {
        const color_glyph_entry_t* entry = &painter->entries.data[i];
        if(hb_blob_get_data(entry->blob, NULL) == hb_blob_get_data(blob, NULL)
            && hb_blob_get_length(entry->blob) == hb_blob_get_length(blob)) {
            return entry->image;
        }
    }

    unsigned int length = 0;
    const char* data = hb_blob_get_data(blob, &length);
    color_glyph_entry_t entry = {hb_blob_reference(blob), plutogfx_image_create_from_png((const uint8_t*)(data), length)};
    plutogfx_array_push(&painter->entries, entry);
    return entry.image;
}

static void color_glyph_push_transform(hb_paint_funcs_t* funcs, void* paint_data,
    float xx, float yx, float xy, float yy, float dx, float dy, void* user_data)
{
    plutogfx_color_glyph_painter_t* painter = paint_data;
    const plutogfx_matrix_t matrix = PLUTOGFX_MAKE_MATRIX(xx, yx, xy, yy, dx, dy);
    plutogfx_canvas_save(painter->canvas);
    plutogfx_canvas_transform(painter->canvas, &matrix);
}

static void color_glyph_pop_transform(hb_paint_funcs_t* funcs, void* paint_data, void* user_data)
{
    plutogfx_color_glyph_painter_t* painter = paint_data;
    plutogfx_canvas_restore(painter->canvas);
}

static hb_bool_t color_glyph_image(hb_paint_funcs_t* funcs, void* paint_data, hb_blob_t* blob,
    unsigned int width, unsigned int height, hb_tag_t format, float slant, hb_glyph_extents_t* extents, void* user_data)
{
    if(format != HB_PAINT_IMAGE_FORMAT_PNG || extents == NULL || extents->width == 0 || extents->height == 0)
        return false;
    plutogfx_color_glyph_painter_t* painter = paint_data;
    plutogfx_image_t* image = color_glyph_painter_get_image(painter, blob);
    if(image == NULL) {
        return false;
    }

    const float image_width = plutogfx_image_get_width(image);
    const float image_height = plutogfx_image_get_height(image);

    plutogfx_canvas_save(painter->canvas);
    plutogfx_canvas_translate(painter->canvas, extents->x_bearing, extents->y_bearing);
    plutogfx_canvas_scale(painter->canvas, extents->width / image_width, extents->height / image_height);

    const plutogfx_rect_t rect = {0, 0, image_width, image_height};
    plutogfx_canvas_draw_image(painter->canvas, image, &rect, &rect, 1.f, PLUTOGFX_BLEND_MODE_NORMAL);
    plutogfx_canvas_restore(painter->canvas);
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

plutogfx_color_glyph_painter_t* plutogfx_color_glyph_painter_create(void)
{
    plutogfx_color_glyph_painter_t* painter = malloc(sizeof(plutogfx_color_glyph_painter_t));
    painter->canvas = NULL;
    painter->funcs = color_glyph_paint_funcs_create();
    plutogfx_array_init(&painter->entries);
    return painter;
}

void plutogfx_color_glyph_painter_destroy(plutogfx_color_glyph_painter_t* painter)
{
    if(painter == NULL)
        return;
    hb_paint_funcs_destroy(painter->funcs);
    for(int i = 0; i < painter->entries.size; i++) {
        hb_blob_destroy(painter->entries.data[i].blob);
        plutogfx_image_destroy(painter->entries.data[i].image);
    }

    plutogfx_array_destroy(&painter->entries);
    free(painter);
}

bool plutogfx_measure_color_glyph(plutogfx_color_glyph_painter_t* painter,
    const plutogfx_unscaled_font_t* unscaled, uint32_t glyph, plutogfx_rect_t* extents)
{
    hb_glyph_extents_t glyph_extents;
    if(!hb_font_get_glyph_extents(unscaled->hb, glyph, &glyph_extents))
        return false;
    extents->x = glyph_extents.x_bearing;
    extents->y = glyph_extents.y_bearing + glyph_extents.height;
    extents->w = glyph_extents.width;
    extents->h = -glyph_extents.height;
    return true;
}

void plutogfx_paint_color_glyph(plutogfx_color_glyph_painter_t* painter,
    const plutogfx_unscaled_font_t* unscaled, uint32_t glyph,
    plutogfx_canvas_t* canvas, const plutogfx_paint_t* foreground)
{
    painter->canvas = canvas;
    hb_font_paint_glyph(unscaled->hb, glyph, painter->funcs, painter, 0, HB_COLOR(0, 0, 0, 255));
    painter->canvas = NULL;
}
