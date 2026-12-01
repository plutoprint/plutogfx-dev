/*
 * plutogfx: 2D graphics library for plutobook
 *
 * Draft canvas API, v0 (design only, not implemented).
 *
 * Design rules:
 *  - Pure C99, opaque types, plutogfx_ prefix.
 *  - The canvas keeps only transform, clip and layer state. Paint, stroke
 *    and fill rule are passed per draw call (no cairo-style current source).
 *  - One canvas type, several backends: image (raster, pixman), pdf, and
 *    recording (display list producing a plutogfx_picture_t).
 *  - Heap objects are reference counted: *_reference / *_destroy.
 *  - Errors: functions that can fail return false or NULL and set a
 *    thread-local message, read with plutogfx_get_error_message(). Draw
 *    calls return void; a canvas remembers its first failure, ignores
 *    further drawing, and plutogfx_canvas_finish() returns false with that
 *    message.
 *  - Coordinates are float, in user space. PDF user space unit is 1pt.
 */

#ifndef PLUTOGFX_H
#define PLUTOGFX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#if defined(PLUTOGFX_BUILD_STATIC)
#define PLUTOGFX_API
#elif defined(_WIN32)
#if defined(PLUTOGFX_BUILD)
#define PLUTOGFX_API __declspec(dllexport)
#else
#define PLUTOGFX_API __declspec(dllimport)
#endif
#else
#define PLUTOGFX_API __attribute__((visibility("default")))
#endif

