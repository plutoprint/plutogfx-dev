#ifndef PLUTOGFX_IMAGE_H
#define PLUTOGFX_IMAGE_H

#include "plutogfx.h"
#include "plutogfx-ref-count.h"

typedef union pixman_image pixman_image_t;

typedef enum {
    PLUTOGFX_MIME_TYPE_NONE,
    PLUTOGFX_MIME_TYPE_PNG,
    PLUTOGFX_MIME_TYPE_JPEG
} plutogfx_mime_type_t;

struct _plutogfx_image {
    plutogfx_ref_count_t ref_count;
    pixman_image_t* pixman;
    const uint8_t* mime_data;
    uint32_t mime_length;
    plutogfx_mime_type_t mime_type;
    plutogfx_destroy_func_t destroy_func;
    void* closure;
};

#endif // PLUTOGFX_IMAGE_H
