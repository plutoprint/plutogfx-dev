#include "plutogfx-path.h"
#include "plutogfx-parser-utils.h"

#include <assert.h>
#include <math.h>

void plutogfx_path_iterator_init(plutogfx_path_iterator_t* it,
    const plutogfx_path_t* path, const plutogfx_matrix_t* matrix)
{
    it->matrix = matrix;
    it->elements = path->elements.data;
    it->size = path->elements.size;
    it->index = 0;
}

bool plutogfx_path_iterator_has_next(const plutogfx_path_iterator_t* it)
{
    return it->index < it->size;
}

plutogfx_path_command_t plutogfx_path_iterator_next(plutogfx_path_iterator_t* it, plutogfx_point_t points[3])
{
    const plutogfx_path_element_t* elements = it->elements + it->index;
    switch(elements[0].header.command) {
    case PLUTOGFX_PATH_COMMAND_MOVE_TO:
    case PLUTOGFX_PATH_COMMAND_LINE_TO:
    case PLUTOGFX_PATH_COMMAND_CLOSE:
        points[0] = elements[1].point;
        if(it->matrix) plutogfx_matrix_map_points(it->matrix, points, points, 1);
        break;
    case PLUTOGFX_PATH_COMMAND_CUBIC_TO:
        points[0] = elements[1].point;
        points[1] = elements[2].point;
        points[2] = elements[3].point;
        if(it->matrix) plutogfx_matrix_map_points(it->matrix, points, points, 3);
        break;
    }

    it->index += elements[0].header.length;
    return elements[0].header.command;
}

plutogfx_path_t* plutogfx_path_create(void)
{
    plutogfx_path_t* path = malloc(sizeof(plutogfx_path_t));
    plutogfx_init_reference(path);
    path->num_points = 0;
    path->num_contours = 0;
    path->num_curves = 0;
    path->start_point = PLUTOGFX_EMPTY_POINT;
    plutogfx_array_init(&path->elements);
    return path;
}

plutogfx_path_t* plutogfx_path_reference(plutogfx_path_t* path)
{
    plutogfx_increment_reference(path);
    return path;
}

int plutogfx_path_get_reference_count(plutogfx_path_t* path)
{
    return plutogfx_get_reference_count(path);
}

void plutogfx_path_destroy(plutogfx_path_t* path)
{
    if(plutogfx_destroy_reference(path)) {
        plutogfx_array_destroy(&path->elements);
        free(path);
    }
}

int plutogfx_path_get_elements(plutogfx_path_t* path, const plutogfx_path_element_t** elements)
{
    if(elements)
        *elements = path->elements.data;
    return path->elements.size;
}

static plutogfx_path_element_t* plutogfx_path_add_command(plutogfx_path_t* path,
    plutogfx_path_command_t command, int num_points)
{
    const int length = num_points + 1;
    plutogfx_array_ensure(&path->elements, length);
    plutogfx_path_element_t* elements = plutogfx_array_end(&path->elements);
    elements->header.command = command;
    elements->header.length = length;
    path->elements.size += length;
    path->num_points += num_points;
    return elements + 1;
}

void plutogfx_path_move_to(plutogfx_path_t* path, float x, float y)
{
    plutogfx_path_element_t* elements = plutogfx_path_add_command(path, PLUTOGFX_PATH_COMMAND_MOVE_TO, 1);
    elements[0].point = PLUTOGFX_MAKE_POINT(x, y);
    path->start_point = PLUTOGFX_MAKE_POINT(x, y);
    path->num_contours += 1;
}

void plutogfx_path_line_to(plutogfx_path_t* path, float x, float y)
{
    if(path->elements.size == 0)
        plutogfx_path_move_to(path, 0, 0);
    plutogfx_path_element_t* elements = plutogfx_path_add_command(path, PLUTOGFX_PATH_COMMAND_LINE_TO, 1);
    elements[0].point = PLUTOGFX_MAKE_POINT(x, y);
}

void plutogfx_path_quad_to(plutogfx_path_t* path, float x1, float y1, float x2, float y2)
{
    float current_x, current_y;
    plutogfx_path_get_current_point(path, &current_x, &current_y);
    float cp1x = 2.f / 3.f * x1 + 1.f / 3.f * current_x;
    float cp1y = 2.f / 3.f * y1 + 1.f / 3.f * current_y;
    float cp2x = 2.f / 3.f * x1 + 1.f / 3.f * x2;
    float cp2y = 2.f / 3.f * y1 + 1.f / 3.f * y2;
    plutogfx_path_cubic_to(path, cp1x, cp1y, cp2x, cp2y, x2, y2);
}

