#include "plutogfx-color-glyph.h"
#include "plutogfx-otsvg.h"
#include "plutogfx-atomic.h"

#include <hb-ot.h>
#include <zlib.h>

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct _plutogfx_color_glyph {
    uint32_t glyph;
    const plutogfx_unscaled_font_t* unscaled;
    plutogfx_otsvg_document_t* svg;
    plutogfx_rect_t extents;
    plutogfx_path_t* path;
    plutogfx_canvas_t* canvas;
};

#define GZIP_MAX_INFLATED_LENGTH (16 * 1024 * 1024)

static hb_blob_t* inflate_gzip(hb_blob_t* blob)
{
    unsigned int length = 0;
    const uint8_t* data = (const uint8_t*)(hb_blob_get_data(blob, &length));
    if(length < 18)
        return NULL;
    const uint32_t size = data[length - 4] | data[length - 3] << 8
        | (uint32_t)(data[length - 2]) << 16 | (uint32_t)(data[length - 1]) << 24;
    if(size == 0 || size > GZIP_MAX_INFLATED_LENGTH)
        return NULL;
    uint8_t* buffer = malloc(size);
    if(buffer == NULL)
        return NULL;
    z_stream stream = {0};
    if(inflateInit2(&stream, 16 + MAX_WBITS) != Z_OK) {
        free(buffer);
        return NULL;
    }

    stream.next_in = (Bytef*)(data);
    stream.avail_in = length;
    stream.next_out = buffer;
    stream.avail_out = size;
    const int status = inflate(&stream, Z_FINISH);
    const uLong inflated_length = stream.total_out;

    inflateEnd(&stream);
    if(status != Z_STREAM_END) {
        free(buffer);
        return NULL;
    }

    return hb_blob_create((const char*)(buffer), inflated_length, HB_MEMORY_MODE_READONLY, buffer, free);
}

static hb_blob_t* load_svg_blob(hb_face_t* face, uint32_t glyph)
{
    hb_blob_t* blob = hb_ot_color_glyph_reference_svg(face, glyph);

    unsigned int length = 0;
    const uint8_t* data = (const uint8_t*)(hb_blob_get_data(blob, &length));
    if(length == 0 || length > INT_MAX) {
        hb_blob_destroy(blob);
        return NULL;
    }

    if(length < 3 || data[0] != 0x1F || data[1] != 0x8B || data[2] != 0x08)
        return blob;
    hb_blob_t* inflated = inflate_gzip(blob);
    hb_blob_destroy(blob);
    return inflated;
}

static void destroy_blob(void* closure)
{
    hb_blob_destroy(closure);
}

static plutogfx_otsvg_document_t* load_svg_document(const plutogfx_unscaled_font_t* unscaled, uint32_t glyph)
{
    hb_face_t* face = unscaled->face->hb;
    if(hb_ot_color_glyph_has_paint(face, glyph)
        || hb_ot_color_glyph_get_layers(face, glyph, 0, NULL, NULL)) {
        return NULL;
    }

    hb_blob_t* blob = load_svg_blob(face, glyph);
    if(blob == NULL) {
        return NULL;
    }

    char id[16];
    snprintf(id, sizeof(id), "glyph%u", glyph);

    const float upem = unscaled->units_per_em;

    unsigned int length = 0;
    const char* data = hb_blob_get_data(blob, &length);
    return plutogfx_otsvg_document_load_from_data(data, length, id, upem, upem, destroy_blob, blob);
}

static plutogfx_color_t make_color(hb_color_t value)
{
    return PLUTOGFX_MAKE_COLOR(hb_color_get_red(value) / 255.f,
                               hb_color_get_green(value) / 255.f,
                               hb_color_get_blue(value) / 255.f,
                               hb_color_get_alpha(value) / 255.f);
}

