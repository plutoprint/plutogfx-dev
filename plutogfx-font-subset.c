#include "plutogfx-font-subset.h"
#include "plutogfx-font.h"

#include <hb-ot.h>

#include <assert.h>

static const plutogfx_text_range_t empty_text_range = {0, 0};

plutogfx_font_subset_t* plutogfx_font_subset_create(int id, const plutogfx_font_t* font)
{
    plutogfx_font_subset_t* subset = malloc(sizeof(plutogfx_font_subset_t));
    subset->id = id;
    subset->face = plutogfx_font_face_reference(font->face);
    subset->font = hb_font_create(font->face->hb);
    subset->glyphs = hb_map_create();

    unsigned int num_coords = 0;
    const float* coords = hb_font_get_var_coords_design(font->hb, &num_coords);
    hb_font_set_var_coords_design(subset->font, coords, num_coords);

    if(num_coords == 0) {
    	subset->coords = NULL;
        subset->num_coords = 0;
    } else {
        subset->coords = malloc(num_coords * sizeof(float));
        memcpy(subset->coords, coords, num_coords * sizeof(float));
        subset->num_coords = num_coords;
    }

    hb_font_set_synthetic_bold(subset->font, font->embolden, font->embolden, false);
    subset->embolden = font->embolden;

    subset->units_per_em = hb_face_get_upem(font->face->hb);
    subset->scale = 1000.f / subset->units_per_em;

    plutogfx_array_init(&subset->text_ranges);
    plutogfx_array_init(&subset->text);

    hb_map_set(subset->glyphs, 0, 0);
    plutogfx_array_push(&subset->text_ranges, empty_text_range);
    return subset;
}

void plutogfx_font_subset_destroy(plutogfx_font_subset_t* subset)
{
    plutogfx_font_face_destroy(subset->face);
    hb_font_destroy(subset->font);
    hb_map_destroy(subset->glyphs);
    plutogfx_array_destroy(&subset->text_ranges);
    plutogfx_array_destroy(&subset->text);
    free(subset->coords);
    free(subset);
}

bool plutogfx_font_subset_matches(const plutogfx_font_subset_t* subset, const plutogfx_font_t* font)
{
    unsigned int num_coords = 0;
    const float* coords = hb_font_get_var_coords_design(font->hb, &num_coords);
    return subset->face == font->face && subset->embolden == font->embolden && subset->num_coords == num_coords
        && (num_coords == 0 || memcmp(subset->coords, coords, num_coords * sizeof(float)) == 0);
}

uint32_t plutogfx_font_subset_map_glyph(const plutogfx_font_subset_t* subset, uint32_t face_glyph)
{
    return hb_map_get(subset->glyphs, face_glyph);
}

static bool font_subset_has_text(const plutogfx_font_subset_t* subset, uint32_t subset_glyph)
{
    return subset->text_ranges.data[subset_glyph].length > 0;
}

static void font_subset_set_text(plutogfx_font_subset_t* subset, uint32_t subset_glyph, const uint16_t* data, int length)
{
    plutogfx_text_range_t* range = &subset->text_ranges.data[subset_glyph];
    range->offset = subset->text.size;
    range->length = length;
    plutogfx_array_append(&subset->text, data, length);
}

void plutogfx_font_subset_add_glyph_run(plutogfx_font_subset_t* subset, const plutogfx_glyph_run_t* glyph_run)
{
    assert(plutogfx_font_subset_matches(subset, glyph_run->font));
    for(int i = 0; i < glyph_run->num_glyphs; i++) {
        const uint32_t face_glyph = glyph_run->glyphs[i].index;
        if(!hb_map_has(subset->glyphs, face_glyph)) {
            const uint32_t subset_glyph = subset->text_ranges.size;
            hb_map_set(subset->glyphs, face_glyph, subset_glyph);
            plutogfx_array_push(&subset->text_ranges, empty_text_range);
        }
    }

    plutogfx_cluster_iterator_t it;
    plutogfx_cluster_iterator_init(&it, glyph_run);
    while(plutogfx_cluster_iterator_has_next(&it)) {
        plutogfx_cluster_t cluster;
        plutogfx_cluster_iterator_next(&it, &cluster);
        if(cluster.num_glyphs == 1) {
            const uint32_t face_glyph = glyph_run->glyphs[cluster.glyph_index].index;
            const uint32_t subset_glyph = hb_map_get(subset->glyphs, face_glyph);
            if(!font_subset_has_text(subset, subset_glyph)) {
                font_subset_set_text(subset, subset_glyph, cluster.text, cluster.text_length);
            }
        }
    }
}
