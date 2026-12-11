#include "plutogfx-font.h"

#include <hb-ot.h>

#include <stdlib.h>

static hb_face_t* create_hb_face(hb_blob_t* blob, int index)
{
    unsigned int num_faces = hb_face_count(blob);
    if(num_faces == 0) {
        plutogfx_set_error_message("font error: unsupported font format");
        hb_blob_destroy(blob);
        return NULL;
    }

    if(index < 0 || (index & 0xFFFF) >= num_faces) {
        plutogfx_set_error_message("font error: invalid face index %d (font has %u faces)", index, num_faces);
        hb_blob_destroy(blob);
        return NULL;
    }

    hb_face_t* face = hb_face_create(blob, index);
    if(hb_face_get_glyph_count(face) == 0) {
        plutogfx_set_error_message("font error: face %d has no glyphs", index);
        hb_face_destroy(face);
        hb_blob_destroy(blob);
        return NULL;
    }

    hb_face_make_immutable(face);
    hb_blob_destroy(blob);
    return face;
}

static plutogfx_font_face_t* create_font_face(hb_face_t* hb)
{
    if(hb == NULL)
        return NULL;
    plutogfx_font_face_t* face = malloc(sizeof(plutogfx_font_face_t));
    plutogfx_init_reference(face);
    face->hb = hb;
    return face;
}

plutogfx_font_face_t* plutogfx_font_face_create_from_data(const uint8_t* data, uint32_t length, int index,
    plutogfx_destroy_func_t destroy_func, void* closure)
{
    hb_blob_t* blob = hb_blob_create_or_fail((const char*)(data), length, HB_MEMORY_MODE_READONLY, closure, destroy_func);
    if(blob == NULL) {
        plutogfx_set_error_message("font error: out of memory");
        return NULL;
    }

    return create_font_face(create_hb_face(blob, index));
}

plutogfx_font_face_t* plutogfx_font_face_create_from_file(const char* filename, int index)
{
    hb_blob_t* blob = hb_blob_create_from_file_or_fail(filename);
    if(blob == NULL) {
        plutogfx_set_error_message("font error: failed to load '%s'", filename);
        return NULL;
    }

    return create_font_face(create_hb_face(blob, index));
}

plutogfx_font_face_t* plutogfx_font_face_reference(plutogfx_font_face_t* face)
{
    plutogfx_increment_reference(face);
    return face;
}

int plutogfx_font_face_get_reference_count(const plutogfx_font_face_t* face)
{
    return plutogfx_get_reference_count(face);
}

void plutogfx_font_face_destroy(plutogfx_font_face_t* face)
{
    if(plutogfx_destroy_reference(face)) {
        hb_face_destroy(face->hb);
        free(face);
    }
}

#define PLUTOGFX_HB_SCALE 65536.0

#define PLUTOGFX_FLOAT_TO_HB(v) ((hb_position_t)((v) * PLUTOGFX_HB_SCALE + ((v) < 0 ? -0.5 : 0.5)))
#define PLUTOGFX_HB_TO_FLOAT(v) ((float)((v) / PLUTOGFX_HB_SCALE))

static float font_metric(hb_font_t* font, hb_ot_metrics_tag_t tag)
{
    hb_position_t value = 0;
    hb_ot_metrics_get_position_with_fallback(font, tag, &value);
    return PLUTOGFX_HB_TO_FLOAT(value);
}

static void font_init_metrics(hb_font_t* font, plutogfx_font_metrics_t* metrics)
{
    metrics->ascent = font_metric(font, HB_OT_METRICS_TAG_HORIZONTAL_ASCENDER);
    metrics->descent = -font_metric(font, HB_OT_METRICS_TAG_HORIZONTAL_DESCENDER);
    metrics->line_gap = font_metric(font, HB_OT_METRICS_TAG_HORIZONTAL_LINE_GAP);
    metrics->x_height = font_metric(font, HB_OT_METRICS_TAG_X_HEIGHT);
    metrics->cap_height = font_metric(font, HB_OT_METRICS_TAG_CAP_HEIGHT);
    metrics->underline_position = -font_metric(font, HB_OT_METRICS_TAG_UNDERLINE_OFFSET);
    metrics->underline_thickness = font_metric(font, HB_OT_METRICS_TAG_UNDERLINE_SIZE);
    metrics->strikeout_position = font_metric(font, HB_OT_METRICS_TAG_STRIKEOUT_OFFSET);
    metrics->strikeout_thickness = font_metric(font, HB_OT_METRICS_TAG_STRIKEOUT_SIZE);
}

