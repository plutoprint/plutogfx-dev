#ifndef PLUTOGFX_H
#define PLUTOGFX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PLUTOGFX_PI      3.14159265358979323846f
#define PLUTOGFX_TWO_PI  6.28318530717958647693f
#define PLUTOGFX_HALF_PI 1.57079632679489661923f
#define PLUTOGFX_SQRT2   1.41421356237309504880f
#define PLUTOGFX_KAPPA   0.55228474983079339840f

#define PLUTOGFX_DEG2RAD(x) ((x) * (PLUTOGFX_PI / 180.0f))
#define PLUTOGFX_RAD2DEG(x) ((x) * (180.0f / PLUTOGFX_PI))

#define PLUTOGFX_MIN(a, b) ((a) < (b) ? (a) : (b))
#define PLUTOGFX_MAX(a, b) ((a) > (b) ? (a) : (b))
#define PLUTOGFX_CLAMP(v, lo, hi) ((v) < (lo) ? (lo) : ((v) > (hi) ? (hi) : (v)))

static inline float plutogfx_minf(float a, float b) { return PLUTOGFX_MIN(a, b); }
static inline float plutogfx_maxf(float a, float b) { return PLUTOGFX_MAX(a, b); }
static inline float plutogfx_clampf(float v, float lo, float hi) { return PLUTOGFX_CLAMP(v, lo, hi); }

#if defined(__GNUC__)
#define PLUTOGFX_PRINTF_FORMAT(fmt, args) __attribute__((format(printf, fmt, args)))
#else
#define PLUTOGFX_PRINTF_FORMAT(fmt, args)
#endif

void plutogfx_set_error_message(const char* format, ...) PLUTOGFX_PRINTF_FORMAT(1, 2);
const char* plutogfx_get_error_message(void);
void plutogfx_clear_error_message(void);

typedef bool (*plutogfx_write_func_t)(void* closure, const void* data, size_t length);
typedef void (*plutogfx_destroy_func_t)(void* closure);

typedef struct plutogfx_color {
    float r;
    float g;
    float b;
    float a;
} plutogfx_color_t;

#define PLUTOGFX_MAKE_COLOR(r, g, b, a) ((plutogfx_color_t){r, g, b, a})

#define PLUTOGFX_BLACK_COLOR   PLUTOGFX_MAKE_COLOR(0, 0, 0, 1)
#define PLUTOGFX_WHITE_COLOR   PLUTOGFX_MAKE_COLOR(1, 1, 1, 1)
#define PLUTOGFX_RED_COLOR     PLUTOGFX_MAKE_COLOR(1, 0, 0, 1)
#define PLUTOGFX_GREEN_COLOR   PLUTOGFX_MAKE_COLOR(0, 1, 0, 1)
#define PLUTOGFX_BLUE_COLOR    PLUTOGFX_MAKE_COLOR(0, 0, 1, 1)
#define PLUTOGFX_YELLOW_COLOR  PLUTOGFX_MAKE_COLOR(1, 1, 0, 1)
#define PLUTOGFX_CYAN_COLOR    PLUTOGFX_MAKE_COLOR(0, 1, 1, 1)
#define PLUTOGFX_MAGENTA_COLOR PLUTOGFX_MAKE_COLOR(1, 0, 1, 1)

void plutogfx_color_init_rgb(plutogfx_color_t* color, float r, float g, float b);
void plutogfx_color_init_rgba(plutogfx_color_t* color, float r, float g, float b, float a);
void plutogfx_color_init_argb32(plutogfx_color_t* color, unsigned int value);
void plutogfx_color_init_rgb8(plutogfx_color_t* color, int r, int g, int b);
void plutogfx_color_init_rgba8(plutogfx_color_t* color, int r, int g, int b, int a);
void plutogfx_color_init_hsl(plutogfx_color_t* color, float h, float s, float l);
void plutogfx_color_init_hsla(plutogfx_color_t* color, float h, float s, float l, float a);

unsigned int plutogfx_color_to_argb32(const plutogfx_color_t* color);

typedef struct plutogfx_point {
    float x;
    float y;
} plutogfx_point_t;

#define PLUTOGFX_MAKE_POINT(x, y) ((plutogfx_point_t){x, y})
#define PLUTOGFX_EMPTY_POINT PLUTOGFX_MAKE_POINT(0, 0)

typedef struct plutogfx_rect {
    float x;
    float y;
    float w;
    float h;
} plutogfx_rect_t;

