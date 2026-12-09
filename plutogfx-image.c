#include "plutogfx-image.h"

#include <pixman.h>
#include <turbojpeg.h>
#include <png.h>

#include <stdlib.h>
#include <string.h>

#ifdef PLUTOGFX_BIG_ENDIAN
#define PLUTOGFX_TJPF_ARGB32 TJPF_ARGB
#define PLUTOGFX_PNG_FORMAT_ARGB32 PNG_FORMAT_ARGB
#else
#define PLUTOGFX_TJPF_ARGB32 TJPF_BGRA
#define PLUTOGFX_PNG_FORMAT_ARGB32 PNG_FORMAT_BGRA
#endif

#define PLUTOGFX_MAX_IMAGE_SIZE 32767

static plutogfx_image_t* plutogfx_image_create_for_pixman(pixman_image_t* pixman, const uint8_t* mime_data, uint32_t mime_length,
    plutogfx_mime_type_t mime_type, plutogfx_destroy_func_t destroy_func, void* closure)
{
    plutogfx_image_t* image = malloc(sizeof(plutogfx_image_t));
    plutogfx_init_reference(image);
    image->pixman = pixman;
    image->mime_data = mime_data;
    image->mime_length = mime_length;
    image->mime_type = mime_type;
    image->destroy_func = destroy_func;
    image->closure = closure;
    return image;
}

static pixman_image_t* create_pixman_image(int width, int height, bool clear)
{
    if(width <= 0 || height <= 0 || width > PLUTOGFX_MAX_IMAGE_SIZE || height > PLUTOGFX_MAX_IMAGE_SIZE) {
        plutogfx_set_error_message("invalid image size %dx%d", width, height);
        return NULL;
    }

    if(clear)
        return pixman_image_create_bits(PIXMAN_a8r8g8b8, width, height, NULL, 0);
    return pixman_image_create_bits_no_clear(PIXMAN_a8r8g8b8, width, height, NULL, 0);
}

plutogfx_image_t* plutogfx_image_create(int width, int height)
{
    pixman_image_t* pixman = create_pixman_image(width, height, true);
    if(pixman == NULL)
        return NULL;
    return plutogfx_image_create_for_pixman(pixman, NULL, 0, PLUTOGFX_MIME_TYPE_NONE, NULL, NULL);
}

static void premultiply_argb(uint8_t* pixels, int width, int height, int stride)
{
    for(int y = 0; y < height; y++) {
        uint32_t* row = (uint32_t*)(pixels + y * stride);
        for(int x = 0; x < width; x++) {
            uint32_t pixel = row[x];
            uint32_t a = pixel >> 24;
            if(a == 255)
                continue;
            if(a == 0) {
                row[x] = 0;
                continue;
            }

            uint32_t r = (((pixel >> 16) & 0xFF) * a + 127) / 255;
            uint32_t g = (((pixel >> 8) & 0xFF) * a + 127) / 255;
            uint32_t b = ((pixel & 0xFF) * a + 127) / 255;
            row[x] = (a << 24) | (r << 16) | (g << 8) | b;
        }
    }
}

static pixman_image_t* decode_png(const uint8_t* data, uint32_t length)
{
    png_image png;
    memset(&png, 0, sizeof(png));

    png.version = PNG_IMAGE_VERSION;
    if(!png_image_begin_read_from_memory(&png, data, length)) {
        plutogfx_set_error_message("png error: %s", png.message);
        return NULL;
    }

    pixman_image_t* pixman = create_pixman_image(png.width, png.height, false);
    if(pixman == NULL) {
        png_image_free(&png);
        return NULL;
    }

    uint8_t* pixels = (uint8_t*)pixman_image_get_data(pixman);
    int stride = pixman_image_get_stride(pixman);

    png.format = PLUTOGFX_PNG_FORMAT_ARGB32;
    if(!png_image_finish_read(&png, NULL, pixels, stride, NULL)) {
        plutogfx_set_error_message("png error: %s", png.message);
        pixman_image_unref(pixman);
        return NULL;
    }

    premultiply_argb(pixels, png.width, png.height, stride);
    return pixman;
}

plutogfx_image_t* plutogfx_image_create_from_png(const uint8_t* data, uint32_t length, plutogfx_destroy_func_t destroy_func, void* closure)
{
    pixman_image_t* pixman = decode_png(data, length);
    if(pixman == NULL) {
        if(destroy_func)
            destroy_func(closure);
        return NULL;
    }

    return plutogfx_image_create_for_pixman(pixman, data, length, PLUTOGFX_MIME_TYPE_PNG, destroy_func, closure);
}

static pixman_image_t* decode_jpeg(const uint8_t* data, uint32_t length)
{
    tjhandle tj = tjInitDecompress();
    if(tj == NULL) {
        plutogfx_set_error_message("jpeg error: %s", tjGetErrorStr2(tj));
        return NULL;
    }

    int width, height, subsamp, colorspace;
    if(tjDecompressHeader3(tj, data, length, &width, &height, &subsamp, &colorspace) == -1) {
        plutogfx_set_error_message("jpeg error: %s", tjGetErrorStr2(tj));
        tjDestroy(tj);
        return NULL;
    }

    pixman_image_t* pixman = create_pixman_image(width, height, false);
    if(pixman == NULL) {
        tjDestroy(tj);
        return NULL;
    }

    uint8_t* pixels = (uint8_t*)pixman_image_get_data(pixman);
    int stride = pixman_image_get_stride(pixman);

    if(tjDecompress2(tj, data, length, pixels, width, stride, height, PLUTOGFX_TJPF_ARGB32, 0) == -1) {
        plutogfx_set_error_message("jpeg error: %s", tjGetErrorStr2(tj));
        pixman_image_unref(pixman);
        tjDestroy(tj);
        return NULL;
    }

    return pixman;
}

plutogfx_image_t* plutogfx_image_create_from_jpeg(const uint8_t* data, uint32_t length, plutogfx_destroy_func_t destroy_func, void* closure)
{
    pixman_image_t* pixman = decode_jpeg(data, length);
    if(pixman == NULL) {
        if(destroy_func)
            destroy_func(closure);
        return NULL;
    }

    return plutogfx_image_create_for_pixman(pixman, data, length, PLUTOGFX_MIME_TYPE_JPEG, destroy_func, closure);
}

plutogfx_image_t* plutogfx_image_reference(plutogfx_image_t* image)
{
    plutogfx_increment_reference(image);
    return image;
}

int plutogfx_image_get_reference_count(const plutogfx_image_t* image)
{
    return plutogfx_get_reference_count(image);
}

void plutogfx_image_destroy(plutogfx_image_t* image)
{
    if(plutogfx_destroy_reference(image)) {
        if(image->destroy_func)
            image->destroy_func(image->closure);
        free(image);
    }
}

uint8_t* plutogfx_image_get_data(const plutogfx_image_t* image)
{
    return (uint8_t*)pixman_image_get_data(image->pixman);
}

int plutogfx_image_get_width(const plutogfx_image_t* image)
{
    return pixman_image_get_width(image->pixman);
}

int plutogfx_image_get_height(const plutogfx_image_t* image)
{
    return pixman_image_get_height(image->pixman);
}

int plutogfx_image_get_stride(const plutogfx_image_t* image)
{
    return pixman_image_get_stride(image->pixman);
}
