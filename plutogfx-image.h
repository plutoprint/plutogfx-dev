#ifndef PLUTOGFX_IMAGE_H
#define PLUTOGFX_IMAGE_H

#include "plutogfx.h"
#include "plutogfx-ref-count.h"

typedef union pixman_image pixman_image_t;

typedef enum {
    PLUTOGFX_COLORSPACE_UNKNOWN,
    PLUTOGFX_COLORSPACE_GRAY,
    PLUTOGFX_COLORSPACE_RGB
} plutogfx_colorspace_t;

struct _plutogfx_image {
    plutogfx_ref_count_t ref_count;
    pixman_image_t* pixman;
    const uint8_t* jpeg_data;
    uint32_t jpeg_length;
    plutogfx_colorspace_t jpeg_colorspace;
    plutogfx_destroy_func_t destroy_func;
    void* closure;
};

#endif // PLUTOGFX_IMAGE_H