static bool resolve_palette_color(void* closure, const char* name, int length, plutogfx_color_t* color)
{
    const plutogfx_color_glyph_t* color_glyph = closure;
    if(length <= 5 || strncmp(name, "color", 5) != 0)
        return false;
    unsigned int index = 0;
    for(int i = 5; i < length; i++) {
        if(name[i] < '0' || name[i] > '9' || index > 0xFFFF)
            return false;
        index = index * 10 + (name[i] - '0');
    }

    hb_color_t value = 0;
    unsigned int count = 1;
    hb_ot_color_palette_get_colors(color_glyph->unscaled->face->hb, 0, index, &count, &value);
    if(count == 0) {
        return false;
    }

    *color = make_color(value);
    return true;
}

static void push_transform(hb_paint_funcs_t* funcs, void* paint_data,
    float xx, float yx, float xy, float yy, float dx, float dy, void* user_data)
{
    plutogfx_color_glyph_t* color_glyph = paint_data;
    const plutogfx_matrix_t matrix = PLUTOGFX_MAKE_MATRIX(xx, yx, xy, yy, dx, dy);
    plutogfx_canvas_save(color_glyph->canvas);
    plutogfx_canvas_transform(color_glyph->canvas, &matrix);
}

static void pop_transform(hb_paint_funcs_t* funcs, void* paint_data, void* user_data)
{
    plutogfx_color_glyph_t* color_glyph = paint_data;
    plutogfx_canvas_restore(color_glyph->canvas);
}

static hb_bool_t paint_image(hb_paint_funcs_t* funcs, void* paint_data, hb_blob_t* blob,
    unsigned int width, unsigned int height, hb_tag_t format, float slant, hb_glyph_extents_t* extents, void* user_data)
{
    if(format != HB_PAINT_IMAGE_FORMAT_PNG) {
        return false;
    }

    unsigned int length = 0;
    const char* data = hb_blob_get_data(blob, &length);
    plutogfx_image_t* image = plutogfx_image_create_from_png((const uint8_t*)(data), length);
    if(image == NULL) {
        return false;
    }

    const float image_width = plutogfx_image_get_width(image);
    const float image_height = plutogfx_image_get_height(image);
    if(image_width <= 0 || image_height <= 0) {
        plutogfx_image_destroy(image);
        return false;
    }

    plutogfx_color_glyph_t* color_glyph = paint_data;
    plutogfx_canvas_save(color_glyph->canvas);
    plutogfx_canvas_translate(color_glyph->canvas, extents->x_bearing, extents->y_bearing);
    plutogfx_canvas_scale(color_glyph->canvas, extents->width / image_width, extents->height / image_height);

    const plutogfx_rect_t rect = PLUTOGFX_MAKE_RECT(0, 0, image_width, image_height);
    plutogfx_canvas_draw_image(color_glyph->canvas, image, &rect, &rect, 1.f, PLUTOGFX_BLEND_MODE_NORMAL);
    plutogfx_canvas_restore(color_glyph->canvas);
    plutogfx_image_destroy(image);
    return true;
}

static void path_move_to(hb_draw_funcs_t* funcs, void* draw_data, hb_draw_state_t* state,
    float x, float y, void* user_data)
{
    plutogfx_path_move_to(draw_data, x, y);
}

static void path_line_to(hb_draw_funcs_t* funcs, void* draw_data, hb_draw_state_t* state,
    float x, float y, void* user_data)
{
    plutogfx_path_line_to(draw_data, x, y);
}

static void path_quad_to(hb_draw_funcs_t* funcs, void* draw_data, hb_draw_state_t* state,
    float x1, float y1, float x2, float y2, void* user_data)
{
    plutogfx_path_quad_to(draw_data, x1, y1, x2, y2);
}

static void path_cubic_to(hb_draw_funcs_t* funcs, void* draw_data, hb_draw_state_t* state,
    float x1, float y1, float x2, float y2, float x3, float y3, void* user_data)
{
    plutogfx_path_cubic_to(draw_data, x1, y1, x2, y2, x3, y3);
}

static void path_close(hb_draw_funcs_t* funcs, void* draw_data, hb_draw_state_t* state, void* user_data)
{
    plutogfx_path_close(draw_data);
}

