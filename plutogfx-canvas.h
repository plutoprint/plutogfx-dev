#ifndef PLUTOGFX_CANVAS_H
#define PLUTOGFX_CANVAS_H

#include "plutogfx.h"
#include "plutogfx-private.h"
#include "plutogfx-array.h"

typedef struct {
    void (*destroy)(void* canvas);

    void (*save)(void* canvas);
    void (*restore)(void* canvas);

    void (*push_layer)(void* canvas, const plutogfx_layer_t* layer);
    void (*pop_layer)(void* canvas);

    void (*clip_path)(void* canvas, const plutogfx_path_t* path, plutogfx_fill_rule_t clip_rule, const plutogfx_matrix_t* matrix);

    void (*fill_path)(void* canvas, const plutogfx_path_t* path, plutogfx_fill_rule_t fill_rule, plutogfx_paint_t* paint, const plutogfx_matrix_t* matrix);
    void (*stroke_path)(void* canvas, const plutogfx_path_t* path, const plutogfx_stroke_t* stroke, plutogfx_paint_t* paint, const plutogfx_matrix_t* matrix);

    void (*fill_glyphs)(void* canvas, const plutogfx_glyph_run_t* run, const plutogfx_paint_t* paint, const plutogfx_matrix_t* matrix);
    void (*stroke_glyphs)(void* canvas, const plutogfx_glyph_run_t* run, const plutogfx_stroke_t* stroke, const plutogfx_paint_t* paint, const plutogfx_matrix_t* matrix);

    void (*add_link)(void* canvas, const char* url, const plutogfx_rect_t* extents, const plutogfx_matrix_t* matrix);
    void (*add_dest)(void* canvas, const char* name, const plutogfx_point_t* location, const plutogfx_matrix_t* matrix);
} plutogfx_canvas_backend_t;

typedef struct {
    plutogfx_rect_t extents;
    plutogfx_matrix_t matrix;
    bool clipping;
    bool compositing;
} plutogfx_canvas_state_t;

PLUTOGFX_ARRAY_TYPEDEF(plutogfx_canvas_state_t, plutogfx_canvas_state_array_t);

typedef struct plutogfx_canvas {
    plutogfx_ref_count_t ref_count;
    plutogfx_canvas_type_t type;
    const plutogfx_canvas_backend_t* backend;
    plutogfx_canvas_state_array_t states;
} plutogfx_canvas_t;

void plutogfx_canvas_init(plutogfx_canvas_t* canvas, plutogfx_canvas_type_t type, const plutogfx_rect_t* extents, const plutogfx_canvas_backend_t* backend);
plutogfx_canvas_state_t* plutogfx_canvas_get_state(const plutogfx_canvas_t* canvas);

#endif // PLUTOGFX_CANVAS_H
