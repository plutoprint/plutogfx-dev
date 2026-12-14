#include "plutogfx-image.h"

#include <turbojpeg.h>
#include <png.h>

#include <limits.h>
#include <stdlib.h>
#include <string.h>

#ifdef PLUTOGFX_BIG_ENDIAN
#define PLUTOGFX_TJPF_ARGB32 TJPF_ARGB
#define PLUTOGFX_PNG_FORMAT_ARGB32 PNG_FORMAT_ARGB
#else
#define PLUTOGFX_TJPF_ARGB32 TJPF_BGRA
#define PLUTOGFX_PNG_FORMAT_ARGB32 PNG_FORMAT_BGRA
#endif

#define PLUTOGFX_MAX_IMAGE_SIZE 65535

static plutogfx_image_t* plutogfx_image_uninitialized(int width, int height)
{
    if(width <= 0 || height <= 0 || width > PLUTOGFX_MAX_IMAGE_SIZE || height > PLUTOGFX_MAX_IMAGE_SIZE) {
        plutogfx_set_error_message("invalid image size %dx%d", width, height);
        return NULL;
    }

    const int stride = width * 4;
    if(height > INT_MAX / stride) {
        plutogfx_set_error_message("image too large %dx%d", width, height);
        return NULL;
    }

    plutogfx_image_t* image = malloc(sizeof(plutogfx_image_t) + stride * height);
    if(image == NULL) {
        plutogfx_set_error_message("image allocation failed %dx%d", width, height);
        return NULL;
    }

    plutogfx_init_reference(image);
    image->width = width;
    image->height = height;
    image->stride = stride;
    image->pixels = (uint8_t*)(image + 1);
    image->jpeg_data = NULL;
    image->jpeg_length = 0;
    image->jpeg_colorspace = PLUTOGFX_COLORSPACE_UNKNOWN;
    image->destroy_func = NULL;
    image->closure = NULL;
    return image;
}

plutogfx_image_t* plutogfx_image_create(int width, int height)
{
    plutogfx_image_t* image = plutogfx_image_uninitialized(width, height);
    if(image)
        memset(image->pixels, 0, image->stride * image->height);
    return image;
}

static void premultiply_argb(uint8_t* pixels, int width, int height, int stride)
{
    for(int y = 0; y < height; y++) {
        uint32_t* row = (uint32_t*)(pixels + y * stride);
        for(int x = 0; x < width; x++) {
            PLUTOGFX_INIT_UNPACK_PIXEL(row[x], r, g, b, a);
            if(a < 255) {
                PLUTOGFX_PREMULTIPLY_PIXEL(r, g, b, a);
                row[x] = PLUTOGFX_PACK_PIXEL(r, g, b, a);
            }
        }
    }
}

plutogfx_image_t* plutogfx_image_create_from_png(const uint8_t* data, uint32_t length)
{
    png_image png;
    memset(&png, 0, sizeof(png));

    png.version = PNG_IMAGE_VERSION;
    if(!png_image_begin_read_from_memory(&png, data, length)) {
        plutogfx_set_error_message("png error: %s", png.message);
        return NULL;
    }

    plutogfx_image_t* image = plutogfx_image_uninitialized(png.width, png.height);
    if(image == NULL) {
        png_image_free(&png);
        return NULL;
    }

    png.format = PLUTOGFX_PNG_FORMAT_ARGB32;
    if(!png_image_finish_read(&png, NULL, image->pixels, image->stride, NULL)) {
        plutogfx_set_error_message("png error: %s", png.message);
        plutogfx_image_destroy(image);
        return NULL;
    }

    premultiply_argb(image->pixels, image->width, image->height, image->stride);
    return image;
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
            uint32_t r = cmyk[0];
            uint32_t g = cmyk[1];
            uint32_t b = cmyk[2];
            uint32_t k = cmyk[3];
            PLUTOGFX_PREMULTIPLY_PIXEL(r, g, b, k);
            row[x] = PLUTOGFX_PACK_PIXEL(r, g, b, 255);
        }
    }
}

