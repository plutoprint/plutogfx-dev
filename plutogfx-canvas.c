#include "plutogfx-canvas.h"

#include <assert.h>

plutogfx_canvas_type_t plutogfx_canvas_get_type(const plutogfx_canvas_t* canvas)
{
    return canvas->type;
}

plutogfx_canvas_t* plutogfx_canvas_reference(plutogfx_canvas_t* canvas)
{
    plutogfx_increment_reference(canvas);
    return canvas;
}

int plutogfx_canvas_get_reference_count(const plutogfx_canvas_t* canvas)
{
    return plutogfx_get_reference_count(canvas);
}

void plutogfx_canvas_destroy(plutogfx_canvas_t* canvas)
{
    if(plutogfx_destroy_reference(canvas)) {
        plutogfx_array_destroy(&canvas->states);
        canvas->backend->destroy(canvas);
    }
}

void plutogfx_canvas_init(plutogfx_canvas_t* canvas, plutogfx_canvas_type_t type, const plutogfx_canvas_backend_t* backend)
{
    plutogfx_init_reference(canvas);
    plutogfx_array_init(&canvas->states);
    canvas->type = type;
    canvas->backend = backend;

    plutogfx_array_ensure(&canvas->states, 1);
    canvas->states.data[0].extents = PLUTOGFX_EMPTY_RECT;
    canvas->states.data[0].matrix = PLUTOGFX_IDENTITY_MATRIX;
    canvas->states.size += 1;
}

void plutogfx_canvas_save_state(plutogfx_canvas_t* canvas)
{
    plutogfx_array_push(&canvas->states, plutogfx_array_back(&canvas->states));
}

void plutogfx_canvas_restore_state(plutogfx_canvas_t* canvas)
{
    assert(canvas->states.size > 1);
    canvas->states.size -= 1;
}

static plutogfx_canvas_state_t* plutogfx_canvas_get_state(const plutogfx_canvas_t* canvas)
{
    return &canvas->states.data[canvas->states.size - 1];
}

void plutogfx_canvas_set_state(plutogfx_canvas_t* canvas, const plutogfx_matrix_t* matrix, const plutogfx_rect_t* extents)
{
    plutogfx_canvas_state_t* state = plutogfx_canvas_get_state(canvas);
    if(matrix)
        state->matrix = *matrix;
    if(extents) {
        state->extents = *extents;
    }
}

void plutogfx_canvas_get_clip_extents(const plutogfx_canvas_t* canvas, plutogfx_rect_t* extents)
{
    plutogfx_canvas_state_t* state = plutogfx_canvas_get_state(canvas);
    *extents = state->extents;
}

void plutogfx_canvas_translate(plutogfx_canvas_t* canvas, float tx, float ty)
{
    plutogfx_canvas_state_t* state = plutogfx_canvas_get_state(canvas);
    plutogfx_matrix_translate(&state->matrix, tx, ty);
}

void plutogfx_canvas_scale(plutogfx_canvas_t* canvas, float sx, float sy)
{
    plutogfx_canvas_state_t* state = plutogfx_canvas_get_state(canvas);
    plutogfx_matrix_scale(&state->matrix, sx, sy);
}

void plutogfx_canvas_rotate(plutogfx_canvas_t* canvas, float angle)
{
    plutogfx_canvas_state_t* state = plutogfx_canvas_get_state(canvas);
    plutogfx_matrix_rotate(&state->matrix, angle);
}

void plutogfx_canvas_transform(plutogfx_canvas_t* canvas, const plutogfx_matrix_t* matrix)
{
    plutogfx_canvas_state_t* state = plutogfx_canvas_get_state(canvas);
    plutogfx_matrix_multiply(&state->matrix, matrix, &state->matrix);
}

void plutogfx_canvas_set_matrix(plutogfx_canvas_t* canvas, const plutogfx_matrix_t* matrix)
{
    plutogfx_canvas_state_t* state = plutogfx_canvas_get_state(canvas);
    state->matrix = *matrix;
}

void plutogfx_canvas_get_matrix(const plutogfx_canvas_t* canvas, plutogfx_matrix_t* matrix)
{
    plutogfx_canvas_state_t* state = plutogfx_canvas_get_state(canvas);
    *matrix = state->matrix;
}

void plutogfx_canvas_reset_matrix(plutogfx_canvas_t* canvas)
{
    plutogfx_canvas_state_t* state = plutogfx_canvas_get_state(canvas);
    state->matrix = PLUTOGFX_IDENTITY_MATRIX;
}

void plutogfx_canvas_save(plutogfx_canvas_t* canvas)
{
    plutogfx_canvas_save_state(canvas);
    canvas->backend->save(canvas);
}

void plutogfx_canvas_restore(plutogfx_canvas_t* canvas)
{
    if(canvas->states.size == 1)
        return;
    canvas->backend->restore(canvas);
    plutogfx_canvas_restore_state(canvas);
}

