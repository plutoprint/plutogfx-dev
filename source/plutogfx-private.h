#ifndef PLUTOGFX_PRIVATE_H
#define PLUTOGFX_PRIVATE_H

#include "plutogfx.h"
#include "plutogfx-array.h"

#if defined(_MSC_VER)
#define PLUTOGFX_THREAD_LOCAL __declspec(thread)
#else
#define PLUTOGFX_THREAD_LOCAL __thread
#endif

typedef int plutogfx_ref_count_t;

#define plutogfx_init_reference(ob) ((ob)->ref_count = 1)
#define plutogfx_increment_reference(ob) (void)(ob && ++(ob)->ref_count)
#define plutogfx_destroy_reference(ob) (ob && --(ob)->ref_count == 0)
#define plutogfx_get_reference_count(ob) ((ob) ? (ob)->ref_count : 0)

struct plutogfx_paint {
    plutogfx_ref_count_t ref_count;
    plutogfx_paint_type_t type;
};

typedef struct {
    plutogfx_paint_t base;
    plutogfx_color_t color;
} plutogfx_solid_paint_t;

typedef struct {
    plutogfx_paint_t base;
    float values[6];
    plutogfx_gradient_stop_t* stops;
    int nstops;
    plutogfx_tile_mode_t tile_mode;
    plutogfx_matrix_t matrix;
} plutogfx_gradient_paint_t;

typedef struct {
    plutogfx_paint_t base;
    plutogfx_image_t* image;
    plutogfx_filter_t filter;
    plutogfx_tile_mode_t tile_mode;
    plutogfx_matrix_t matrix;
} plutogfx_image_paint_t;

typedef struct {
    plutogfx_paint_t base;
    plutogfx_picture_t* picture;
    plutogfx_tile_mode_t tile_mode;
    plutogfx_matrix_t matrix;
} plutogfx_picture_paint_t;

PLUTOGFX_ARRAY_TYPEDEF(plutogfx_path_element_t, plutogfx_path_element_array_t);

struct plutogfx_path {
    plutogfx_ref_count_t ref_count;
    int num_points;
    int num_contours;
    int num_curves;
    plutogfx_point_t start_point;
    plutogfx_path_element_array_t elements;
};

#endif /* PLUTOGFX_PRIVATE_H */
