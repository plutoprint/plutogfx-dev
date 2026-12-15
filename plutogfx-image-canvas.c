#include "plutogfx-canvas.h"
#include "plutogfx-image.h"

#include <cairo.h>

typedef struct _plutogfx_image_canvas {
    plutogfx_canvas_t base;
    plutogfx_image_t* image;
    cairo_t* context;
} plutogfx_image_canvas_t;

static void image_canvas_destroy(void* closure)
{
    plutogfx_image_canvas_t* canvas = closure;
    cairo_destroy(canvas->context);
    plutogfx_image_destroy(canvas->image);
    free(canvas);
}

static const plutogfx_canvas_backend_t image_canvas_backend = {
    image_canvas_destroy
};

static cairo_surface_t* create_image_surface(plutogfx_image_t* image)
{
    return cairo_image_surface_create_for_data(image->pixels, CAIRO_FORMAT_ARGB32,
        image->width, image->height, image->stride);
}

static bool check_cairo_status(cairo_status_t status)
{
    if(status == CAIRO_STATUS_SUCCESS)
        return true;
    plutogfx_set_error_message("cairo error: %s", cairo_status_to_string(status));
    return false;
}

plutogfx_canvas_t* plutogfx_image_canvas_create(int width, int height)
{
    plutogfx_image_t* image = plutogfx_image_create(width, height);
    if(image == NULL) {
        return NULL;
    }

    cairo_surface_t* surface = create_image_surface(image);
    if(check_cairo_status(cairo_surface_status(surface))) {
        plutogfx_image_destroy(image);
        return NULL;
    }

    cairo_t* context = cairo_create(surface);
    cairo_surface_destroy(surface);
    if(check_cairo_status(cairo_status(context))) {
        plutogfx_image_destroy(image);
        return NULL;
    }

    cairo_font_options_t* font_options = cairo_font_options_create();
    cairo_font_options_set_hint_style(font_options, CAIRO_HINT_STYLE_NONE);
    cairo_font_options_set_hint_metrics(font_options, CAIRO_HINT_METRICS_OFF);
    cairo_set_font_options(context, font_options);
    cairo_font_options_destroy(font_options);

    plutogfx_image_canvas_t* canvas = malloc(sizeof(plutogfx_image_canvas_t));
    plutogfx_canvas_init(&canvas->base, PLUTOGFX_CANVAS_TYPE_IMAGE, &image_canvas_backend);
    canvas->image = image;
    canvas->context = context;

    plutogfx_rect_t extents = PLUTOGFX_MAKE_RECT(0, 0, width, height);
    plutogfx_canvas_set_state(&canvas->base, &PLUTOGFX_IDENTITY_MATRIX, &extents);
    return &canvas->base;
}

const uint8_t* plutogfx_image_canvas_get_pixels(const plutogfx_canvas_t* canvas)
{
    plutogfx_image_canvas_t* image_canvas = (plutogfx_image_canvas_t*)(canvas);
    return image_canvas->image->pixels;
}

int plutogfx_image_canvas_get_width(const plutogfx_canvas_t* canvas)
{
    plutogfx_image_canvas_t* image_canvas = (plutogfx_image_canvas_t*)(canvas);
    return image_canvas->image->width;
}

int plutogfx_image_canvas_get_height(const plutogfx_canvas_t* canvas)
{
    plutogfx_image_canvas_t* image_canvas = (plutogfx_image_canvas_t*)(canvas);
    return image_canvas->image->height;
}

int plutogfx_image_canvas_get_stride(const plutogfx_canvas_t* canvas)
{
    plutogfx_image_canvas_t* image_canvas = (plutogfx_image_canvas_t*)(canvas);
    return image_canvas->image->stride;
}

bool plutogfx_image_canvas_write_to_file(const plutogfx_canvas_t* canvas,
    const char* filename, plutogfx_image_format_t format, int quality)
{
    plutogfx_image_canvas_t* image_canvas = (plutogfx_image_canvas_t*)(canvas);
    return plutogfx_image_write_to_file(image_canvas->image, filename, format, quality);
}

bool plutogfx_image_canvas_write_to_stream(const plutogfx_canvas_t* canvas,
    plutogfx_stream_write_func_t write_func, void* closure,
    plutogfx_image_format_t format, int quality)
{
    plutogfx_image_canvas_t* image_canvas = (plutogfx_image_canvas_t*)(canvas);
    return plutogfx_image_write_to_stream(image_canvas->image, write_func, closure, format, quality);
}