int plutogfx_canvas_get_save_count(const plutogfx_canvas_t* canvas)
{
    return canvas->states.size;
}

void plutogfx_canvas_restore_to_count(plutogfx_canvas_t* canvas, int count)
{
    if(count < 1)
        count = 1;
    while(canvas->states.size > count) {
        plutogfx_canvas_restore(canvas);
    }
}

void plutogfx_canvas_push_layer(plutogfx_canvas_t* canvas, const plutogfx_rect_t* extents)
{
    plutogfx_canvas_save_state(canvas);
    plutogfx_canvas_state_t* state = plutogfx_canvas_get_state(canvas);
    if(extents) {
        plutogfx_rect_t device_extents;
        plutogfx_matrix_map_rect(&state->matrix, extents, &device_extents);
        plutogfx_rect_intersect(&state->extents, &state->extents, &device_extents);
    }

    canvas->backend->push_layer(canvas, state);
}

void plutogfx_canvas_pop_layer(plutogfx_canvas_t* canvas, const plutogfx_composite_t* composite)
{
    if(canvas->states.size == 1)
        return;
    plutogfx_canvas_restore_state(canvas);
    plutogfx_canvas_state_t* state = plutogfx_canvas_get_state(canvas);
    canvas->backend->pop_layer(canvas, state, composite);
}

void plutogfx_canvas_clip_rect(plutogfx_canvas_t* canvas, const plutogfx_rect_t* rect)
{
    plutogfx_canvas_state_t* state = plutogfx_canvas_get_state(canvas);

    plutogfx_rect_t extents;
    plutogfx_matrix_map_rect(&state->matrix, rect, &extents);
    if(plutogfx_rect_intersect(&state->extents, &state->extents, &extents)) {
        canvas->backend->clip_rect(canvas, state, rect);
    }
}

void plutogfx_canvas_clip_path(plutogfx_canvas_t* canvas, const plutogfx_path_t* path, plutogfx_fill_rule_t clip_rule)
{
    plutogfx_canvas_state_t* state = plutogfx_canvas_get_state(canvas);

    plutogfx_rect_t extents;
    plutogfx_path_extents(path, &state->matrix, &extents, true);
    if(plutogfx_rect_intersect(&state->extents, &state->extents, &extents)) {
        canvas->backend->clip_path(canvas, state, path, clip_rule);
    }
}

void plutogfx_canvas_draw_rect(plutogfx_canvas_t* canvas, const plutogfx_rect_t* rect,
    const plutogfx_stroke_data_t* stroke_data, const plutogfx_paint_t* paint)
{
    plutogfx_canvas_state_t* state = plutogfx_canvas_get_state(canvas);
    canvas->backend->draw_rect(canvas, state, rect, stroke_data, paint);
}

void plutogfx_canvas_draw_path(plutogfx_canvas_t* canvas,
    const plutogfx_path_t* path, plutogfx_fill_rule_t fill_rule,
    const plutogfx_stroke_data_t* stroke_data, const plutogfx_paint_t* paint)
{
    plutogfx_canvas_state_t* state = plutogfx_canvas_get_state(canvas);
    canvas->backend->draw_path(canvas, state, path, fill_rule, stroke_data, paint);
}

void plutogfx_canvas_draw_glyphs(plutogfx_canvas_t* canvas, const plutogfx_glyph_run_t* glyph_run,
    const plutogfx_stroke_data_t* stroke_data, const plutogfx_paint_t* paint)
{
    plutogfx_canvas_state_t* state = plutogfx_canvas_get_state(canvas);
    if(canvas->backend->draw_glyphs) {
        canvas->backend->draw_glyphs(canvas, state, glyph_run, stroke_data, paint);
    }
}

void plutogfx_canvas_draw_image(plutogfx_canvas_t* canvas, plutogfx_image_t* image,
    const plutogfx_rect_t* src_rect, const plutogfx_rect_t* dst_rect,
    float opacity, plutogfx_blend_mode_t blend_mode)
{
    plutogfx_canvas_state_t* state = plutogfx_canvas_get_state(canvas);
    canvas->backend->draw_image(canvas, state, image, src_rect, dst_rect, opacity, blend_mode);
}

void plutogfx_canvas_add_link(plutogfx_canvas_t* canvas, const char* url, const plutogfx_rect_t* extents)
{
    plutogfx_canvas_state_t* state = plutogfx_canvas_get_state(canvas);
    if(canvas->backend->add_link) {
        canvas->backend->add_link(canvas, state, url, extents);
    }
}

void plutogfx_canvas_add_dest(plutogfx_canvas_t* canvas, const char* name, const plutogfx_point_t* location)
{
    plutogfx_canvas_state_t* state = plutogfx_canvas_get_state(canvas);
    if(canvas->backend->add_dest) {
        canvas->backend->add_dest(canvas, state, name, location);
    }
}