static hb_draw_funcs_t* create_draw_funcs(void)
{
    hb_draw_funcs_t* funcs = hb_draw_funcs_create();
    hb_draw_funcs_set_move_to_func(funcs, path_move_to, NULL, NULL);
    hb_draw_funcs_set_line_to_func(funcs, path_line_to, NULL, NULL);
    hb_draw_funcs_set_quadratic_to_func(funcs, path_quad_to, NULL, NULL);
    hb_draw_funcs_set_cubic_to_func(funcs, path_cubic_to, NULL, NULL);
    hb_draw_funcs_set_close_path_func(funcs, path_close, NULL, NULL);
    hb_draw_funcs_make_immutable(funcs);
    return funcs;
}

PLUTOGFX_DEFINE_STATIC_GETTER(hb_draw_funcs_t, get_draw_funcs, create_draw_funcs, hb_draw_funcs_destroy)

static void push_clip_glyph(hb_paint_funcs_t* funcs, void* paint_data,
    hb_codepoint_t glyph, hb_font_t* font, void* user_data)
{
    plutogfx_color_glyph_t* color_glyph = paint_data;
    if(color_glyph->path == NULL)
        color_glyph->path = plutogfx_path_create();
    plutogfx_path_reset(color_glyph->path);
    hb_font_draw_glyph(font, glyph, get_draw_funcs(), color_glyph->path);

    plutogfx_canvas_save(color_glyph->canvas);
    plutogfx_canvas_clip_path(color_glyph->canvas, color_glyph->path, PLUTOGFX_FILL_RULE_NON_ZERO);
}

static void push_clip_rectangle(hb_paint_funcs_t* funcs, void* paint_data,
    float xmin, float ymin, float xmax, float ymax, void* user_data)
{
    plutogfx_color_glyph_t* color_glyph = paint_data;
    const plutogfx_rect_t rect = PLUTOGFX_MAKE_RECT(xmin, ymin, xmax - xmin, ymax - ymin);
    plutogfx_canvas_save(color_glyph->canvas);
    plutogfx_canvas_clip_rect(color_glyph->canvas, &rect);
}

static void pop_clip(hb_paint_funcs_t* funcs, void* paint_data, void* user_data)
{
    plutogfx_color_glyph_t* color_glyph = paint_data;
    plutogfx_canvas_restore(color_glyph->canvas);
}

static void paint_color(hb_paint_funcs_t* funcs, void* paint_data,
    hb_bool_t is_foreground, hb_color_t color, void* user_data)
{
    plutogfx_color_glyph_t* color_glyph = paint_data;
    plutogfx_matrix_t matrix;
    plutogfx_canvas_get_matrix(color_glyph->canvas, &matrix);
    if(!plutogfx_matrix_invert(&matrix, &matrix))
        return;
    plutogfx_rect_t rect;
    plutogfx_canvas_get_clip_extents(color_glyph->canvas, &rect);
    plutogfx_matrix_map_rect(&matrix, &rect, &rect);

    plutogfx_paint_t paint;
    paint.color = make_color(color);
    paint.shader = NULL;
    paint.opacity = 1.f;
    paint.blend_mode = PLUTOGFX_BLEND_MODE_NORMAL;
    plutogfx_canvas_draw_rect(color_glyph->canvas, &rect, NULL, &paint);
}

static void push_group(hb_paint_funcs_t* funcs, void* paint_data, void* user_data)
{
    plutogfx_color_glyph_t* color_glyph = paint_data;
    plutogfx_canvas_push_layer(color_glyph->canvas, NULL);
}