#define PLUTOGFX_MAKE_RECT(x, y, w, h) ((plutogfx_rect_t){x, y, w, h})

#define PLUTOGFX_EMPTY_RECT PLUTOGFX_MAKE_RECT(0, 0, 0, 0)
#define PLUTOGFX_INVALID_RECT PLUTOGFX_MAKE_RECT(0, 0, -1, -1)

#define PLUTOGFX_IS_EMPTY_RECT(rect) ((rect)->w <= 0.f || (rect)->h <= 0.f)
#define PLUTOGFX_IS_VALID_RECT(rect) ((rect)->w >= 0.f && (rect)->h >= 0.f)

void plutogfx_rect_init(plutogfx_rect_t* rect, float x, float y, float w, float h);
void plutogfx_rect_init_empty(plutogfx_rect_t* rect);
void plutogfx_rect_init_size(plutogfx_rect_t* rect, float w, float h);
void plutogfx_rect_init_extents(plutogfx_rect_t* rect, float l, float t, float r, float b);

bool plutogfx_rect_intersect(plutogfx_rect_t* rect, const plutogfx_rect_t* left, const plutogfx_rect_t* right);
void plutogfx_rect_unite(plutogfx_rect_t* rect, const plutogfx_rect_t* left, const plutogfx_rect_t* right);

typedef struct plutogfx_matrix {
    float a;
    float b;
    float c;
    float d;
    float e;
    float f;
} plutogfx_matrix_t;

#define PLUTOGFX_MAKE_MATRIX(a, b, c, d, e, f) ((plutogfx_matrix_t){a, b, c, d, e, f})
#define PLUTOGFX_MAKE_SCALE(x, y) PLUTOGFX_MAKE_MATRIX(x, 0, 0, y, 0, 0)
#define PLUTOGFX_MAKE_TRANSLATE(x, y) PLUTOGFX_MAKE_MATRIX(1, 0, 0, 1, x, y)
#define PLUTOGFX_IDENTITY_MATRIX PLUTOGFX_MAKE_MATRIX(1, 0, 0, 1, 0, 0)

void plutogfx_matrix_init(plutogfx_matrix_t* matrix, float a, float b, float c, float d, float e, float f);
void plutogfx_matrix_init_identity(plutogfx_matrix_t* matrix);
void plutogfx_matrix_init_translate(plutogfx_matrix_t* matrix, float tx, float ty);
void plutogfx_matrix_init_scale(plutogfx_matrix_t* matrix, float sx, float sy);
void plutogfx_matrix_init_rotate(plutogfx_matrix_t* matrix, float angle);
void plutogfx_matrix_init_shear(plutogfx_matrix_t* matrix, float shx, float shy);

void plutogfx_matrix_translate(plutogfx_matrix_t* matrix, float tx, float ty);
void plutogfx_matrix_scale(plutogfx_matrix_t* matrix, float sx, float sy);
void plutogfx_matrix_rotate(plutogfx_matrix_t* matrix, float angle);
void plutogfx_matrix_shear(plutogfx_matrix_t* matrix, float shx, float shy);
void plutogfx_matrix_multiply(plutogfx_matrix_t* matrix, const plutogfx_matrix_t* left, const plutogfx_matrix_t* right);
bool plutogfx_matrix_invert(const plutogfx_matrix_t* matrix, plutogfx_matrix_t* inverse);
void plutogfx_matrix_map(const plutogfx_matrix_t* matrix, float x, float y, float* xx, float* yy);
void plutogfx_matrix_map_point(const plutogfx_matrix_t* matrix, const plutogfx_point_t* src, plutogfx_point_t* dst);
void plutogfx_matrix_map_points(const plutogfx_matrix_t* matrix, const plutogfx_point_t* src, plutogfx_point_t* dst, int count);
void plutogfx_matrix_map_rect(const plutogfx_matrix_t* matrix, const plutogfx_rect_t* src, plutogfx_rect_t* dst);

typedef struct plutogfx_path plutogfx_path_t;

typedef enum plutogfx_path_command {
    PLUTOGFX_PATH_COMMAND_MOVE_TO,
    PLUTOGFX_PATH_COMMAND_LINE_TO,
    PLUTOGFX_PATH_COMMAND_CUBIC_TO,
    PLUTOGFX_PATH_COMMAND_CLOSE
} plutogfx_path_command_t;