void plutogfx_path_cubic_to(plutogfx_path_t* path, float x1, float y1, float x2, float y2, float x3, float y3)
{
    if(path->elements.size == 0)
        plutogfx_path_move_to(path, 0, 0);
    plutogfx_path_element_t* elements = plutogfx_path_add_command(path, PLUTOGFX_PATH_COMMAND_CUBIC_TO, 3);
    elements[0].point = PLUTOGFX_MAKE_POINT(x1, y1);
    elements[1].point = PLUTOGFX_MAKE_POINT(x2, y2);
    elements[2].point = PLUTOGFX_MAKE_POINT(x3, y3);
    path->num_curves += 1;
}

void plutogfx_path_arc_to(plutogfx_path_t* path, float rx, float ry, float angle,
    bool large_arc_flag, bool sweep_flag, float x, float y)
{
    float current_x, current_y;
    plutogfx_path_get_current_point(path, &current_x, &current_y);
    if(rx == 0.f || ry == 0.f || (current_x == x && current_y == y)) {
        plutogfx_path_line_to(path, x, y);
        return;
    }

    if(rx < 0.f) rx = -rx;
    if(ry < 0.f) ry = -ry;

    float dx = (current_x - x) * 0.5f;
    float dy = (current_y - y) * 0.5f;

    plutogfx_matrix_t matrix;
    plutogfx_matrix_init_rotate(&matrix, -angle);
    plutogfx_matrix_map(&matrix, dx, dy, &dx, &dy);

    float rxrx = rx * rx;
    float ryry = ry * ry;
    float dxdx = dx * dx;
    float dydy = dy * dy;
    float radius = dxdx / rxrx + dydy / ryry;
    if(radius > 1.f) {
        rx *= sqrtf(radius);
        ry *= sqrtf(radius);
    }

    plutogfx_matrix_init_scale(&matrix, 1.f / rx, 1.f / ry);
    plutogfx_matrix_rotate(&matrix, -angle);

    float x1, y1;
    float x2, y2;
    plutogfx_matrix_map(&matrix, current_x, current_y, &x1, &y1);
    plutogfx_matrix_map(&matrix, x, y, &x2, &y2);

    float dx1 = x2 - x1;
    float dy1 = y2 - y1;
    float d = dx1 * dx1 + dy1 * dy1;
    float scale_sq = 1.f / d - 0.25f;
    if(scale_sq < 0.f) scale_sq = 0.f;
    float scale = sqrtf(scale_sq);
    if(sweep_flag == large_arc_flag)
        scale = -scale;
    dx1 *= scale;
    dy1 *= scale;

    float cx1 = 0.5f * (x1 + x2) - dy1;
    float cy1 = 0.5f * (y1 + y2) + dx1;

    float th1 = atan2f(y1 - cy1, x1 - cx1);
    float th2 = atan2f(y2 - cy1, x2 - cx1);
    float th_arc = th2 - th1;
    if(th_arc < 0.f && sweep_flag)
        th_arc += PLUTOGFX_TWO_PI;
    else if(th_arc > 0.f && !sweep_flag)
        th_arc -= PLUTOGFX_TWO_PI;
    plutogfx_matrix_init_rotate(&matrix, angle);
    plutogfx_matrix_scale(&matrix, rx, ry);
    int segments = (int)(ceilf(fabsf(th_arc / (PLUTOGFX_HALF_PI + 0.001f))));
    for(int i = 0; i < segments; i++) {
        float th_start = th1 + i * th_arc / segments;
        float th_end = th1 + (i + 1) * th_arc / segments;
        float t = (8.f / 6.f) * tanf(0.25f * (th_end - th_start));

        float x3 = cosf(th_end) + cx1;
        float y3 = sinf(th_end) + cy1;

        float cp2x = x3 + t * sinf(th_end);
        float cp2y = y3 - t * cosf(th_end);

        float cp1x = cosf(th_start) - t * sinf(th_start);
        float cp1y = sinf(th_start) + t * cosf(th_start);

        cp1x += cx1;
        cp1y += cy1;

        plutogfx_matrix_map(&matrix, cp1x, cp1y, &cp1x, &cp1y);
        plutogfx_matrix_map(&matrix, cp2x, cp2y, &cp2x, &cp2y);
        plutogfx_matrix_map(&matrix, x3, y3, &x3, &y3);

        plutogfx_path_cubic_to(path, cp1x, cp1y, cp2x, cp2y, x3, y3);
    }
}

