#include "plutogfx.h"
#include "plutogfx-ref-count.h"

#include <stdlib.h>

struct _plutogfx_font {
    plutogfx_ref_count_t ref_count;
};

plutogfx_font_t* plutogfx_font_reference(plutogfx_font_t* font)
{
    plutogfx_increment_reference(font);
    return font;
}

int plutogfx_font_get_reference_count(const plutogfx_font_t* font)
{
    return plutogfx_get_reference_count(font);
}

void plutogfx_font_destroy(plutogfx_font_t* font)
{
    if(plutogfx_destroy_reference(font)) {
        free(font);
    }
}