typedef union plutogfx_path_element {
    struct {
        plutogfx_path_command_t command;
        int length;
    } header;
    plutogfx_point_t point;
} plutogfx_path_element_t;

typedef struct plutogfx_path_iterator {
    const plutogfx_matrix_t* matrix;
    const plutogfx_path_element_t* elements;
    int size;
    int index;
} plutogfx_path_iterator_t;

void plutogfx_path_iterator_init(plutogfx_path_iterator_t* it, const plutogfx_path_t* path, const plutogfx_matrix_t* matrix);
bool plutogfx_path_iterator_has_next(const plutogfx_path_iterator_t* it);
plutogfx_path_command_t plutogfx_path_iterator_next(plutogfx_path_iterator_t* it, plutogfx_point_t points[3]);

plutogfx_path_t* plutogfx_path_create(void);
plutogfx_path_t* plutogfx_path_reference(plutogfx_path_t* path);

void plutogfx_path_destroy(plutogfx_path_t* path);
int plutogfx_path_get_reference_count(plutogfx_path_t* path);

int plutogfx_path_get_elements(plutogfx_path_t* path, const plutogfx_path_element_t** elements);

void plutogfx_path_move_to(plutogfx_path_t* path, float x, float y);
void plutogfx_path_line_to(plutogfx_path_t* path, float x, float y);
void plutogfx_path_quad_to(plutogfx_path_t* path, float x1, float y1, float x2, float y2);
void plutogfx_path_cubic_to(plutogfx_path_t* path, float x1, float y1, float x2, float y2, float x3, float y3);
void plutogfx_path_arc_to(plutogfx_path_t* path, float rx, float ry, float angle, bool large_arc_flag, bool sweep_flag, float x, float y);
void plutogfx_path_close(plutogfx_path_t* path);
void plutogfx_path_get_current_point(const plutogfx_path_t* path, float* x, float* y);
void plutogfx_path_reserve(plutogfx_path_t* path, int count);
void plutogfx_path_reset(plutogfx_path_t* path);
void plutogfx_path_add_rect(plutogfx_path_t* path, float x, float y, float w, float h);
void plutogfx_path_add_round_rect(plutogfx_path_t* path, float x, float y, float w, float h, float rx, float ry);
void plutogfx_path_add_ellipse(plutogfx_path_t* path, float cx, float cy, float rx, float ry);
void plutogfx_path_add_circle(plutogfx_path_t* path, float cx, float cy, float r);
void plutogfx_path_add_path(plutogfx_path_t* path, const plutogfx_path_t* source, const plutogfx_matrix_t* matrix);
void plutogfx_path_transform(plutogfx_path_t* path, const plutogfx_matrix_t* matrix);

typedef void (*plutogfx_path_traverse_func_t)(void* closure, plutogfx_path_command_t command, const plutogfx_point_t* points, int num_points);

void plutogfx_path_traverse(const plutogfx_path_t* path, const plutogfx_matrix_t* matrix, plutogfx_path_traverse_func_t traverse_func, void* closure);
void plutogfx_path_traverse_flatten(const plutogfx_path_t* path, const plutogfx_matrix_t* matrix, plutogfx_path_traverse_func_t traverse_func, void* closure);
void plutogfx_path_traverse_dashed(const plutogfx_path_t* path, const plutogfx_matrix_t* matrix, const float* dashes, int num_dashes, float offset, plutogfx_path_traverse_func_t traverse_func, void* closure);
plutogfx_path_t* plutogfx_path_clone(const plutogfx_path_t* path, const plutogfx_matrix_t* matrix);
plutogfx_path_t* plutogfx_path_clone_flatten(const plutogfx_path_t* path, const plutogfx_matrix_t* matrix);
plutogfx_path_t* plutogfx_path_clone_dashed(const plutogfx_path_t* path, const plutogfx_matrix_t* matrix, const float* dashes, int num_dashes, float offset);
float plutogfx_path_extents(const plutogfx_path_t* path, const plutogfx_matrix_t* matrix, plutogfx_rect_t* extents, bool tight);
float plutogfx_path_length(const plutogfx_path_t* path, const plutogfx_matrix_t* matrix);

typedef enum {
    PLUTOGFX_FILTER_NEAREST,
    PLUTOGFX_FILTER_BILINEAR,
    PLUTOGFX_FILTER_GOOD
} plutogfx_filter_t;

