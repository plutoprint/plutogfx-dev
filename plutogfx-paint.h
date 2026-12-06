#ifndef PLUTOGFX_PAINT_H
#define PLUTOGFX_PAINT_H

#include "plutogfx.h"
#include "plutogfx-ref-count.h"

struct _plutogfx_paint {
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

#endif // PLUTOGFX_PAINT_H
