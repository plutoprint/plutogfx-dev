#include "plutogfx-private.h"

#include <math.h>
#include <stdint.h>

void plutogfx_color_init_rgb(plutogfx_color_t* color, float r, float g, float b)
{
    plutogfx_color_init_rgba(color, r, g, b, 1.f);
}

void plutogfx_color_init_rgba(plutogfx_color_t* color, float r, float g, float b, float a)
{
    color->r = plutogfx_clampf(r, 0.f, 1.f);
    color->g = plutogfx_clampf(g, 0.f, 1.f);
    color->b = plutogfx_clampf(b, 0.f, 1.f);
    color->a = plutogfx_clampf(a, 0.f, 1.f);
}

void plutogfx_color_init_rgb8(plutogfx_color_t* color, int r, int g, int b)
{
    plutogfx_color_init_rgba8(color, r, g, b, 255);
}

void plutogfx_color_init_rgba8(plutogfx_color_t* color, int r, int g, int b, int a)
{
    plutogfx_color_init_rgba(color, r / 255.f, g / 255.f, b / 255.f, a / 255.f);
}

void plutogfx_color_init_argb32(plutogfx_color_t* color, unsigned int value)
{
    uint8_t a = (value >> 24) & 0xFF;
    uint8_t r = (value >> 16) & 0xFF;
    uint8_t g = (value >>  8) & 0xFF;
    uint8_t b = (value >>  0) & 0xFF;
    plutogfx_color_init_rgba8(color, r, g, b, a);
}

void plutogfx_color_init_hsl(plutogfx_color_t* color, float h, float s, float l)
{
    plutogfx_color_init_hsla(color, h, s, l, 1.f);
}

static inline float hsl_component(float h, float s, float l, float n)
{
    const float k = fmodf(n + h / 30.f, 12.f);
    const float a = s * plutogfx_minf(l, 1.f - l);
    return l - a * plutogfx_maxf(-1.f, plutogfx_minf(1.f, plutogfx_minf(k - 3.f, 9.f - k)));
}

void plutogfx_color_init_hsla(plutogfx_color_t* color, float h, float s, float l, float a)
{
    h = fmodf(h, 360.f);
    if(h < 0.f) { h += 360.f; }

    float r = hsl_component(h, s, l, 0);
    float g = hsl_component(h, s, l, 8);
    float b = hsl_component(h, s, l, 4);
    plutogfx_color_init_rgba(color, r, g, b, a);
}

unsigned int plutogfx_color_to_argb32(const plutogfx_color_t* color)
{
    uint32_t a = lroundf(color->a * 255);
    uint32_t r = lroundf(color->r * 255);
    uint32_t g = lroundf(color->g * 255);
    uint32_t b = lroundf(color->b * 255);
    return (a << 24) | (r << 16) | (g << 8) | (b);
}

static void* plutogfx_paint_create(plutogfx_paint_type_t type, size_t size)
{
    plutogfx_paint_t* paint = malloc(size);
    plutogfx_init_reference(paint);
    paint->type = type;
    return paint;
}

plutogfx_paint_t* plutogfx_paint_create_color(const plutogfx_color_t* color)
{
    plutogfx_solid_paint_t* solid = plutogfx_paint_create(PLUTOGFX_PAINT_TYPE_COLOR, sizeof(plutogfx_solid_paint_t));
    solid->color.r = plutogfx_clampf(color->r, 0.f, 1.f);
    solid->color.g = plutogfx_clampf(color->g, 0.f, 1.f);
    solid->color.b = plutogfx_clampf(color->b, 0.f, 1.f);
    solid->color.a = plutogfx_clampf(color->a, 0.f, 1.f);
    return &solid->base;
}

