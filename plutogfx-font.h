#ifndef PLUTOGFX_FONT_H
#define PLUTOGFX_FONT_H

#include "plutogfx.h"
#include "plutogfx-ref-count.h"

typedef struct hb_face_t hb_face_t;

struct _plutogfx_font_face {
    plutogfx_ref_count_t ref_count;
    hb_face_t* hb;
};

typedef struct hb_font_t hb_font_t;

struct _plutogfx_font {
    plutogfx_ref_count_t ref_count;
    plutogfx_font_face_t* face;
    hb_font_t* hb;
    float size;
    float slant;
    float embolden;
    plutogfx_font_metrics_t metrics;
};

typedef struct {
    const uint16_t* text;
    int text_length;
    int glyph_index;
    int num_glyphs;
} plutogfx_cluster_t;

typedef struct {
    const plutogfx_glyph_run_t* glyph_run;
    int glyph_index;
} plutogfx_cluster_iterator_t;

void plutogfx_cluster_iterator_init(plutogfx_cluster_iterator_t* it, const plutogfx_glyph_run_t* glyph_run);
bool plutogfx_cluster_iterator_has_next(const plutogfx_cluster_iterator_t* it);
void plutogfx_cluster_iterator_next(plutogfx_cluster_iterator_t* it, plutogfx_cluster_t* cluster);

#endif // PLUTOGFX_FONT_H
