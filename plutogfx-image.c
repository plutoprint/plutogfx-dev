#include "plutogfx.h"
#include "plutogfx-ref-count.h"

#include <stdlib.h>

struct _plutogfx_image {
    plutogfx_ref_count_t ref_count;
};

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
        free(image);
    }
}