void plutogfx_path_close(plutogfx_path_t* path)
{
    if(path->elements.size == 0)
        return;
    plutogfx_path_element_t* elements = plutogfx_path_add_command(path, PLUTOGFX_PATH_COMMAND_CLOSE, 1);
    elements[0].point = path->start_point;
}

void plutogfx_path_get_current_point(const plutogfx_path_t* path, float* x, float* y)
{
    float xx = 0.f;
    float yy = 0.f;
    if(path->num_points > 0) {
        xx = path->elements.data[path->elements.size - 1].point.x;
        yy = path->elements.data[path->elements.size - 1].point.y;
    }

    if(x) *x = xx;
    if(y) *y = yy;
}

void plutogfx_path_reserve(plutogfx_path_t* path, int count)
{
    plutogfx_array_ensure(&path->elements, count);
}

void plutogfx_path_reset(plutogfx_path_t* path)
{
    plutogfx_array_clear(&path->elements);
    path->start_point = PLUTOGFX_EMPTY_POINT;
    path->num_points = 0;
    path->num_contours = 0;
    path->num_curves = 0;
}

void plutogfx_path_add_rect(plutogfx_path_t* path, float x, float y, float w, float h)
{
    plutogfx_path_reserve(path, 6 * 2);
    plutogfx_path_move_to(path, x, y);
    plutogfx_path_line_to(path, x + w, y);
    plutogfx_path_line_to(path, x + w, y + h);
    plutogfx_path_line_to(path, x, y + h);
    plutogfx_path_line_to(path, x, y);
    plutogfx_path_close(path);
}

void plutogfx_path_add_round_rect(plutogfx_path_t* path, float x, float y, float w, float h, float rx, float ry)
{
    rx = plutogfx_minf(rx, w * 0.5f);
    ry = plutogfx_minf(ry, h * 0.5f);
    if(rx == 0.f && ry == 0.f) {
        plutogfx_path_add_rect(path, x, y, w, h);
        return;
    }

    float right = x + w;
    float bottom = y + h;

    float cpx = rx * PLUTOGFX_KAPPA;
    float cpy = ry * PLUTOGFX_KAPPA;

    plutogfx_path_reserve(path, 6 * 2 + 4 * 4);
    plutogfx_path_move_to(path, x, y+ry);
    plutogfx_path_cubic_to(path, x, y+ry-cpy, x+rx-cpx, y, x+rx, y);
    plutogfx_path_line_to(path, right-rx, y);
    plutogfx_path_cubic_to(path, right-rx+cpx, y, right, y+ry-cpy, right, y+ry);
    plutogfx_path_line_to(path, right, bottom-ry);
    plutogfx_path_cubic_to(path, right, bottom-ry+cpy, right-rx+cpx, bottom, right-rx, bottom);
    plutogfx_path_line_to(path, x+rx, bottom);
    plutogfx_path_cubic_to(path, x+rx-cpx, bottom, x, bottom-ry+cpy, x, bottom-ry);
    plutogfx_path_line_to(path, x, y+ry);
    plutogfx_path_close(path);
}

void plutogfx_path_add_ellipse(plutogfx_path_t* path, float cx, float cy, float rx, float ry)
{
    float left = cx - rx;
    float top = cy - ry;
    float right = cx + rx;
    float bottom = cy + ry;

    float cpx = rx * PLUTOGFX_KAPPA;
    float cpy = ry * PLUTOGFX_KAPPA;

    plutogfx_path_reserve(path, 2 * 2 + 4 * 4);
    plutogfx_path_move_to(path, cx, top);
    plutogfx_path_cubic_to(path, cx+cpx, top, right, cy-cpy, right, cy);
    plutogfx_path_cubic_to(path, right, cy+cpy, cx+cpx, bottom, cx, bottom);
    plutogfx_path_cubic_to(path, cx-cpx, bottom, left, cy+cpy, left, cy);
    plutogfx_path_cubic_to(path, left, cy-cpy, cx-cpx, top, cx, top);
    plutogfx_path_close(path);
}

void plutogfx_path_add_circle(plutogfx_path_t* path, float cx, float cy, float r)
{
    plutogfx_path_add_ellipse(path, cx, cy, r, r);
}

