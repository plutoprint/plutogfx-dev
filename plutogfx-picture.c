#include "plutogfx.h"
#include "plutogfx-ref-count.h"

#include <stdlib.h>

struct _plutogfx_picture {
    plutogfx_ref_count_t ref_count;
};

plutogfx_picture_t* plutogfx_picture_reference(plutogfx_picture_t* picture)
{
    plutogfx_increment_reference(picture);
    return picture;
}

int plutogfx_picture_get_reference_count(const plutogfx_picture_t* picture)
{
    return plutogfx_get_reference_count(picture);
}

void plutogfx_picture_destroy(plutogfx_picture_t* picture)
{
    if(plutogfx_destroy_reference(picture)) {
        free(picture);
    }
}