#ifdef __cplusplus
extern "C" {
#endif

#define PLUTOGFX_VERSION_MAJOR 0
#define PLUTOGFX_VERSION_MINOR 1
#define PLUTOGFX_VERSION_MICRO 0

PLUTOGFX_API int plutogfx_version(void);
PLUTOGFX_API const char* plutogfx_version_string(void);

/* ------------------------------------------------------------------ */
/* Opaque types                                                        */
/* ------------------------------------------------------------------ */

typedef struct plutogfx_canvas plutogfx_canvas_t;
typedef struct plutogfx_path plutogfx_path_t;
typedef struct plutogfx_shader plutogfx_shader_t;
typedef struct plutogfx_image plutogfx_image_t;
typedef struct plutogfx_picture plutogfx_picture_t;
typedef struct plutogfx_font_face plutogfx_font_face_t;
typedef struct plutogfx_font plutogfx_font_t;

/* ------------------------------------------------------------------ */
/* Errors                                                              */
/* ------------------------------------------------------------------ */

#if defined(__GNUC__)
#define PLUTOGFX_PRINTF_FORMAT(fmt, args) __attribute__((format(printf, fmt, args)))
#else
#define PLUTOGFX_PRINTF_FORMAT(fmt, args)
#endif

/*
 * The error message is thread-local and only meaningful right after a call
 * reports failure; successful calls do not clear it. Callbacks such as
 * plutogfx_write_func_t may set it before returning false.
 */
PLUTOGFX_API void plutogfx_set_error_message(const char* format, ...) PLUTOGFX_PRINTF_FORMAT(1, 2);
PLUTOGFX_API const char* plutogfx_get_error_message(void);
PLUTOGFX_API void plutogfx_clear_error_message(void);

typedef bool (*plutogfx_write_func_t)(void* closure, const void* data, size_t length);
typedef void (*plutogfx_destroy_func_t)(void* closure);

/* ------------------------------------------------------------------ */
/* Basic value types                                                   */
/* ------------------------------------------------------------------ */

typedef struct plutogfx_point {
    float x, y;
} plutogfx_point_t;

typedef struct plutogfx_rect {
    float x, y, w, h;
} plutogfx_rect_t;

/* x' = a*x + c*y + e, y' = b*x + d*y + f (same layout as cairo and PDF) */
typedef struct plutogfx_matrix {
    float a, b, c, d, e, f;
} plutogfx_matrix_t;

/* Non-premultiplied sRGB, components in 0..1 */
typedef struct plutogfx_color {
    float r, g, b, a;
} plutogfx_color_t;

PLUTOGFX_API void plutogfx_matrix_init(plutogfx_matrix_t* matrix, float a, float b, float c, float d, float e, float f);
PLUTOGFX_API void plutogfx_matrix_init_identity(plutogfx_matrix_t* matrix);
PLUTOGFX_API void plutogfx_matrix_init_translate(plutogfx_matrix_t* matrix, float tx, float ty);
PLUTOGFX_API void plutogfx_matrix_init_scale(plutogfx_matrix_t* matrix, float sx, float sy);
PLUTOGFX_API void plutogfx_matrix_init_rotate(plutogfx_matrix_t* matrix, float radians);
PLUTOGFX_API void plutogfx_matrix_multiply(plutogfx_matrix_t* result, const plutogfx_matrix_t* left, const plutogfx_matrix_t* right);
PLUTOGFX_API bool plutogfx_matrix_invert(const plutogfx_matrix_t* matrix, plutogfx_matrix_t* inverse);
PLUTOGFX_API void plutogfx_matrix_map_point(const plutogfx_matrix_t* matrix, const plutogfx_point_t* src, plutogfx_point_t* dst);
PLUTOGFX_API void plutogfx_matrix_map_rect(const plutogfx_matrix_t* matrix, const plutogfx_rect_t* src, plutogfx_rect_t* dst);

/* ------------------------------------------------------------------ */
/* Enums                                                               */
/* ------------------------------------------------------------------ */

typedef enum plutogfx_fill_rule {
    PLUTOGFX_FILL_RULE_NON_ZERO,
    PLUTOGFX_FILL_RULE_EVEN_ODD
} plutogfx_fill_rule_t;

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

/* The 16 CSS / PDF blend modes. Used on layers only. */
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

typedef enum plutogfx_extend {
    PLUTOGFX_EXTEND_NONE,
    PLUTOGFX_EXTEND_PAD,
    PLUTOGFX_EXTEND_REPEAT,
    PLUTOGFX_EXTEND_REFLECT
} plutogfx_extend_t;

typedef enum plutogfx_filter {
    PLUTOGFX_FILTER_NEAREST,
    PLUTOGFX_FILTER_BILINEAR,
    PLUTOGFX_FILTER_GOOD           /* bilinear, box filtered when downscaling */
} plutogfx_filter_t;

/* Byte layouts match cairo and pixman so existing callers keep working. */
typedef enum plutogfx_format {
    PLUTOGFX_FORMAT_INVALID = -1,
    PLUTOGFX_FORMAT_ARGB32 = 0,    /* premultiplied, native-endian 32-bit words */
    PLUTOGFX_FORMAT_RGB24 = 1      /* xRGB, native-endian 32-bit words */
} plutogfx_format_t;

typedef enum plutogfx_mask_type {
    PLUTOGFX_MASK_TYPE_ALPHA,
    PLUTOGFX_MASK_TYPE_LUMINANCE
} plutogfx_mask_type_t;

/* ------------------------------------------------------------------ */
/* Path                                                                */
/* ------------------------------------------------------------------ */

PLUTOGFX_API plutogfx_path_t* plutogfx_path_create(void);
PLUTOGFX_API plutogfx_path_t* plutogfx_path_reference(plutogfx_path_t* path);
PLUTOGFX_API void plutogfx_path_destroy(plutogfx_path_t* path);
PLUTOGFX_API void plutogfx_path_reset(plutogfx_path_t* path);

PLUTOGFX_API void plutogfx_path_move_to(plutogfx_path_t* path, float x, float y);
PLUTOGFX_API void plutogfx_path_line_to(plutogfx_path_t* path, float x, float y);
PLUTOGFX_API void plutogfx_path_quad_to(plutogfx_path_t* path, float x1, float y1, float x2, float y2);
PLUTOGFX_API void plutogfx_path_cubic_to(plutogfx_path_t* path, float x1, float y1, float x2, float y2, float x3, float y3);
PLUTOGFX_API void plutogfx_path_arc_to(plutogfx_path_t* path, float rx, float ry, float angle, bool large_arc, bool sweep, float x, float y);
PLUTOGFX_API void plutogfx_path_close(plutogfx_path_t* path);

PLUTOGFX_API void plutogfx_path_add_rect(plutogfx_path_t* path, float x, float y, float w, float h);
PLUTOGFX_API void plutogfx_path_add_round_rect(plutogfx_path_t* path, float x, float y, float w, float h, const plutogfx_point_t radii[4]);
PLUTOGFX_API void plutogfx_path_add_ellipse(plutogfx_path_t* path, float cx, float cy, float rx, float ry);
PLUTOGFX_API void plutogfx_path_add_path(plutogfx_path_t* path, const plutogfx_path_t* source, const plutogfx_matrix_t* matrix);

PLUTOGFX_API bool plutogfx_path_is_empty(const plutogfx_path_t* path);
PLUTOGFX_API void plutogfx_path_get_bounds(const plutogfx_path_t* path, plutogfx_rect_t* bounds);

/* ------------------------------------------------------------------ */
/* Shaders: gradients and patterns                                     */
/* ------------------------------------------------------------------ */

PLUTOGFX_API plutogfx_shader_t* plutogfx_shader_create_linear(float x1, float y1, float x2, float y2);
/* Two-point conical: focal circle (fx, fy, fr) to end circle (cx, cy, r). Covers SVG fx/fy/fr. */
PLUTOGFX_API plutogfx_shader_t* plutogfx_shader_create_radial(float fx, float fy, float fr, float cx, float cy, float r);
PLUTOGFX_API void plutogfx_shader_add_color_stop(plutogfx_shader_t* shader, float offset, const plutogfx_color_t* color);

PLUTOGFX_API plutogfx_shader_t* plutogfx_shader_create_for_image(plutogfx_image_t* image);
/* Tiles are drawn from the picture's bounds. Stays vector in PDF (tiling pattern). */
PLUTOGFX_API plutogfx_shader_t* plutogfx_shader_create_for_picture(plutogfx_picture_t* picture);

PLUTOGFX_API void plutogfx_shader_set_extend(plutogfx_shader_t* shader, plutogfx_extend_t extend);
PLUTOGFX_API void plutogfx_shader_set_filter(plutogfx_shader_t* shader, plutogfx_filter_t filter);
/* Maps shader space to user space (the inverse of cairo_pattern_set_matrix). */
PLUTOGFX_API void plutogfx_shader_set_matrix(plutogfx_shader_t* shader, const plutogfx_matrix_t* matrix);

PLUTOGFX_API plutogfx_shader_t* plutogfx_shader_reference(plutogfx_shader_t* shader);
PLUTOGFX_API void plutogfx_shader_destroy(plutogfx_shader_t* shader);

/* ------------------------------------------------------------------ */
/* Paint and stroke: plain structs passed by pointer, no allocation    */
/* ------------------------------------------------------------------ */

/*
 * When shader is NULL the paint is the solid color.
 * When shader is set only color.a is used, as an opacity on the shader.
 */
typedef struct plutogfx_paint {
    plutogfx_color_t color;
    plutogfx_shader_t* shader;
} plutogfx_paint_t;

#define PLUTOGFX_PAINT_RGBA(r, g, b, a) ((plutogfx_paint_t){{(r), (g), (b), (a)}, NULL})

typedef struct plutogfx_stroke {
    float width;
    plutogfx_line_cap_t cap;
    plutogfx_line_join_t join;
    float miter_limit;             /* default 4 for CSS/SVG, cairo default is 10 */
    const float* dashes;           /* NULL or num_dashes entries, borrowed for the call */
    int num_dashes;
    float dash_offset;
} plutogfx_stroke_t;

PLUTOGFX_API void plutogfx_stroke_init(plutogfx_stroke_t* stroke);

/* ------------------------------------------------------------------ */
/* Images (pixel buffers, backed by pixman)                            */
/* ------------------------------------------------------------------ */

PLUTOGFX_API plutogfx_image_t* plutogfx_image_create(plutogfx_format_t format, int width, int height);
PLUTOGFX_API plutogfx_image_t* plutogfx_image_create_for_data(unsigned char* data, plutogfx_format_t format, int width, int height, int stride,
                                                              plutogfx_destroy_func_t destroy_func, void* closure);
PLUTOGFX_API int plutogfx_format_stride_for_width(plutogfx_format_t format, int width);

PLUTOGFX_API plutogfx_image_t* plutogfx_image_load_png(const void* data, size_t length);
/* Decodes with libjpeg and keeps the original bytes so the PDF backend embeds them as DCT. */
PLUTOGFX_API plutogfx_image_t* plutogfx_image_load_jpeg(const void* data, size_t length);

PLUTOGFX_API unsigned char* plutogfx_image_get_data(const plutogfx_image_t* image);
PLUTOGFX_API plutogfx_format_t plutogfx_image_get_format(const plutogfx_image_t* image);
PLUTOGFX_API int plutogfx_image_get_width(const plutogfx_image_t* image);
PLUTOGFX_API int plutogfx_image_get_height(const plutogfx_image_t* image);
PLUTOGFX_API int plutogfx_image_get_stride(const plutogfx_image_t* image);
/* Call after writing pixels directly, drops cached encodings (PDF, JPEG bytes). */
PLUTOGFX_API void plutogfx_image_mark_dirty(plutogfx_image_t* image);

PLUTOGFX_API bool plutogfx_image_write_to_png(const plutogfx_image_t* image, const char* filename);
PLUTOGFX_API bool plutogfx_image_write_to_png_stream(const plutogfx_image_t* image, plutogfx_write_func_t write_func, void* closure);

PLUTOGFX_API plutogfx_image_t* plutogfx_image_reference(plutogfx_image_t* image);
PLUTOGFX_API void plutogfx_image_destroy(plutogfx_image_t* image);

/* ------------------------------------------------------------------ */
/* Fonts (FreeType based)                                              */
/* ------------------------------------------------------------------ */

/* face_index as in FT_New_Memory_Face. The data must stay alive until destroy_func runs. */
PLUTOGFX_API plutogfx_font_face_t* plutogfx_font_face_create_for_data(const void* data, size_t length, int face_index,
                                                                      plutogfx_destroy_func_t destroy_func, void* closure);
PLUTOGFX_API plutogfx_font_face_t* plutogfx_font_face_reference(plutogfx_font_face_t* face);
PLUTOGFX_API void plutogfx_font_face_destroy(plutogfx_font_face_t* face);

typedef struct plutogfx_font_variation {
    uint32_t tag;                  /* e.g. 'wght' */
    float value;
} plutogfx_font_variation_t;

typedef struct plutogfx_font_extents {
    float ascent, descent, line_gap;
} plutogfx_font_extents_t;

typedef struct plutogfx_glyph_extents {
    float x_bearing, y_bearing, width, height, x_advance, y_advance;
} plutogfx_glyph_extents_t;

/* Unhinted outlines and metrics. size is the em size in user units. */
PLUTOGFX_API plutogfx_font_t* plutogfx_font_create(plutogfx_font_face_t* face, float size,
                                                   const plutogfx_font_variation_t* variations, int num_variations);
PLUTOGFX_API void plutogfx_font_get_extents(const plutogfx_font_t* font, plutogfx_font_extents_t* extents);
PLUTOGFX_API void plutogfx_font_get_glyph_extents(const plutogfx_font_t* font, uint32_t glyph, plutogfx_glyph_extents_t* extents);
PLUTOGFX_API plutogfx_font_t* plutogfx_font_reference(plutogfx_font_t* font);
PLUTOGFX_API void plutogfx_font_destroy(plutogfx_font_t* font);

typedef struct plutogfx_glyph {
    uint32_t index;
    float x, y;                    /* origin in user space */
} plutogfx_glyph_t;

/* num_bytes of utf8 map to num_glyphs glyphs, like cairo_text_cluster_t. */
typedef struct plutogfx_text_cluster {
    int num_bytes;
    int num_glyphs;
} plutogfx_text_cluster_t;

/*
 * A shaped run in one font. utf8 and clusters are optional; when given the
 * PDF backend uses them for ActualText / ToUnicode so ligatures copy correctly.
 */
typedef struct plutogfx_glyph_run {
    plutogfx_font_t* font;
    const plutogfx_glyph_t* glyphs;
    int num_glyphs;
    const char* utf8;
    int utf8_length;
    const plutogfx_text_cluster_t* clusters;
    int num_clusters;
} plutogfx_glyph_run_t;

/* Append glyph outlines to path, with the glyph origin at (x, y). Existing contents are kept. */
PLUTOGFX_API void plutogfx_path_add_glyph(plutogfx_path_t* path, const plutogfx_font_t* font, uint32_t glyph, float x, float y);
PLUTOGFX_API void plutogfx_path_add_glyph_run(plutogfx_path_t* path, const plutogfx_glyph_run_t* run);

/* ------------------------------------------------------------------ */
/* Canvas creation                                                     */
/* ------------------------------------------------------------------ */

typedef enum plutogfx_canvas_type {
    PLUTOGFX_CANVAS_TYPE_IMAGE,
    PLUTOGFX_CANVAS_TYPE_PDF,
    PLUTOGFX_CANVAS_TYPE_RECORDING
} plutogfx_canvas_type_t;

/* Raster canvas drawing into an image. Takes a reference to image. */
PLUTOGFX_API plutogfx_canvas_t* plutogfx_image_canvas_create(plutogfx_image_t* image);
PLUTOGFX_API plutogfx_image_t* plutogfx_image_canvas_get_image(const plutogfx_canvas_t* canvas);

PLUTOGFX_API plutogfx_canvas_t* plutogfx_pdf_canvas_create(const char* filename);
PLUTOGFX_API plutogfx_canvas_t* plutogfx_pdf_canvas_create_for_stream(plutogfx_write_func_t write_func, void* closure);

/* bounds may be NULL for unbounded. */
PLUTOGFX_API plutogfx_canvas_t* plutogfx_recording_canvas_create(const plutogfx_rect_t* bounds);
/* Snapshot of everything recorded so far. Recording can continue afterwards. */
PLUTOGFX_API plutogfx_picture_t* plutogfx_recording_canvas_get_picture(plutogfx_canvas_t* canvas);

PLUTOGFX_API plutogfx_canvas_t* plutogfx_canvas_reference(plutogfx_canvas_t* canvas);
PLUTOGFX_API void plutogfx_canvas_destroy(plutogfx_canvas_t* canvas);
PLUTOGFX_API plutogfx_canvas_type_t plutogfx_canvas_get_type(const plutogfx_canvas_t* canvas);
/*
 * Flushes all output (writes the PDF trailer). Returns false if this or any
 * earlier call on the canvas failed, with the first error as the message.
 * Drawing after finish is ignored.
 */
PLUTOGFX_API bool plutogfx_canvas_finish(plutogfx_canvas_t* canvas);

/* ------------------------------------------------------------------ */
/* State: transform and clip                                           */
/* ------------------------------------------------------------------ */

PLUTOGFX_API void plutogfx_canvas_save(plutogfx_canvas_t* canvas);
PLUTOGFX_API void plutogfx_canvas_restore(plutogfx_canvas_t* canvas);

PLUTOGFX_API void plutogfx_canvas_translate(plutogfx_canvas_t* canvas, float tx, float ty);
PLUTOGFX_API void plutogfx_canvas_scale(plutogfx_canvas_t* canvas, float sx, float sy);
PLUTOGFX_API void plutogfx_canvas_rotate(plutogfx_canvas_t* canvas, float radians);
PLUTOGFX_API void plutogfx_canvas_transform(plutogfx_canvas_t* canvas, const plutogfx_matrix_t* matrix);
PLUTOGFX_API void plutogfx_canvas_set_matrix(plutogfx_canvas_t* canvas, const plutogfx_matrix_t* matrix);
PLUTOGFX_API void plutogfx_canvas_reset_matrix(plutogfx_canvas_t* canvas);
PLUTOGFX_API void plutogfx_canvas_get_matrix(const plutogfx_canvas_t* canvas, plutogfx_matrix_t* matrix);

/* Clips only intersect. Use save/restore to undo. Always antialiased. */
PLUTOGFX_API void plutogfx_canvas_clip_rect(plutogfx_canvas_t* canvas, const plutogfx_rect_t* rect);
PLUTOGFX_API void plutogfx_canvas_clip_path(plutogfx_canvas_t* canvas, const plutogfx_path_t* path, plutogfx_fill_rule_t fill_rule);
/* Clip bounds in user space. Returns false when the clip is empty. */
PLUTOGFX_API bool plutogfx_canvas_get_clip_bounds(const plutogfx_canvas_t* canvas, plutogfx_rect_t* bounds);

/* ------------------------------------------------------------------ */
/* Layers: opacity, blend modes, masks                                 */
/* ------------------------------------------------------------------ */

/*
 * push_layer implies save, pop_layer implies the matching restore. The layer
 * is composited onto its parent at pop with opacity, blend_mode and mask.
 * In PDF a layer becomes a transparency group form XObject; the mask becomes
 * an SMask (alpha or luminosity).
 */
typedef struct plutogfx_layer {
    float opacity;
    plutogfx_blend_mode_t blend_mode;
    plutogfx_picture_t* mask;          /* optional, drawn in the user space at push time */
    plutogfx_mask_type_t mask_type;
    const plutogfx_rect_t* bounds;     /* optional hint in user space, limits the offscreen size */
} plutogfx_layer_t;

PLUTOGFX_API void plutogfx_layer_init(plutogfx_layer_t* layer);
PLUTOGFX_API void plutogfx_canvas_push_layer(plutogfx_canvas_t* canvas, const plutogfx_layer_t* layer);
PLUTOGFX_API void plutogfx_canvas_pop_layer(plutogfx_canvas_t* canvas);

/* ------------------------------------------------------------------ */
/* Drawing                                                             */
/* ------------------------------------------------------------------ */

/* Replaces pixels inside the clip with color (cairo OPERATOR_SOURCE). */
PLUTOGFX_API void plutogfx_canvas_clear(plutogfx_canvas_t* canvas, const plutogfx_color_t* color);

/* Fills the whole clip area. */
PLUTOGFX_API void plutogfx_canvas_fill_all(plutogfx_canvas_t* canvas, const plutogfx_paint_t* paint);
PLUTOGFX_API void plutogfx_canvas_fill_rect(plutogfx_canvas_t* canvas, const plutogfx_rect_t* rect, const plutogfx_paint_t* paint);
PLUTOGFX_API void plutogfx_canvas_fill_path(plutogfx_canvas_t* canvas, const plutogfx_path_t* path,
                                            plutogfx_fill_rule_t fill_rule, const plutogfx_paint_t* paint);
PLUTOGFX_API void plutogfx_canvas_stroke_path(plutogfx_canvas_t* canvas, const plutogfx_path_t* path,
                                              const plutogfx_stroke_t* stroke, const plutogfx_paint_t* paint);

/* Text stays text in PDF: fill is render mode 0, stroke is render mode 1. */
PLUTOGFX_API void plutogfx_canvas_fill_glyphs(plutogfx_canvas_t* canvas, const plutogfx_glyph_run_t* run, const plutogfx_paint_t* paint);
PLUTOGFX_API void plutogfx_canvas_stroke_glyphs(plutogfx_canvas_t* canvas, const plutogfx_glyph_run_t* run,
                                                const plutogfx_stroke_t* stroke, const plutogfx_paint_t* paint);

/* Draws image scaled into dst. src selects a sub-rectangle in pixels, NULL for all. */
PLUTOGFX_API void plutogfx_canvas_draw_image(plutogfx_canvas_t* canvas, plutogfx_image_t* image, const plutogfx_rect_t* src,
                                             const plutogfx_rect_t* dst, plutogfx_filter_t filter, float opacity);

/* Replays a picture. In PDF it becomes a form XObject, reused when drawn again. */
PLUTOGFX_API void plutogfx_canvas_draw_picture(plutogfx_canvas_t* canvas, plutogfx_picture_t* picture, float opacity);

/* ------------------------------------------------------------------ */
/* Links and destinations (PDF only, recorded in pictures, no-op on images) */
/* ------------------------------------------------------------------ */

/*
 * url starting with '#' links to the destination named by the rest of the
 * string (percent-decoded), anything else is an external URI written as is.
 * extents and location are in user space.
 */
PLUTOGFX_API void plutogfx_canvas_add_link(plutogfx_canvas_t* canvas, const char* url, const plutogfx_rect_t* extents);
PLUTOGFX_API void plutogfx_canvas_add_dest(plutogfx_canvas_t* canvas, const char* name, const plutogfx_point_t* location);

/* ------------------------------------------------------------------ */
/* Pictures                                                            */
/* ------------------------------------------------------------------ */

PLUTOGFX_API void plutogfx_picture_get_bounds(const plutogfx_picture_t* picture, plutogfx_rect_t* bounds);
PLUTOGFX_API plutogfx_picture_t* plutogfx_picture_reference(plutogfx_picture_t* picture);
PLUTOGFX_API void plutogfx_picture_destroy(plutogfx_picture_t* picture);

/* ------------------------------------------------------------------ */
/* PDF specifics                                                       */
/* ------------------------------------------------------------------ */

typedef enum plutogfx_pdf_metadata {
    PLUTOGFX_PDF_METADATA_TITLE,
    PLUTOGFX_PDF_METADATA_AUTHOR,
    PLUTOGFX_PDF_METADATA_SUBJECT,
    PLUTOGFX_PDF_METADATA_KEYWORDS,
    PLUTOGFX_PDF_METADATA_CREATOR,
    PLUTOGFX_PDF_METADATA_PRODUCER,
    PLUTOGFX_PDF_METADATA_CREATION_DATE,   /* ISO 8601 */
    PLUTOGFX_PDF_METADATA_MODIFICATION_DATE
} plutogfx_pdf_metadata_t;

/* Page size in points. Every page is explicit: begin_page ... end_page. */
PLUTOGFX_API void plutogfx_pdf_canvas_begin_page(plutogfx_canvas_t* canvas, float width, float height);
PLUTOGFX_API void plutogfx_pdf_canvas_end_page(plutogfx_canvas_t* canvas);

PLUTOGFX_API void plutogfx_pdf_canvas_set_metadata(plutogfx_canvas_t* canvas, plutogfx_pdf_metadata_t metadata, const char* utf8);

/* Returns an outline id. parent 0 is the root. The destination may be added later. */
PLUTOGFX_API int plutogfx_pdf_canvas_add_outline(plutogfx_canvas_t* canvas, int parent, const char* title, const char* destination);

#ifdef __cplusplus
}
#endif

#endif /* PLUTOGFX_H */