void plutogfx_path_transform(plutogfx_path_t* path, const plutogfx_matrix_t* matrix)
{
    plutogfx_matrix_map_point(matrix, &path->start_point, &path->start_point);

    plutogfx_path_element_t* elements = path->elements.data;
    for(int i = 0; i < path->elements.size; i += elements[i].header.length) {
        switch(elements[i].header.command) {
        case PLUTOGFX_PATH_COMMAND_MOVE_TO:
        case PLUTOGFX_PATH_COMMAND_LINE_TO:
        case PLUTOGFX_PATH_COMMAND_CLOSE:
            plutogfx_matrix_map_point(matrix, &elements[i + 1].point, &elements[i + 1].point);
            break;
        case PLUTOGFX_PATH_COMMAND_CUBIC_TO:
            plutogfx_matrix_map_point(matrix, &elements[i + 1].point, &elements[i + 1].point);
            plutogfx_matrix_map_point(matrix, &elements[i + 2].point, &elements[i + 2].point);
            plutogfx_matrix_map_point(matrix, &elements[i + 3].point, &elements[i + 3].point);
            break;
        }
    }
}

void plutogfx_path_add_path(plutogfx_path_t* path, const plutogfx_path_t* source, const plutogfx_matrix_t* matrix)
{
    if(source->elements.size == 0)
        return;
    if(matrix == NULL) {
        plutogfx_array_append(&path->elements, source->elements.data, source->elements.size);
        path->start_point = source->start_point;
        path->num_points += source->num_points;
        path->num_contours += source->num_contours;
        path->num_curves += source->num_curves;
        return;
    }

    plutogfx_path_iterator_t it;
    plutogfx_path_iterator_init(&it, source, matrix);

    plutogfx_point_t points[3];
    plutogfx_array_ensure(&path->elements, source->elements.size);
    while(plutogfx_path_iterator_has_next(&it)) {
        switch(plutogfx_path_iterator_next(&it, points)) {
        case PLUTOGFX_PATH_COMMAND_MOVE_TO:
            plutogfx_path_move_to(path, points[0].x, points[0].y);
            break;
        case PLUTOGFX_PATH_COMMAND_LINE_TO:
            plutogfx_path_line_to(path, points[0].x, points[0].y);
            break;
        case PLUTOGFX_PATH_COMMAND_CUBIC_TO:
            plutogfx_path_cubic_to(path, points[0].x, points[0].y, points[1].x,
                points[1].y, points[2].x, points[2].y);
            break;
        case PLUTOGFX_PATH_COMMAND_CLOSE:
            plutogfx_path_close(path);
            break;
        }
    }
}

void plutogfx_path_traverse(const plutogfx_path_t* path, const plutogfx_matrix_t* matrix,
    plutogfx_path_traverse_func_t traverse_func, void* closure)
{
    plutogfx_path_iterator_t it;
    plutogfx_path_iterator_init(&it, path, matrix);

    plutogfx_point_t points[3];
    while(plutogfx_path_iterator_has_next(&it)) {
        switch(plutogfx_path_iterator_next(&it, points)) {
        case PLUTOGFX_PATH_COMMAND_MOVE_TO:
            traverse_func(closure, PLUTOGFX_PATH_COMMAND_MOVE_TO, points, 1);
            break;
        case PLUTOGFX_PATH_COMMAND_LINE_TO:
            traverse_func(closure, PLUTOGFX_PATH_COMMAND_LINE_TO, points, 1);
            break;
        case PLUTOGFX_PATH_COMMAND_CUBIC_TO:
            traverse_func(closure, PLUTOGFX_PATH_COMMAND_CUBIC_TO, points, 3);
            break;
        case PLUTOGFX_PATH_COMMAND_CLOSE:
            traverse_func(closure, PLUTOGFX_PATH_COMMAND_CLOSE, points, 1);
            break;
        }
    }
}

typedef struct {
    float x1; float y1;
    float x2; float y2;
    float x3; float y3;
    float x4; float y4;
} bezier_t;