static void font_set_variations(hb_font_t* font, const plutogfx_font_variation_t* variations, int num_variations)
{
    if(num_variations == 0)
        return;
    hb_variation_t* hb_variations = malloc(num_variations * sizeof(hb_variation_t));
    for(int i = 0; i < num_variations; i++) {
        hb_variations[i].tag = variations[i].tag;
        hb_variations[i].value = variations[i].value;
    }

    hb_font_set_variations(font, hb_variations, num_variations);
    free(hb_variations);
}

plutogfx_font_t* plutogfx_font_create(plutogfx_font_face_t* face, float size, float slant, float embolden,
    const plutogfx_font_variation_t* variations, int num_variations)
{
    const int scale = PLUTOGFX_FLOAT_TO_HB(size);

    hb_font_t* hb_font = hb_font_create(face->hb);
    hb_font_set_scale(hb_font, scale, scale);
    hb_font_set_synthetic_slant(hb_font, slant);
    hb_font_set_synthetic_bold(hb_font, embolden, embolden, false);
    font_set_variations(hb_font, variations, num_variations);
    hb_font_make_immutable(hb_font);

    plutogfx_font_t* font = malloc(sizeof(plutogfx_font_t));
    plutogfx_init_reference(font);
    font->face = plutogfx_font_face_reference(face);
    font->hb = hb_font;
    font->size = size;
    font->slant = slant;
    font->embolden = embolden;
    font_init_metrics(hb_font, &font->metrics);
    return font;
}

plutogfx_font_face_t* plutogfx_font_get_face(const plutogfx_font_t* font)
{
    return font->face;
}

float plutogfx_font_get_size(const plutogfx_font_t* font)
{
    return font->size;
}

float plutogfx_font_get_slant(const plutogfx_font_t* font)
{
    return font->slant;
}

float plutogfx_font_get_embolden(const plutogfx_font_t* font)
{
    return font->embolden;
}

void plutogfx_font_get_metrics(const plutogfx_font_t* font, plutogfx_font_metrics_t* metrics)
{
    *metrics = font->metrics;
}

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
        plutogfx_font_face_destroy(font->face);
        hb_font_destroy(font->hb);
        free(font);
    }
}

void plutogfx_cluster_iterator_init(plutogfx_cluster_iterator_t* it, const plutogfx_glyph_run_t* glyph_run)
{
    it->glyph_run = glyph_run;
    it->glyph_index = 0;
}

bool plutogfx_cluster_iterator_has_next(const plutogfx_cluster_iterator_t* it)
{
    return it->glyph_index < it->glyph_run->num_glyphs;
}

void plutogfx_cluster_iterator_next(plutogfx_cluster_iterator_t* it, plutogfx_cluster_t* cluster)
{
    const plutogfx_glyph_run_t* glyph_run = it->glyph_run;
    const plutogfx_glyph_t* glyphs = glyph_run->glyphs;
    const int num_glyphs = glyph_run->num_glyphs;
    const int first = it->glyph_index;
    const uint32_t start = glyphs[first].cluster;
    int next = first + 1;
    while(next < num_glyphs && glyphs[next].cluster == start)
        next++;
    uint32_t end = glyph_run->text_length;
    if(first > 0 && glyphs[first - 1].cluster > start)
        end = glyphs[first - 1].cluster;
    if(next < num_glyphs && glyphs[next].cluster > start && glyphs[next].cluster < end)
        end = glyphs[next].cluster;
    cluster->text = glyph_run->text + start;
    cluster->text_length = end - start;
    cluster->glyph_index = first;
    cluster->num_glyphs = next - first;
    it->glyph_index = next;
}