typedef enum {
    PLUTOGFX_TILE_MODE_NONE,
    PLUTOGFX_TILE_MODE_PAD,
    PLUTOGFX_TILE_MODE_REFLECT,
    PLUTOGFX_TILE_MODE_REPEAT
} plutogfx_tile_mode_t;

typedef struct plutogfx_gradient_stop {
    float offset;
    plutogfx_color_t color;
} plutogfx_gradient_stop_t;

typedef enum {
    PLUTOGFX_PAINT_TYPE_COLOR,
    PLUTOGFX_PAINT_TYPE_LINEAR_GRADIENT,
    PLUTOGFX_PAINT_TYPE_RADIAL_GRADIENT,
    PLUTOGFX_PAINT_TYPE_IMAGE,
    PLUTOGFX_PAINT_TYPE_PICTURE
} plutogfx_paint_type_t;

typedef struct plutogfx_image plutogfx_image_t;
typedef struct plutogfx_picture plutogfx_picture_t;

typedef struct plutogfx_paint plutogfx_paint_t;

plutogfx_paint_t* plutogfx_paint_create_color(const plutogfx_color_t* color);

plutogfx_paint_t* plutogfx_paint_create_linear_gradient(float x1, float y1, float x2, float y2,
    const plutogfx_gradient_stop_t* stops, int nstops, plutogfx_tile_mode_t tile_mode, const plutogfx_matrix_t* matrix);
plutogfx_paint_t* plutogfx_paint_create_radial_gradient(float cx, float cy, float cr, float fx, float fy, float fr,
    const plutogfx_gradient_stop_t* stops, int nstops, plutogfx_tile_mode_t tile_mode, const plutogfx_matrix_t* matrix);
plutogfx_paint_t* plutogfx_paint_create_for_image(plutogfx_image_t* image, plutogfx_filter_t filter,
    plutogfx_tile_mode_t tile_mode, const plutogfx_matrix_t* matrix);
plutogfx_paint_t* plutogfx_paint_create_for_picture(plutogfx_picture_t* picture,
    plutogfx_tile_mode_t tile_mode, const plutogfx_matrix_t* matrix);

plutogfx_paint_type_t plutogfx_paint_get_type(const plutogfx_paint_t* paint);

plutogfx_paint_t* plutogfx_paint_reference(plutogfx_paint_t* paint);
int plutogfx_paint_get_reference_count(const plutogfx_paint_t* paint);
void plutogfx_paint_destroy(plutogfx_paint_t* paint);

typedef enum plutogfx_canvas_type {
    PLUTOGFX_CANVAS_TYPE_IMAGE,
    PLUTOGFX_CANVAS_TYPE_PDF,
    PLUTOGFX_CANVAS_TYPE_RECORDING
} plutogfx_canvas_type_t;

typedef struct plutogfx_canvas plutogfx_canvas_t;

plutogfx_canvas_type_t plutogfx_canvas_get_type(const plutogfx_canvas_t* canvas);

plutogfx_canvas_t* plutogfx_canvas_reference(plutogfx_canvas_t* canvas);
int plutogfx_canvas_get_reference_count(const plutogfx_canvas_t* canvas);
void plutogfx_canvas_destroy(plutogfx_canvas_t* canvas);

void plutogfx_canvas_translate(plutogfx_canvas_t* canvas, float tx, float ty);
void plutogfx_canvas_scale(plutogfx_canvas_t* canvas, float sx, float sy);
void plutogfx_canvas_rotate(plutogfx_canvas_t* canvas, float angle);
void plutogfx_canvas_transform(plutogfx_canvas_t* canvas, const plutogfx_matrix_t* matrix);

void plutogfx_canvas_set_matrix(plutogfx_canvas_t* canvas, const plutogfx_matrix_t* matrix);
void plutogfx_canvas_get_matrix(const plutogfx_canvas_t* canvas, plutogfx_matrix_t* matrix);

void plutogfx_canvas_reset_matrix(plutogfx_canvas_t* canvas);

void plutogfx_canvas_save(plutogfx_canvas_t* canvas);
void plutogfx_canvas_restore(plutogfx_canvas_t* canvas);