static inline void split_bezier(const bezier_t* b, bezier_t* first, bezier_t* second)
{
    float c = (b->x2 + b->x3) * 0.5f;
    first->x2 = (b->x1 + b->x2) * 0.5f;
    second->x3 = (b->x3 + b->x4) * 0.5f;
    first->x1 = b->x1;
    second->x4 = b->x4;
    first->x3 = (first->x2 + c) * 0.5f;
    second->x2 = (second->x3 + c) * 0.5f;
    first->x4 = second->x1 = (first->x3 + second->x2) * 0.5f;

    c = (b->y2 + b->y3) * 0.5f;
    first->y2 = (b->y1 + b->y2) * 0.5f;
    second->y3 = (b->y3 + b->y4) * 0.5f;
    first->y1 = b->y1;
    second->y4 = b->y4;
    first->y3 = (first->y2 + c) * 0.5f;
    second->y2 = (second->y3 + c) * 0.5f;
    first->y4 = second->y1 = (first->y3 + second->y2) * 0.5f;
}

void plutogfx_path_traverse_flatten(const plutogfx_path_t* path, const plutogfx_matrix_t* matrix,
    plutogfx_path_traverse_func_t traverse_func, void* closure)
{
    const float threshold = 0.25f;

    plutogfx_path_iterator_t it;
    plutogfx_path_iterator_init(&it, path, matrix);

    bezier_t beziers[32];
    plutogfx_point_t points[3];
    plutogfx_point_t current_point = {0, 0};
    while(plutogfx_path_iterator_has_next(&it)) {
        plutogfx_path_command_t command = plutogfx_path_iterator_next(&it, points);
        switch(command) {
        case PLUTOGFX_PATH_COMMAND_MOVE_TO:
        case PLUTOGFX_PATH_COMMAND_LINE_TO:
        case PLUTOGFX_PATH_COMMAND_CLOSE:
            traverse_func(closure, command, points, 1);
            current_point = points[0];
            break;
        case PLUTOGFX_PATH_COMMAND_CUBIC_TO:
            beziers[0].x1 = current_point.x;
            beziers[0].y1 = current_point.y;
            beziers[0].x2 = points[0].x;
            beziers[0].y2 = points[0].y;
            beziers[0].x3 = points[1].x;
            beziers[0].y3 = points[1].y;
            beziers[0].x4 = points[2].x;
            beziers[0].y4 = points[2].y;
            bezier_t* b = beziers;
            while(b >= beziers) {
                float y4y1 = b->y4 - b->y1;
                float x4x1 = b->x4 - b->x1;
                float l = fabsf(x4x1) + fabsf(y4y1);
                float d;
                if(l > 1.f) {
                    d = fabsf((x4x1)*(b->y1 - b->y2) - (y4y1)*(b->x1 - b->x2))
                        + fabsf((x4x1)*(b->y1 - b->y3) - (y4y1)*(b->x1 - b->x3));
                } else {
                    d = fabsf(b->x1 - b->x2) + fabsf(b->y1 - b->y2)
                        + fabsf(b->x1 - b->x3) + fabsf(b->y1 - b->y3);
                    l = 1.f;
                }

                if(d < threshold*l || b == beziers + 31) {
                    plutogfx_point_t p = { b->x4, b->y4 };
                    traverse_func(closure, PLUTOGFX_PATH_COMMAND_LINE_TO, &p, 1);
                    --b;
                } else {
                    split_bezier(b, b + 1, b);
                    ++b;
                }
            }

            current_point = points[2];
            break;
        }
    }
}

typedef struct {
    const float* dashes; int num_dashes;
    float start_phase; float phase;
    int start_index; int index;
    bool start_toggle; bool toggle;
    plutogfx_point_t current_point;
    plutogfx_path_traverse_func_t traverse_func;
    void* closure;
} dasher_t;

