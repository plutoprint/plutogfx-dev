#include "plutogfx-private.h"

#include <math.h>

void plutogfx_matrix_init(plutogfx_matrix_t* matrix, float a, float b, float c, float d, float e, float f)
{
    matrix->a = a; matrix->b = b;
    matrix->c = c; matrix->d = d;
    matrix->e = e; matrix->f = f;
}

void plutogfx_matrix_init_identity(plutogfx_matrix_t* matrix)
{
    plutogfx_matrix_init(matrix, 1, 0, 0, 1, 0, 0);
}

void plutogfx_matrix_init_translate(plutogfx_matrix_t* matrix, float tx, float ty)
{
    plutogfx_matrix_init(matrix, 1, 0, 0, 1, tx, ty);
}

void plutogfx_matrix_init_scale(plutogfx_matrix_t* matrix, float sx, float sy)
{
    plutogfx_matrix_init(matrix, sx, 0, 0, sy, 0, 0);
}

void plutogfx_matrix_init_rotate(plutogfx_matrix_t* matrix, float radians)
{
    float c = cosf(radians);
    float s = sinf(radians);
    plutogfx_matrix_init(matrix, c, s, -s, c, 0, 0);
}

void plutogfx_matrix_init_shear(plutogfx_matrix_t* matrix, float shx, float shy)
{
    plutogfx_matrix_init(matrix, 1, tanf(shy), tanf(shx), 1, 0, 0);
}

void plutogfx_matrix_translate(plutogfx_matrix_t* matrix, float tx, float ty)
{
    plutogfx_matrix_t m;
    plutogfx_matrix_init_translate(&m, tx, ty);
    plutogfx_matrix_multiply(matrix, &m, matrix);
}

void plutogfx_matrix_scale(plutogfx_matrix_t* matrix, float sx, float sy)
{
    plutogfx_matrix_t m;
    plutogfx_matrix_init_scale(&m, sx, sy);
    plutogfx_matrix_multiply(matrix, &m, matrix);
}

void plutogfx_matrix_rotate(plutogfx_matrix_t* matrix, float radians)
{
    plutogfx_matrix_t m;
    plutogfx_matrix_init_rotate(&m, radians);
    plutogfx_matrix_multiply(matrix, &m, matrix);
}

void plutogfx_matrix_shear(plutogfx_matrix_t* matrix, float shx, float shy)
{
    plutogfx_matrix_t m;
    plutogfx_matrix_init_shear(&m, shx, shy);
    plutogfx_matrix_multiply(matrix, &m, matrix);
}

void plutogfx_matrix_multiply(plutogfx_matrix_t* matrix, const plutogfx_matrix_t* left, const plutogfx_matrix_t* right)
{
    float a = left->a * right->a + left->b * right->c;
    float b = left->a * right->b + left->b * right->d;
    float c = left->c * right->a + left->d * right->c;
    float d = left->c * right->b + left->d * right->d;
    float e = left->e * right->a + left->f * right->c + right->e;
    float f = left->e * right->b + left->f * right->d + right->f;
    plutogfx_matrix_init(matrix, a, b, c, d, e, f);
}

bool plutogfx_matrix_invert(const plutogfx_matrix_t* matrix, plutogfx_matrix_t* inverse)
{
    double det = (double)matrix->a * matrix->d - (double)matrix->b * matrix->c;
    if(!isnormal(det))
        return false;
    if(inverse) {
        double inv_det = 1.0 / det;
        float a = (float)(matrix->a * inv_det);
        float b = (float)(matrix->b * inv_det);
        float c = (float)(matrix->c * inv_det);
        float d = (float)(matrix->d * inv_det);
        float e = (float)(((double)matrix->c * matrix->f - (double)matrix->d * matrix->e) * inv_det);
        float f = (float)(((double)matrix->b * matrix->e - (double)matrix->a * matrix->f) * inv_det);
        plutogfx_matrix_init(inverse, d, -b, -c, a, e, f);
    }

    return true;
}

void plutogfx_matrix_map(const plutogfx_matrix_t* matrix, float x, float y, float* xx, float* yy)
{
    *xx = x * matrix->a + y * matrix->c + matrix->e;
    *yy = x * matrix->b + y * matrix->d + matrix->f;
}

void plutogfx_matrix_map_point(const plutogfx_matrix_t* matrix, const plutogfx_point_t* src, plutogfx_point_t* dst)
{
    plutogfx_matrix_map(matrix, src->x, src->y, &dst->x, &dst->y);
}

void plutogfx_matrix_map_points(const plutogfx_matrix_t* matrix, const plutogfx_point_t* src, plutogfx_point_t* dst, int count)
{
    for(int i = 0; i < count; ++i) {
        plutogfx_matrix_map_point(matrix, &src[i], &dst[i]);
    }
}

void plutogfx_matrix_map_rect(const plutogfx_matrix_t* matrix, const plutogfx_rect_t* src, plutogfx_rect_t* dst)
{
    plutogfx_point_t p[4];
    p[0].x = src->x;
    p[0].y = src->y;
    p[1].x = src->x + src->w;
    p[1].y = src->y;
    p[2].x = src->x + src->w;
    p[2].y = src->y + src->h;
    p[3].x = src->x;
    p[3].y = src->y + src->h;
    plutogfx_matrix_map_points(matrix, p, p, 4);

    float l = p[0].x;
    float t = p[0].y;
    float r = p[0].x;
    float b = p[0].y;

    for(int i = 1; i < 4; i++) {
        if(p[i].x < l) l = p[i].x;
        if(p[i].x > r) r = p[i].x;
        if(p[i].y < t) t = p[i].y;
        if(p[i].y > b) b = p[i].y;
    }

    dst->x = l;
    dst->y = t;
    dst->w = r - l;
    dst->h = b - t;
}