static plutogfx_blend_mode_t resolve_blend_mode(hb_paint_composite_mode_t mode)
{
    switch(mode) {
    case HB_PAINT_COMPOSITE_MODE_MULTIPLY:
        return PLUTOGFX_BLEND_MODE_MULTIPLY;
    case HB_PAINT_COMPOSITE_MODE_SCREEN:
        return PLUTOGFX_BLEND_MODE_SCREEN;
    case HB_PAINT_COMPOSITE_MODE_OVERLAY:
        return PLUTOGFX_BLEND_MODE_OVERLAY;
    case HB_PAINT_COMPOSITE_MODE_DARKEN:
        return PLUTOGFX_BLEND_MODE_DARKEN;
    case HB_PAINT_COMPOSITE_MODE_LIGHTEN:
        return PLUTOGFX_BLEND_MODE_LIGHTEN;
    case HB_PAINT_COMPOSITE_MODE_COLOR_DODGE:
        return PLUTOGFX_BLEND_MODE_COLOR_DODGE;
    case HB_PAINT_COMPOSITE_MODE_COLOR_BURN:
        return PLUTOGFX_BLEND_MODE_COLOR_BURN;
    case HB_PAINT_COMPOSITE_MODE_HARD_LIGHT:
        return PLUTOGFX_BLEND_MODE_HARD_LIGHT;
    case HB_PAINT_COMPOSITE_MODE_SOFT_LIGHT:
        return PLUTOGFX_BLEND_MODE_SOFT_LIGHT;
    case HB_PAINT_COMPOSITE_MODE_DIFFERENCE:
        return PLUTOGFX_BLEND_MODE_DIFFERENCE;
    case HB_PAINT_COMPOSITE_MODE_EXCLUSION:
        return PLUTOGFX_BLEND_MODE_EXCLUSION;
    case HB_PAINT_COMPOSITE_MODE_HSL_HUE:
        return PLUTOGFX_BLEND_MODE_HUE;
    case HB_PAINT_COMPOSITE_MODE_HSL_SATURATION:
        return PLUTOGFX_BLEND_MODE_SATURATION;
    case HB_PAINT_COMPOSITE_MODE_HSL_COLOR:
        return PLUTOGFX_BLEND_MODE_COLOR;
    case HB_PAINT_COMPOSITE_MODE_HSL_LUMINOSITY:
        return PLUTOGFX_BLEND_MODE_LUMINOSITY;
    default:
        return PLUTOGFX_BLEND_MODE_NORMAL;
    }
}

static plutogfx_composite_operator_t resolve_composite_operator(hb_paint_composite_mode_t mode)
{
    switch(mode) {
    case HB_PAINT_COMPOSITE_MODE_CLEAR:
        return PLUTOGFX_COMPOSITE_OPERATOR_CLEAR;
    case HB_PAINT_COMPOSITE_MODE_SRC:
        return PLUTOGFX_COMPOSITE_OPERATOR_SRC;
    case HB_PAINT_COMPOSITE_MODE_DEST:
        return PLUTOGFX_COMPOSITE_OPERATOR_DEST;
    case HB_PAINT_COMPOSITE_MODE_DEST_OVER:
        return PLUTOGFX_COMPOSITE_OPERATOR_DEST_OVER;
    case HB_PAINT_COMPOSITE_MODE_SRC_IN:
        return PLUTOGFX_COMPOSITE_OPERATOR_SRC_IN;
    case HB_PAINT_COMPOSITE_MODE_DEST_IN:
        return PLUTOGFX_COMPOSITE_OPERATOR_DEST_IN;
    case HB_PAINT_COMPOSITE_MODE_SRC_OUT:
        return PLUTOGFX_COMPOSITE_OPERATOR_SRC_OUT;
    case HB_PAINT_COMPOSITE_MODE_DEST_OUT:
        return PLUTOGFX_COMPOSITE_OPERATOR_DEST_OUT;
    default:
        return PLUTOGFX_COMPOSITE_OPERATOR_SRC_OVER;
    }
}

static void pop_group(hb_paint_funcs_t* funcs, void* paint_data, hb_paint_composite_mode_t mode, void* user_data)
{
    plutogfx_color_glyph_t* color_glyph = paint_data;
    plutogfx_composite_t composite;
    composite.opacity = 1.f;
    composite.blend_mode = resolve_blend_mode(mode);
    composite.mask = NULL;
    composite.mask_type = PLUTOGFX_MASK_TYPE_ALPHA;
    composite.op = resolve_composite_operator(mode);
    plutogfx_canvas_pop_layer(color_glyph->canvas, &composite);
}