static void dash_traverse_func(void* closure, plutogfx_path_command_t command,
    const plutogfx_point_t* points, int num_points)
{
    dasher_t* dasher = (dasher_t*)(closure);
    if(command == PLUTOGFX_PATH_COMMAND_MOVE_TO) {
        if(dasher->start_toggle)
            dasher->traverse_func(dasher->closure, PLUTOGFX_PATH_COMMAND_MOVE_TO, points, num_points);
        dasher->current_point = points[0];
        dasher->phase = dasher->start_phase;
        dasher->index = dasher->start_index;
        dasher->toggle = dasher->start_toggle;
        return;
    }

    assert(command == PLUTOGFX_PATH_COMMAND_LINE_TO || command == PLUTOGFX_PATH_COMMAND_CLOSE);
    plutogfx_point_t p0 = dasher->current_point;
    plutogfx_point_t p1 = points[0];
    float dx = p1.x - p0.x;
    float dy = p1.y - p0.y;
    float dist0 = sqrtf(dx*dx + dy*dy);
    float dist1 = 0.f;
    while(dist0 - dist1 > dasher->dashes[dasher->index % dasher->num_dashes] - dasher->phase) {
        dist1 += dasher->dashes[dasher->index % dasher->num_dashes] - dasher->phase;
        float a = dist1 / dist0;
        plutogfx_point_t p = { p0.x + a * dx, p0.y + a * dy };
        if(dasher->toggle) {
            dasher->traverse_func(dasher->closure, PLUTOGFX_PATH_COMMAND_LINE_TO, &p, 1);
        } else {
            dasher->traverse_func(dasher->closure, PLUTOGFX_PATH_COMMAND_MOVE_TO, &p, 1);
        }

        dasher->phase = 0.f;
        dasher->toggle = !dasher->toggle;
        dasher->index++;
    }

    if(dasher->toggle) {
        dasher->traverse_func(dasher->closure, PLUTOGFX_PATH_COMMAND_LINE_TO, &p1, 1);
    }

    dasher->phase += dist0 - dist1;
    dasher->current_point = p1;
}

void plutogfx_path_traverse_dashed(const plutogfx_path_t* path, const plutogfx_matrix_t* matrix,
    const float* dashes, int num_dashes, float offset,
    plutogfx_path_traverse_func_t traverse_func, void* closure)
{
    float dash_sum = 0.f;
    for(int i = 0; i < num_dashes; i++)
        dash_sum += dashes[i];
    if(num_dashes % 2 == 1)
        dash_sum *= 2.f;
    if(dash_sum <= 0.f) {
        plutogfx_path_traverse(path, matrix, traverse_func, closure);
        return;
    }

    dasher_t dasher;
    dasher.dashes = dashes;
    dasher.num_dashes = num_dashes;
    dasher.start_phase = fmodf(offset, dash_sum);
    if(dasher.start_phase < 0.f)
        dasher.start_phase += dash_sum;
    dasher.start_index = 0;
    dasher.start_toggle = true;
    while(dasher.start_phase > 0.f
        && dasher.start_phase >= dasher.dashes[dasher.start_index % dasher.num_dashes]) {
        dasher.start_phase -= dashes[dasher.start_index % dasher.num_dashes];
        dasher.start_toggle = !dasher.start_toggle;
        dasher.start_index++;
    }

    dasher.phase = dasher.start_phase;
    dasher.index = dasher.start_index;
    dasher.toggle = dasher.start_toggle;
    dasher.current_point = PLUTOGFX_EMPTY_POINT;
    dasher.traverse_func = traverse_func;
    dasher.closure = closure;
    plutogfx_path_traverse_flatten(path, matrix, dash_traverse_func, &dasher);
}

plutogfx_path_t* plutogfx_path_clone(const plutogfx_path_t* path, const plutogfx_matrix_t* matrix)
{
    plutogfx_path_t* clone = plutogfx_path_create();
    plutogfx_path_add_path(clone, path, matrix);
    return clone;
}

static void clone_traverse_func(void* closure, plutogfx_path_command_t command,
    const plutogfx_point_t* points, int num_points)
{
    plutogfx_path_t* path = (plutogfx_path_t*)(closure);
    switch(command) {
    case PLUTOGFX_PATH_COMMAND_MOVE_TO:
        plutogfx_path_move_to(path, points[0].x, points[0].y);
        break;
    case PLUTOGFX_PATH_COMMAND_LINE_TO:
        plutogfx_path_line_to(path, points[0].x, points[0].y);
        break;
    case PLUTOGFX_PATH_COMMAND_CUBIC_TO:
        plutogfx_path_cubic_to(path, points[0].x, points[0].y, points[1].x,
            points[1].y, points[2].x, points[2].y);
        break;
    case PLUTOGFX_PATH_COMMAND_CLOSE:
        plutogfx_path_close(path);
        break;
    }
}

plutogfx_path_t* plutogfx_path_clone_flatten(const plutogfx_path_t* path, const plutogfx_matrix_t* matrix)
{
    plutogfx_path_t* clone = plutogfx_path_create();
    plutogfx_path_reserve(clone, path->elements.size + path->num_curves * 32);
    plutogfx_path_traverse_flatten(path, matrix, clone_traverse_func, clone);
    return clone;
}