typedef enum plutogfx_blend_mode {
    PLUTOGFX_BLEND_MODE_NORMAL,
    PLUTOGFX_BLEND_MODE_MULTIPLY,
    PLUTOGFX_BLEND_MODE_SCREEN,
    PLUTOGFX_BLEND_MODE_OVERLAY,
    PLUTOGFX_BLEND_MODE_DARKEN,
    PLUTOGFX_BLEND_MODE_LIGHTEN,
    PLUTOGFX_BLEND_MODE_COLOR_DODGE,
    PLUTOGFX_BLEND_MODE_COLOR_BURN,
    PLUTOGFX_BLEND_MODE_HARD_LIGHT,
    PLUTOGFX_BLEND_MODE_SOFT_LIGHT,
    PLUTOGFX_BLEND_MODE_DIFFERENCE,
    PLUTOGFX_BLEND_MODE_EXCLUSION,
    PLUTOGFX_BLEND_MODE_HUE,
    PLUTOGFX_BLEND_MODE_SATURATION,
    PLUTOGFX_BLEND_MODE_COLOR,
    PLUTOGFX_BLEND_MODE_LUMINOSITY
} plutogfx_blend_mode_t;

typedef enum plutogfx_mask_type {
    PLUTOGFX_MASK_TYPE_ALPHA,
    PLUTOGFX_MASK_TYPE_LUMINANCE
} plutogfx_mask_type_t;

typedef struct plutogfx_layer {
    float opacity;
    plutogfx_blend_mode_t blend_mode;
    plutogfx_picture_t* mask;
    plutogfx_mask_type_t mask_type;
    const plutogfx_rect_t* extents;
} plutogfx_layer_t;

void plutogfx_canvas_push_layer(plutogfx_canvas_t* canvas, const plutogfx_layer_t* layer);
void plutogfx_canvas_pop_layer(plutogfx_canvas_t* canvas);

typedef enum plutogfx_fill_rule {
    PLUTOGFX_FILL_RULE_NON_ZERO,
    PLUTOGFX_FILL_RULE_EVEN_ODD
} plutogfx_fill_rule_t;

void plutogfx_canvas_clip_path(plutogfx_canvas_t* canvas, const plutogfx_path_t* path, plutogfx_fill_rule_t clip_rule);
void plutogfx_canvas_get_clip_extents(const plutogfx_canvas_t* canvas, plutogfx_rect_t* extents);

typedef enum plutogfx_line_cap {
    PLUTOGFX_LINE_CAP_BUTT,
    PLUTOGFX_LINE_CAP_ROUND,
    PLUTOGFX_LINE_CAP_SQUARE
} plutogfx_line_cap_t;

typedef enum plutogfx_line_join {
    PLUTOGFX_LINE_JOIN_MITER,
    PLUTOGFX_LINE_JOIN_ROUND,
    PLUTOGFX_LINE_JOIN_BEVEL
} plutogfx_line_join_t;

typedef struct plutogfx_stroke {
    float width;
    plutogfx_line_cap_t cap;
    plutogfx_line_join_t join;
    float miter_limit;
    const float* dashes;
    int num_dashes;
    float dash_offset;
} plutogfx_stroke_t;

void plutogfx_canvas_fill_path(plutogfx_canvas_t* canvas, const plutogfx_path_t* path, plutogfx_fill_rule_t fill_rule, plutogfx_paint_t* paint);
void plutogfx_canvas_stroke_path(plutogfx_canvas_t* canvas, const plutogfx_path_t* path, const plutogfx_stroke_t* stroke, plutogfx_paint_t* paint);

typedef struct plutogfx_font plutogfx_font_t;

typedef struct {
    uint32_t index, cluster;
    float x, y;
} plutogfx_glyph_t;

typedef struct {
    plutogfx_font_t* font;
    const uint16_t* text;
    int text_length;
    const plutogfx_glyph_t* glyphs;
    int num_glyphs;
} plutogfx_glyph_run_t;

void plutogfx_canvas_fill_glyphs(plutogfx_canvas_t* canvas, const plutogfx_glyph_run_t* run, plutogfx_paint_t* paint);
void plutogfx_canvas_stroke_glyphs(plutogfx_canvas_t* canvas, const plutogfx_glyph_run_t* run, const plutogfx_stroke_t* stroke, plutogfx_paint_t* paint);

void plutogfx_canvas_add_link(plutogfx_canvas_t* canvas, const char* url, const plutogfx_rect_t* extents);
void plutogfx_canvas_add_dest(plutogfx_canvas_t* canvas, const char* name, const plutogfx_point_t* location);

#ifdef __cplusplus
}
#endif

#endif /* PLUTOGFX_H */