static hb_paint_funcs_t* create_paint_funcs(void)
{
    hb_paint_funcs_t* funcs = hb_paint_funcs_create();
    hb_paint_funcs_set_push_transform_func(funcs, push_transform, NULL, NULL);
    hb_paint_funcs_set_pop_transform_func(funcs, pop_transform, NULL, NULL);
    hb_paint_funcs_set_image_func(funcs, paint_image, NULL, NULL);
    hb_paint_funcs_set_push_clip_glyph_func(funcs, push_clip_glyph, NULL, NULL);
    hb_paint_funcs_set_push_clip_rectangle_func(funcs, push_clip_rectangle, NULL, NULL);
    hb_paint_funcs_set_pop_clip_func(funcs, pop_clip, NULL, NULL);
    hb_paint_funcs_set_color_func(funcs, paint_color, NULL, NULL);
    hb_paint_funcs_set_push_group_func(funcs, push_group, NULL, NULL);
    hb_paint_funcs_set_pop_group_func(funcs, pop_group, NULL, NULL);
    hb_paint_funcs_make_immutable(funcs);
    return funcs;
}

PLUTOGFX_DEFINE_STATIC_GETTER(hb_paint_funcs_t, get_paint_funcs, create_paint_funcs, hb_paint_funcs_destroy)

plutogfx_color_glyph_t* plutogfx_color_glyph_create(const plutogfx_unscaled_font_t* unscaled, uint32_t glyph)
{
    if(!plutogfx_unscaled_font_has_color_glyph(unscaled, glyph)) {
        return NULL;
    }

    plutogfx_rect_t extents;
    plutogfx_otsvg_document_t* svg = load_svg_document(unscaled, glyph);
    if(svg == NULL) {
        hb_glyph_extents_t glyph_extents;
        if(!hb_font_get_glyph_extents(unscaled->hb, glyph, &glyph_extents))
            return NULL;
        extents.x = glyph_extents.x_bearing;
        extents.y = glyph_extents.y_bearing + glyph_extents.height;
        extents.w = glyph_extents.width;
        extents.h = -glyph_extents.height;
    } else {
        plutogfx_rect_t svg_extents;
        plutogfx_otsvg_document_extents(svg, &svg_extents);
        extents.x = svg_extents.x;
        extents.y = -(svg_extents.y + svg_extents.h);
        extents.w = svg_extents.w;
        extents.h = svg_extents.h;
    }

    plutogfx_color_glyph_t* color_glyph = malloc(sizeof(plutogfx_color_glyph_t));
    color_glyph->glyph = glyph;
    color_glyph->unscaled = unscaled;
    color_glyph->svg = svg;
    color_glyph->extents = extents;
    color_glyph->path = NULL;
    color_glyph->canvas = NULL;
    return color_glyph;
}

void plutogfx_color_glyph_get_extents(const plutogfx_color_glyph_t* color_glyph, plutogfx_rect_t* extents)
{
    *extents = color_glyph->extents;
}

void plutogfx_color_glyph_paint(plutogfx_color_glyph_t* color_glyph, plutogfx_canvas_t* canvas)
{
    if(color_glyph->svg) {
        const plutogfx_matrix_t matrix = PLUTOGFX_MAKE_SCALE(1, -1);
        plutogfx_color_t current_color = PLUTOGFX_MAKE_COLOR(0, 0, 0, 1);
        plutogfx_otsvg_document_render(color_glyph->svg, canvas, &matrix, &current_color, resolve_palette_color, color_glyph);
        return;
    }

    color_glyph->canvas = canvas;
    hb_font_paint_glyph(color_glyph->unscaled->hb, color_glyph->glyph, get_paint_funcs(), color_glyph, 0, HB_COLOR(0, 0, 0, 255));
    color_glyph->canvas = NULL;
}

void plutogfx_color_glyph_destroy(plutogfx_color_glyph_t* color_glyph)
{
    if(color_glyph == NULL)
        return;
    plutogfx_otsvg_document_destroy(color_glyph->svg);
    plutogfx_path_destroy(color_glyph->path);
    free(color_glyph);
}