plutogfx_path_t* plutogfx_path_clone_dashed(const plutogfx_path_t* path, const plutogfx_matrix_t* matrix,
    const float* dashes, int num_dashes, float offset)
{
    plutogfx_path_t* clone = plutogfx_path_create();
    plutogfx_path_reserve(clone, path->elements.size + path->num_curves * 32);
    plutogfx_path_traverse_dashed(path, matrix, dashes, num_dashes, offset, clone_traverse_func, clone);
    return clone;
}

typedef struct {
    plutogfx_point_t current_point;
    bool is_first_point;
    float length;
    float x1;
    float y1;
    float x2;
    float y2;
} extents_calculator_t;

static void extents_traverse_func(void* closure, plutogfx_path_command_t command,
    const plutogfx_point_t* points, int num_points)
{
    extents_calculator_t* calculator = (extents_calculator_t*)(closure);
    if(calculator->is_first_point) {
        assert(command == PLUTOGFX_PATH_COMMAND_MOVE_TO);
        calculator->is_first_point = false;
        calculator->current_point = points[0];
        calculator->x1 = points[0].x;
        calculator->y1 = points[0].y;
        calculator->x2 = points[0].x;
        calculator->y2 = points[0].y;
        calculator->length = 0;
        return;
    }

    for(int i = 0; i < num_points; i++) {
        calculator->x1 = plutogfx_minf(calculator->x1, points[i].x);
        calculator->y1 = plutogfx_minf(calculator->y1, points[i].y);
        calculator->x2 = plutogfx_maxf(calculator->x2, points[i].x);
        calculator->y2 = plutogfx_maxf(calculator->y2, points[i].y);
        if(command != PLUTOGFX_PATH_COMMAND_MOVE_TO) {
            calculator->length += hypotf(points[i].x - calculator->current_point.x,
                points[i].y - calculator->current_point.y);
        }

        calculator->current_point = points[i];
    }
}

float plutogfx_path_extents(const plutogfx_path_t* path, const plutogfx_matrix_t* matrix,
    plutogfx_rect_t* extents, bool tight)
{
    extents_calculator_t calculator = {{0, 0}, true, 0, 0, 0, 0, 0};
    if(tight) {
        plutogfx_path_traverse_flatten(path, matrix, extents_traverse_func, &calculator);
    } else {
        plutogfx_path_traverse(path, matrix, extents_traverse_func, &calculator);
    }

    if(extents) {
        extents->x = calculator.x1;
        extents->y = calculator.y1;
        extents->w = calculator.x2 - calculator.x1;
        extents->h = calculator.y2 - calculator.y1;
    }

    return calculator.length;
}

float plutogfx_path_length(const plutogfx_path_t* path, const plutogfx_matrix_t* matrix)
{
    return plutogfx_path_extents(path, matrix, NULL, true);
}

static inline bool parse_arc_flag(const char** begin, const char* end, bool* flag)
{
    if(plutogfx_skip_delim(begin, end, '0'))
        *flag = 0;
    else if(plutogfx_skip_delim(begin, end, '1'))
        *flag = 1;
    else
        return false;
    plutogfx_skip_ws_or_comma(begin, end, NULL);
    return true;
}

static inline bool parse_path_coordinates(const char** begin, const char* end,
    float values[6], int offset, int count)
{
    for(int i = 0; i < count; i++) {
        if(!plutogfx_parse_number(begin, end, values + offset + i))
            return false;
        plutogfx_skip_ws_or_comma(begin, end, NULL);
    }

    return true;
}