static plutogfx_gradient_paint_t* plutogfx_gradient_create(plutogfx_paint_type_t type, const plutogfx_gradient_stop_t* stops, int nstops, plutogfx_tile_mode_t tile_mode, const plutogfx_matrix_t* matrix)
{
    plutogfx_gradient_paint_t* gradient = plutogfx_paint_create(type, sizeof(plutogfx_gradient_paint_t) + nstops * sizeof(plutogfx_gradient_stop_t));
    gradient->stops = (plutogfx_gradient_stop_t*)(gradient + 1);
    gradient->nstops = nstops;
    gradient->tile_mode = tile_mode;
    gradient->matrix = matrix ? *matrix : PLUTOGFX_IDENTITY_MATRIX;

    float prev_offset = 0.f;
    for(int i = 0; i < nstops; ++i) {
        const plutogfx_gradient_stop_t* stop = stops + i;
        gradient->stops[i].offset = plutogfx_maxf(prev_offset, plutogfx_clampf(stop->offset, 0.f, 1.f));
        gradient->stops[i].color.r = plutogfx_clampf(stop->color.r, 0.f, 1.f);
        gradient->stops[i].color.g = plutogfx_clampf(stop->color.g, 0.f, 1.f);
        gradient->stops[i].color.b = plutogfx_clampf(stop->color.b, 0.f, 1.f);
        gradient->stops[i].color.a = plutogfx_clampf(stop->color.a, 0.f, 1.f);
        prev_offset = gradient->stops[i].offset;
    }

    return gradient;
}

plutogfx_paint_t* plutogfx_paint_create_linear_gradient(float x1, float y1, float x2, float y2, const plutogfx_gradient_stop_t* stops, int nstops, plutogfx_tile_mode_t tile_mode, const plutogfx_matrix_t* matrix)
{
    plutogfx_gradient_paint_t* gradient = plutogfx_gradient_create(PLUTOGFX_PAINT_TYPE_LINEAR_GRADIENT, stops, nstops, tile_mode, matrix);
    gradient->values[0] = x1;
    gradient->values[1] = y1;
    gradient->values[2] = x2;
    gradient->values[3] = y2;
    return &gradient->base;
}

plutogfx_paint_t* plutogfx_paint_create_radial_gradient(float cx, float cy, float cr, float fx, float fy, float fr, const plutogfx_gradient_stop_t* stops, int nstops, plutogfx_tile_mode_t tile_mode, const plutogfx_matrix_t* matrix)
{
    plutogfx_gradient_paint_t* gradient = plutogfx_gradient_create(PLUTOGFX_PAINT_TYPE_RADIAL_GRADIENT, stops, nstops, tile_mode, matrix);
    gradient->values[0] = cx;
    gradient->values[1] = cy;
    gradient->values[2] = cr;
    gradient->values[3] = fx;
    gradient->values[4] = fy;
    gradient->values[5] = fr;
    return &gradient->base;
}

plutogfx_paint_t* plutogfx_paint_create_for_image(plutogfx_image_t* image, plutogfx_filter_t filter, plutogfx_tile_mode_t tile_mode, const plutogfx_matrix_t* matrix)
{
    plutogfx_image_paint_t* pattern = plutogfx_paint_create(PLUTOGFX_PAINT_TYPE_IMAGE, sizeof(plutogfx_image_paint_t));
    pattern->image = image;
    pattern->filter = filter;
    pattern->tile_mode = tile_mode;
    pattern->matrix = matrix ? *matrix : PLUTOGFX_IDENTITY_MATRIX;
    return &pattern->base;
}

plutogfx_paint_t* plutogfx_paint_create_for_picture(plutogfx_picture_t* picture, plutogfx_tile_mode_t tile_mode, const plutogfx_matrix_t* matrix)
{
    plutogfx_picture_paint_t* pattern = plutogfx_paint_create(PLUTOGFX_PAINT_TYPE_PICTURE, sizeof(plutogfx_picture_paint_t));
    pattern->picture = picture;
    pattern->tile_mode = tile_mode;
    pattern->matrix = matrix ? *matrix : PLUTOGFX_IDENTITY_MATRIX;
    return &pattern->base;
}

plutogfx_paint_type_t plutogfx_paint_get_type(const plutogfx_paint_t* paint)
{
    return paint->type;
}

plutogfx_paint_t* plutogfx_paint_reference(plutogfx_paint_t* paint)
{
    plutogfx_increment_reference(paint);
    return paint;
}

int plutogfx_paint_get_reference_count(const plutogfx_paint_t* paint)
{
    return plutogfx_get_reference_count(paint);
}
