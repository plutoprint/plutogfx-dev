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

static plutogfx_image_t* plutogfx_image_create_for_pixman(pixman_image_t* pixman)
{
    plutogfx_image_t* image = malloc(sizeof(plutogfx_image_t));
    plutogfx_init_reference(image);
    image->pixman = pixman;
    image->jpeg_data = NULL;
    image->jpeg_length = 0;
    image->jpeg_colorspace = PLUTOGFX_COLORSPACE_UNKNOWN;
    image->destroy_func = NULL;
    image->closure = NULL;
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
    return plutogfx_image_create_for_pixman(pixman);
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

plutogfx_image_t* plutogfx_image_create_from_png(const uint8_t* data, uint32_t length)
{
    pixman_image_t* pixman = decode_png(data, length);
    if(pixman == NULL)
        return NULL;
    return plutogfx_image_create_for_pixman(pixman);
}

static plutogfx_colorspace_t to_plutogfx_colorspace(int colorspace)
{
    switch(colorspace) {
    case TJCS_GRAY:
        return PLUTOGFX_COLORSPACE_GRAY;
    case TJCS_YCbCr:
        return PLUTOGFX_COLORSPACE_RGB;
    default:
        return PLUTOGFX_COLORSPACE_UNKNOWN;
    }
}

static void convert_cmyk_to_argb(uint8_t* pixels, int width, int height, int stride)
{
    for(int y = 0; y < height; y++) {
        uint32_t* row = (uint32_t*)(pixels + y * stride);
        for(int x = 0; x < width; x++) {
            const uint8_t* cmyk = (const uint8_t*)(row + x);
            uint32_t k = cmyk[3];
            uint32_t r = (cmyk[0] * k + 127) / 255;
            uint32_t g = (cmyk[1] * k + 127) / 255;
            uint32_t b = (cmyk[2] * k + 127) / 255;
            row[x] = 0xFF000000 | (r << 16) | (g << 8) | b;
        }
    }
}

static pixman_image_t* decode_jpeg(const uint8_t* data, uint32_t length, plutogfx_colorspace_t* colorspace)
{
    tjhandle tj = tjInitDecompress();
    if(tj == NULL) {
        plutogfx_set_error_message("jpeg error: %s", tjGetErrorStr2(tj));
        return NULL;
    }

    int width, height, jpeg_subsamp, jpeg_colorspace;
    if(tjDecompressHeader3(tj, data, length, &width, &height, &jpeg_subsamp, &jpeg_colorspace) == -1) {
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

    const bool cmyk = jpeg_colorspace == TJCS_CMYK || jpeg_colorspace == TJCS_YCCK;
    if(tjDecompress2(tj, data, length, pixels, width, stride, height, cmyk ? TJPF_CMYK : PLUTOGFX_TJPF_ARGB32, 0) == -1) {
        plutogfx_set_error_message("jpeg error: %s", tjGetErrorStr2(tj));
        pixman_image_unref(pixman);
        tjDestroy(tj);
        return NULL;
    }

    if(cmyk)
        convert_cmyk_to_argb(pixels, width, height, stride);
    *colorspace = to_plutogfx_colorspace(jpeg_colorspace);
    tjDestroy(tj);
    return pixman;
}

plutogfx_image_t* plutogfx_image_create_from_jpeg(const uint8_t* data, uint32_t length, plutogfx_destroy_func_t destroy_func, void* closure)
{
    plutogfx_colorspace_t colorspace = PLUTOGFX_COLORSPACE_UNKNOWN;

    pixman_image_t* pixman = decode_jpeg(data, length, &colorspace);
    if(pixman == NULL) {
        if(destroy_func)
            destroy_func(closure);
        return NULL;
    }

    plutogfx_image_t* image = plutogfx_image_create_for_pixman(pixman);
    image->jpeg_data = data;
    image->jpeg_length = length;
    image->jpeg_colorspace = colorspace;
    image->destroy_func = destroy_func;
    image->closure = closure;
    return image;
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
        pixman_image_unref(image->pixman);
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