bool plutogfx_path_parse(plutogfx_path_t* path, const char* data, int length)
{
    if(length == -1)
        length = strlen(data);
    const char* it = data;
    const char* end = it + length;

    float values[6];
    bool flags[2];

    float start_x = 0;
    float start_y = 0;
    float current_x = 0;
    float current_y = 0;
    float last_control_x = 0;
    float last_control_y = 0;

    char command = 0;
    char last_command = 0;
    plutogfx_skip_ws(&it, end);
    while(it < end) {
        if(PLUTOGFX_IS_ALPHA(*it)) {
            command = *it++;
            plutogfx_skip_ws(&it, end);
        }

        if(!last_command && !(command == 'M' || command == 'm'))
            return false;
        if(command == 'M' || command == 'm') {
            if(!parse_path_coordinates(&it, end, values, 0, 2))
                return false;
            if(command == 'm') {
                values[0] += current_x;
                values[1] += current_y;
            }

            plutogfx_path_move_to(path, values[0], values[1]);
            current_x = start_x = values[0];
            current_y = start_y = values[1];
            command = command == 'm' ? 'l' : 'L';
        } else if(command == 'L' || command == 'l') {
            if(!parse_path_coordinates(&it, end, values, 0, 2))
                return false;
            if(command == 'l') {
                values[0] += current_x;
                values[1] += current_y;
            }

            plutogfx_path_line_to(path, values[0], values[1]);
            current_x = values[0];
            current_y = values[1];
        } else if(command == 'H' || command == 'h') {
            if(!parse_path_coordinates(&it, end, values, 0, 1))
                return false;
            if(command == 'h') {
                values[0] += current_x;
            }

            plutogfx_path_line_to(path, values[0], current_y);
            current_x = values[0];
        } else if(command == 'V' || command == 'v') {
            if(!parse_path_coordinates(&it, end, values, 1, 1))
                return false;
            if(command == 'v') {
                values[1] += current_y;
            }

            plutogfx_path_line_to(path, current_x, values[1]);
            current_y = values[1];
        } else if(command == 'Q' || command == 'q') {
            if(!parse_path_coordinates(&it, end, values, 0, 4))
                return false;
            if(command == 'q') {
                values[0] += current_x;
                values[1] += current_y;
                values[2] += current_x;
                values[3] += current_y;
            }

            plutogfx_path_quad_to(path, values[0], values[1], values[2], values[3]);
            last_control_x = values[0];
            last_control_y = values[1];
            current_x = values[2];
            current_y = values[3];
        } else if(command == 'C' || command == 'c') {
            if(!parse_path_coordinates(&it, end, values, 0, 6))
                return false;
            if(command == 'c') {
                values[0] += current_x;
                values[1] += current_y;
                values[2] += current_x;
                values[3] += current_y;
                values[4] += current_x;
                values[5] += current_y;
            }

            plutogfx_path_cubic_to(path, values[0], values[1], values[2],
                values[3], values[4], values[5]);
            last_control_x = values[2];
            last_control_y = values[3];
            current_x = values[4];
            current_y = values[5];
        } else if(command == 'T' || command == 't') {
            if(last_command != 'Q' && last_command != 'q'
                && last_command != 'T' && last_command != 't') {
                values[0] = current_x;
                values[1] = current_y;
            } else {
                values[0] = 2 * current_x - last_control_x;
                values[1] = 2 * current_y - last_control_y;
            }

            if(!parse_path_coordinates(&it, end, values, 2, 2))
                return false;
            if(command == 't') {
                values[2] += current_x;
                values[3] += current_y;
            }

            plutogfx_path_quad_to(path, values[0], values[1], values[2], values[3]);
            last_control_x = values[0];
            last_control_y = values[1];
            current_x = values[2];
            current_y = values[3];
        } else if(command == 'S' || command == 's') {
            if(last_command != 'C' && last_command != 'c'
                && last_command != 'S' && last_command != 's') {
                values[0] = current_x;
                values[1] = current_y;
            } else {
                values[0] = 2 * current_x - last_control_x;
                values[1] = 2 * current_y - last_control_y;
            }

            if(!parse_path_coordinates(&it, end, values, 2, 4))
                return false;
            if(command == 's') {
                values[2] += current_x;
                values[3] += current_y;
                values[4] += current_x;
                values[5] += current_y;
            }

            plutogfx_path_cubic_to(path, values[0], values[1], values[2],
                values[3], values[4], values[5]);
            last_control_x = values[2];
            last_control_y = values[3];
            current_x = values[4];
            current_y = values[5];
        } else if(command == 'A' || command == 'a') {
            if(!parse_path_coordinates(&it, end, values, 0, 3)
                || !parse_arc_flag(&it, end, &flags[0])
                || !parse_arc_flag(&it, end, &flags[1])
                || !parse_path_coordinates(&it, end, values, 3, 2)) {
                return false;
            }

            if(command == 'a') {
                values[3] += current_x;
                values[4] += current_y;
            }

            plutogfx_path_arc_to(path, values[0], values[1], PLUTOGFX_DEG2RAD(values[2]),
                flags[0], flags[1], values[3], values[4]);
            current_x = values[3];
            current_y = values[4];
        } else if(command == 'Z' || command == 'z') {
            if(last_command == 'Z' || last_command == 'z')
                return false;
            plutogfx_path_close(path);
            current_x = start_x;
            current_y = start_y;
        } else {
            return false;
        }

        last_command = command;
    }

    return true;
}
