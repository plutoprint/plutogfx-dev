#include "plutogfx-color-glyph.h"
#include "plutogfx-otsvg.h"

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
    hb_paint_funcs_t* funcs;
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
    inflateEnd(&stream);
    if(status != Z_STREAM_END) {
        free(buffer);
        return NULL;
    }

    return hb_blob_create((const char*)(buffer), size, HB_MEMORY_MODE_READONLY, buffer, free);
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

    const int r = hb_color_get_red(value);
    const int g = hb_color_get_green(value);
    const int b = hb_color_get_blue(value);
    const int a = hb_color_get_alpha(value);
    plutogfx_color_init_rgba8(color, r, g, b, a);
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

    const plutogfx_rect_t rect = {0, 0, image_width, image_height};
    plutogfx_canvas_draw_image(color_glyph->canvas, image, &rect, &rect, 1.f, PLUTOGFX_BLEND_MODE_NORMAL);
    plutogfx_canvas_restore(color_glyph->canvas);
    plutogfx_image_destroy(image);
    return true;
}

static hb_paint_funcs_t* create_paint_funcs(void)
{
    hb_paint_funcs_t* funcs = hb_paint_funcs_create();
    hb_paint_funcs_set_push_transform_func(funcs, push_transform, NULL, NULL);
    hb_paint_funcs_set_pop_transform_func(funcs, pop_transform, NULL, NULL);
    hb_paint_funcs_set_image_func(funcs, paint_image, NULL, NULL);
    hb_paint_funcs_make_immutable(funcs);
    return funcs;
}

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
    color_glyph->funcs = NULL;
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

    if(color_glyph->funcs == NULL) {
        color_glyph->funcs = create_paint_funcs();
    }

    color_glyph->canvas = canvas;
    hb_font_paint_glyph(color_glyph->unscaled->hb, color_glyph->glyph, color_glyph->funcs, color_glyph, 0, HB_COLOR(0, 0, 0, 255));
    color_glyph->canvas = NULL;
}

void plutogfx_color_glyph_destroy(plutogfx_color_glyph_t* color_glyph)
{
    if(color_glyph == NULL)
        return;
    plutogfx_otsvg_document_destroy(color_glyph->svg);
    hb_paint_funcs_destroy(color_glyph->funcs);
    free(color_glyph);
}