static plutogfx_image_t* decode_jpeg(const uint8_t* data, uint32_t length)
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

    plutogfx_image_t* image = plutogfx_image_uninitialized(width, height);
    if(image == NULL) {
        tjDestroy(tj);
        return NULL;
    }

    const bool cmyk = colorspace == TJCS_CMYK || colorspace == TJCS_YCCK;
    if(tjDecompress2(tj, data, length, image->pixels, width, image->stride, height,
        cmyk ? TJPF_CMYK : PLUTOGFX_TJPF_ARGB32, 0) == -1) {
        plutogfx_set_error_message("jpeg error: %s", tjGetErrorStr2(tj));
        plutogfx_image_destroy(image);
        tjDestroy(tj);
        return NULL;
    }

    if(cmyk)
        convert_cmyk_to_argb(image->pixels, width, height, image->stride);
    image->jpeg_colorspace = to_plutogfx_colorspace(colorspace);
    tjDestroy(tj);
    return image;
}

plutogfx_image_t* plutogfx_image_create_from_jpeg(const uint8_t* data, uint32_t length,
    plutogfx_destroy_func_t destroy_func, void* closure)
{
    plutogfx_image_t* image = decode_jpeg(data, length);
    if(image == NULL) {
        if(destroy_func)
            destroy_func(closure);
        return NULL;
    }

    image->jpeg_data = data;
    image->jpeg_length = length;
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
        if(image->destroy_func)
            image->destroy_func(image->closure);
        free(image);
    }
}

uint8_t* plutogfx_image_get_pixels(const plutogfx_image_t* image)
{
    return image->pixels;
}

int plutogfx_image_get_width(const plutogfx_image_t* image)
{
    return image->width;
}

int plutogfx_image_get_height(const plutogfx_image_t* image)
{
    return image->height;
}

int plutogfx_image_get_stride(const plutogfx_image_t* image)
{
    return image->stride;
}

bool plutogfx_image_write_to_png_stream(const plutogfx_image_t* image, plutogfx_output_stream_t* output)
{
    uint8_t* png_pixels = malloc(image->stride * image->height);
    if(png_pixels == NULL) {
        plutogfx_set_error_message("png error: out of memory");
        return false;
    }

    for(int y = 0; y < image->height; y++) {
        const uint32_t* src = (const uint32_t*)(image->pixels + y * image->stride);
        uint32_t* dst = (uint32_t*)(png_pixels + y * image->stride);
        for(int x = 0; x < image->width; x++) {
            PLUTOGFX_INIT_UNPACK_PIXEL(src[x], r, g, b, a);
            PLUTOGFX_UNPREMULTIPLY_PIXEL(r, g, b, a);
            dst[x] = PLUTOGFX_PACK_PIXEL(r, g, b, a);
        }
    }

    png_image png;
    memset(&png, 0, sizeof(png));

    png.version = PNG_IMAGE_VERSION;
    png.width = image->width;
    png.height = image->height;
    png.format = PLUTOGFX_PNG_FORMAT_ARGB32;

    png_alloc_size_t png_size = PNG_IMAGE_PNG_SIZE_MAX(png);
    uint8_t* png_data = malloc(png_size);
    if(png_data == NULL) {
        plutogfx_set_error_message("png error: out of memory");
        free(png_pixels);
        return false;
    }

    if(!png_image_write_to_memory(&png, png_data, &png_size, 0, png_pixels, image->stride, NULL)) {
        plutogfx_set_error_message("png error: %s", png.message);
        free(png_data);
        free(png_pixels);
        return false;
    }

    plutogfx_output_stream_write(output, png_data, png_size);
    free(png_data);
    free(png_pixels);
    return !output->failed;
}

bool plutogfx_image_write_to_jpeg_stream(const plutogfx_image_t* image, plutogfx_output_stream_t* output, int quality)
{
    if(image->jpeg_data) {
        plutogfx_output_stream_write(output, image->jpeg_data, image->jpeg_length);
        return !output->failed;
    }

    tjhandle tj = tjInitCompress();
    if(tj == NULL) {
        plutogfx_set_error_message("jpeg error: %s", tjGetErrorStr2(tj));
        return false;
    }

    unsigned char* jpeg_data = NULL;
    unsigned long jpeg_size = 0;
    if(tjCompress2(tj, image->pixels, image->width, image->stride, image->height, PLUTOGFX_TJPF_ARGB32,
        &jpeg_data, &jpeg_size, TJSAMP_420, PLUTOGFX_CLAMP(quality, 1, 100), 0) == -1) {
        plutogfx_set_error_message("jpeg error: %s", tjGetErrorStr2(tj));
        tjFree(jpeg_data);
        tjDestroy(tj);
        return false;
    }

    plutogfx_output_stream_write(output, jpeg_data, jpeg_size);
    tjFree(jpeg_data);
    tjDestroy(tj);
    return !output->failed;
}
