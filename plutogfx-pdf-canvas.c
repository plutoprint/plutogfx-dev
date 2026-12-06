#include "plutogfx-canvas.h"
#include "plutogfx-stream.h"

#include <math.h>
#include <assert.h>

typedef struct {
    char* anchor_name;
    int page_object;
    plutogfx_point_t location;
} pdf_named_dest_t;

PLUTOGFX_ARRAY_TYPEDEF(pdf_named_dest_t, pdf_named_dest_array_t);

typedef struct {
    int object;
    plutogfx_blend_mode_t mode : 16;
    unsigned char alpha;
    bool stroke;
} pdf_gstate_entry_t;

PLUTOGFX_ARRAY_TYPEDEF(pdf_gstate_entry_t, pdf_gstate_entry_array_t);

typedef struct {
    plutogfx_canvas_t base;
    plutogfx_pdf_version_t version;
    plutogfx_output_stream_t* output;
    plutogfx_output_stream_t* stream;

    pdf_named_dest_array_t named_dests;
    pdf_gstate_entry_array_t gstate_entries;

    plutogfx_int_array_t xref_positions;
    plutogfx_int_array_t page_objects;
    plutogfx_int_array_t page_images;
    plutogfx_int_array_t page_gstates;
    plutogfx_int_array_t page_patterns;
    plutogfx_int_array_t page_fonts;
    plutogfx_int_array_t page_annotations;

    plutogfx_matrix_t page_matrix;

    float page_width;
    float page_height;

    int current_object;
    int page_root;

    int image_quality;
    int compression_level;

    char* title;
    char* author;
    char* subject;
    char* keywords;
    char* creator;
    char* producer;
    char* created;
    char* modified;
} plutogfx_pdf_canvas_t;

static void pdf_canvas_destroy(void* closure)
{
    plutogfx_pdf_canvas_t* canvas = closure;

    plutogfx_pdf_canvas_close(&canvas->base);
    plutogfx_output_stream_destroy(canvas->output);
    plutogfx_output_stream_destroy(canvas->stream);
    for(int i = 0; i < canvas->named_dests.size; i++)
        free(canvas->named_dests.data[i].anchor_name);
    plutogfx_array_destroy(&canvas->named_dests);
    plutogfx_array_destroy(&canvas->gstate_entries);
    plutogfx_array_destroy(&canvas->xref_positions);
    plutogfx_array_destroy(&canvas->page_objects);
    plutogfx_array_destroy(&canvas->page_images);
    plutogfx_array_destroy(&canvas->page_gstates);
    plutogfx_array_destroy(&canvas->page_patterns);
    plutogfx_array_destroy(&canvas->page_fonts);
    plutogfx_array_destroy(&canvas->page_annotations);
    free(canvas->title);
    free(canvas->author);
    free(canvas->subject);
    free(canvas->keywords);
    free(canvas->creator);
    free(canvas->producer);
    free(canvas->created);
    free(canvas->modified);
    free(canvas);
}

static void write_pdf_matrix(plutogfx_output_stream_t* stream, const plutogfx_matrix_t* matrix)
{
    plutogfx_output_stream_printf(stream, "%g %g %g %g %g %g cm\n", matrix->a, matrix->b, matrix->c, matrix->d, matrix->e, matrix->f);
}

typedef enum {
    PLUTOGFX_PDF_PATH_TYPE_CLIP,
    PLUTOGFX_PDF_PATH_TYPE_FILL,
    PLUTOGFX_PDF_PATH_TYPE_STROKE
} plutogfx_path_type_t;

static void write_pdf_path(plutogfx_output_stream_t* stream, const plutogfx_path_t* path, plutogfx_fill_rule_t fill_rule, plutogfx_path_type_t type)
{
    plutogfx_path_iterator_t it;
    plutogfx_path_iterator_init(&it, path, NULL);

    plutogfx_point_t points[3];
    while(plutogfx_path_iterator_has_next(&it)) {
        switch(plutogfx_path_iterator_next(&it, points)) {
        case PLUTOGFX_PATH_COMMAND_MOVE_TO:
            plutogfx_output_stream_printf(stream, "%g %g m ", points[0].x, points[0].y);
            break;
        case PLUTOGFX_PATH_COMMAND_LINE_TO:
            plutogfx_output_stream_printf(stream, "%g %g l ", points[0].x, points[0].y);
            break;
        case PLUTOGFX_PATH_COMMAND_CUBIC_TO:
            plutogfx_output_stream_printf(stream, "%g %g %g %g %g %g c ", points[0].x, points[0].y, points[1].x, points[1].y, points[2].x, points[2].y);
            break;
        case PLUTOGFX_PATH_COMMAND_CLOSE:
            plutogfx_output_stream_printf(stream, "h\n");
            break;
        }
    }

    const bool even_odd = fill_rule == PLUTOGFX_FILL_RULE_EVEN_ODD;
    switch(type) {
    case PLUTOGFX_PDF_PATH_TYPE_CLIP:
        plutogfx_output_stream_printf(stream, even_odd ? "W* n\n" : "W n\n");
        break;
    case PLUTOGFX_PDF_PATH_TYPE_FILL:
        plutogfx_output_stream_printf(stream, even_odd ? "f*\n" : "f\n");
        break;
    case PLUTOGFX_PDF_PATH_TYPE_STROKE:
        plutogfx_output_stream_printf(stream, "S\n");
        break;
    }
}

static void pdf_canvas_save(void* closure)
{
    plutogfx_pdf_canvas_t* canvas = closure;

    plutogfx_output_stream_printf(canvas->stream, "q\n");
}

static void pdf_canvas_restore(void* closure)
{
    plutogfx_pdf_canvas_t* canvas = closure;

    plutogfx_output_stream_printf(canvas->stream, "Q\n");
}

static void pdf_canvas_clip_path(void* closure, const plutogfx_path_t* path, plutogfx_fill_rule_t clip_rule, const plutogfx_matrix_t* matrix)
{
    plutogfx_pdf_canvas_t* canvas = closure;

    write_pdf_matrix(canvas->stream, matrix);
    write_pdf_path(canvas->stream, path, clip_rule, PLUTOGFX_PDF_PATH_TYPE_CLIP);
}

static int pdf_canvas_request_object(plutogfx_pdf_canvas_t* canvas)
{
    return ++canvas->current_object;
}

static int pdf_canvas_begin_object(plutogfx_pdf_canvas_t* canvas, int object)
{
    if(object < 0)
        object = pdf_canvas_request_object(canvas);
    if(object >= canvas->xref_positions.size)
        plutogfx_array_resize(&canvas->xref_positions, object + 1, 0);
    canvas->xref_positions.data[object] = canvas->output->position;
    plutogfx_output_stream_printf(canvas->output, "%d 0 obj\n", object);
    return object;
}

static void pdf_canvas_end_object(plutogfx_pdf_canvas_t* canvas)
{
    plutogfx_output_stream_printf(canvas->output, "endobj\n");
}

static int to_pdf_stroke_cap(plutogfx_line_cap_t cap)
{
    switch(cap) {
    case PLUTOGFX_LINE_CAP_BUTT:
        return 0;
    case PLUTOGFX_LINE_CAP_ROUND:
        return 1;
    case PLUTOGFX_LINE_CAP_SQUARE:
        return 2;
    }

    return 0;
}

static int to_pdf_stroke_join(plutogfx_line_join_t join)
{
    switch(join) {
    case PLUTOGFX_LINE_JOIN_MITER:
        return 0;
    case PLUTOGFX_LINE_JOIN_ROUND:
        return 1;
    case PLUTOGFX_LINE_JOIN_BEVEL:
        return 2;
    }

    return 0;
}

static const char* to_pdf_blend_mode(plutogfx_blend_mode_t mode)
{
    switch(mode) {
    case PLUTOGFX_BLEND_MODE_MULTIPLY:
        return "Multiply";
    case PLUTOGFX_BLEND_MODE_SCREEN:
        return "Screen";
    case PLUTOGFX_BLEND_MODE_OVERLAY:
        return "Overlay";
    case PLUTOGFX_BLEND_MODE_DARKEN:
        return "Darken";
    case PLUTOGFX_BLEND_MODE_LIGHTEN:
        return "Lighten";
    case PLUTOGFX_BLEND_MODE_COLOR_DODGE:
        return "ColorDodge";
    case PLUTOGFX_BLEND_MODE_COLOR_BURN:
        return "ColorBurn";
    case PLUTOGFX_BLEND_MODE_HARD_LIGHT:
        return "HardLight";
    case PLUTOGFX_BLEND_MODE_SOFT_LIGHT:
        return "SoftLight";
    case PLUTOGFX_BLEND_MODE_DIFFERENCE:
        return "Difference";
    case PLUTOGFX_BLEND_MODE_EXCLUSION:
        return "Exclusion";
    case PLUTOGFX_BLEND_MODE_HUE:
        return "Hue";
    case PLUTOGFX_BLEND_MODE_SATURATION:
        return "Saturation";
    case PLUTOGFX_BLEND_MODE_COLOR:
        return "Color";
    case PLUTOGFX_BLEND_MODE_LUMINOSITY:
        return "Luminosity";
    default:
        return "Normal";
    }
}

static int pdf_canvas_add_gstate_object(plutogfx_pdf_canvas_t* canvas, plutogfx_blend_mode_t mode, float opacity, bool stroke)
{
    assert(opacity >= 0.f && opacity <= 1.f);
    unsigned char alpha = lroundf(opacity * 255);
    if(alpha == 255 && mode == PLUTOGFX_BLEND_MODE_NORMAL) {
        return 0;
    }

    int gstate = 0;
    for(int i = 0; i < canvas->gstate_entries.size; i++) {
        const pdf_gstate_entry_t* entry = &canvas->gstate_entries.data[i];
        if(entry->mode == mode && entry->alpha == alpha && entry->stroke == stroke) {
            gstate = entry->object;
            break;
        }
    }

    if(gstate == 0) {
        gstate = pdf_canvas_begin_object(canvas, -1);
        plutogfx_output_stream_printf(canvas->output,
                                      "<<\n"
                                      "/%s %g\n",
                                      stroke ? "CA" : "ca",
                                      alpha / 255.0);
        if(mode != PLUTOGFX_BLEND_MODE_NORMAL)
            plutogfx_output_stream_printf(canvas->output, "/BM /%s\n", to_pdf_blend_mode(mode));
        plutogfx_output_stream_printf(canvas->output, ">>\n");
        pdf_canvas_end_object(canvas);

        if(canvas->gstate_entries.size == 256)
            plutogfx_array_clear(&canvas->gstate_entries);
        plutogfx_array_ensure(&canvas->gstate_entries, 1);
        pdf_gstate_entry_t* entry = plutogfx_array_end(&canvas->gstate_entries);
        entry->object = gstate;
        entry->mode = mode;
        entry->alpha = alpha;
        entry->stroke = stroke;
        canvas->gstate_entries.size += 1;
    } else {
        for(int i = 0; i < canvas->page_gstates.size; i++) {
            if(canvas->page_gstates.data[i] == gstate) {
                return gstate;
            }
        }
    }

    plutogfx_array_ensure(&canvas->page_gstates, 1);
    canvas->page_gstates.data[canvas->page_gstates.size] = gstate;
    canvas->page_gstates.size += 1;
    return gstate;
}

static void pdf_canvas_set_solid_paint(plutogfx_pdf_canvas_t* canvas, const plutogfx_color_t* color, plutogfx_blend_mode_t blend_mode, float opacity, bool stroke)
{
    plutogfx_output_stream_printf(canvas->stream,
                                  "%g %g %g %s\n" ,
                                  color->r, color->g, color->b,
                                  stroke ? "RG" : "rg");
    int gstate = pdf_canvas_add_gstate_object(canvas, blend_mode, opacity * color->a, stroke);
    if(gstate) {
        plutogfx_output_stream_printf(canvas->stream, "/G%d gs\n", gstate);
    }
}

static void pdf_canvas_set_paint(plutogfx_pdf_canvas_t* canvas, const plutogfx_paint_t* paint, const plutogfx_matrix_t* matrix)
{
    const bool stroke = paint->style == PLUTOGFX_PAINT_STYLE_STROKE;
    if(paint->shader == NULL) {
        pdf_canvas_set_solid_paint(canvas, &paint->color, paint->blend_mode, paint->opacity, stroke);
    } else {
        assert(false);
    }

    if(stroke) {
        plutogfx_output_stream_printf(canvas->stream, "%g w\n", paint->line_width);
        plutogfx_output_stream_printf(canvas->stream, "%d J\n", to_pdf_stroke_cap(paint->line_cap));
        plutogfx_output_stream_printf(canvas->stream, "%d j\n", to_pdf_stroke_join(paint->line_join));
        plutogfx_output_stream_printf(canvas->stream, "%g M\n", paint->miter_limit);

        float dash_length = 0;
        for(int i = 0; i < paint->dash_count; i++)
            dash_length += paint->dash_array[i];
        if(isnormal(dash_length)) {
            plutogfx_output_stream_printf(canvas->stream, "[ ");
            for(int i = 0; i < paint->dash_count; i++)
                plutogfx_output_stream_printf(canvas->stream, "%g ", paint->dash_array[i]);
            plutogfx_output_stream_printf(canvas->stream, "] %g d\n", paint->dash_offset);
        }
    }
}

static void pdf_canvas_draw_path(void* closure, const plutogfx_path_t* path, plutogfx_fill_rule_t fill_rule, const plutogfx_paint_t* paint, const plutogfx_matrix_t* matrix)
{
    plutogfx_pdf_canvas_t* canvas = closure;

    const bool stroke = paint->style == PLUTOGFX_PAINT_STYLE_STROKE;
    if(stroke && !isnormal(paint->line_width))
        return;
    plutogfx_output_stream_printf(canvas->stream, "q\n");
    write_pdf_matrix(canvas->stream, matrix);
    pdf_canvas_set_paint(canvas, paint, matrix);
    write_pdf_path(canvas->stream, path, fill_rule, stroke ? PLUTOGFX_PDF_PATH_TYPE_STROKE : PLUTOGFX_PDF_PATH_TYPE_FILL);
    plutogfx_output_stream_printf(canvas->stream, "Q\n");
}

static void pdf_canvas_add_link(void* closure, const char* url, const plutogfx_rect_t* extents, const plutogfx_matrix_t* matrix)
{
    plutogfx_pdf_canvas_t* canvas = closure;

    float x1 = extents->x;
    float y1 = extents->y;
    float x2 = extents->x + extents->w;
    float y2 = extents->y + extents->h;

    plutogfx_matrix_map(&canvas->page_matrix, x1, y1, &x1, &y1);
    plutogfx_matrix_map(&canvas->page_matrix, x2, y2, &x2, &y2);

    int annotation = pdf_canvas_begin_object(canvas, -1);
    plutogfx_output_stream_printf(canvas->output, "<<\n/Type /Annot\n/Subtype /Link\n");
    plutogfx_output_stream_printf(canvas->output, "/Rect [%g %g %g %g]\n", x1, y1, x2, y2);
    plutogfx_output_stream_printf(canvas->output, "/Border [16 16 1]\n");
    if(url[0] == '#') {
        plutogfx_output_stream_printf(canvas->output, "/Dest (%s)\n", url + 1);
    } else {
        plutogfx_output_stream_printf(canvas->output, "/A <<\n");
        plutogfx_output_stream_printf(canvas->output, "/Type /Action\n/S /URI\n/URI (%s)\n", url);
        plutogfx_output_stream_printf(canvas->output, ">>\n");
    }

    plutogfx_output_stream_printf(canvas->output, ">>\n");
    pdf_canvas_end_object(canvas);

    plutogfx_array_ensure(&canvas->page_annotations, 1);
    canvas->page_annotations.data[canvas->page_annotations.size] = annotation;
    canvas->page_annotations.size += 1;
}

static void pdf_canvas_add_dest(void* closure, const char* name, const plutogfx_point_t* location, const plutogfx_matrix_t* matrix)
{
    plutogfx_pdf_canvas_t* canvas = closure;

    plutogfx_array_ensure(&canvas->named_dests, 1);
    pdf_named_dest_t* named_dest = plutogfx_array_end(&canvas->named_dests);
    named_dest->anchor_name = strdup(name);
    named_dest->page_object = plutogfx_array_back(&canvas->page_objects);
    plutogfx_matrix_map_point(&canvas->page_matrix, location, &named_dest->location);
    canvas->named_dests.size += 1;
}

static const plutogfx_canvas_backend_t pdf_canvas_backend = {
    pdf_canvas_destroy,
    pdf_canvas_save,
    pdf_canvas_restore,
    NULL,
    NULL,
    pdf_canvas_clip_path,
    pdf_canvas_draw_path,
    NULL,
    pdf_canvas_add_link,
    pdf_canvas_add_dest
};

static void pdf_canvas_write_header(plutogfx_pdf_canvas_t* canvas)
{
    static const char* versions[] = {
        "1.4",
        "1.5",
        "1.6",
        "1.7"
    };

    plutogfx_array_resize(&canvas->xref_positions, 1, canvas->output->position);

    plutogfx_output_stream_printf(canvas->output, "%%PDF-%s\n", versions[canvas->version]);
    plutogfx_output_stream_printf(canvas->output, "%%%c%c%c%c\n", 240, 159, 140, 145);

    canvas->page_root = pdf_canvas_request_object(canvas);
}

static void pdf_canvas_write_page_root(plutogfx_pdf_canvas_t* canvas)
{
    pdf_canvas_begin_object(canvas, canvas->page_root);
    plutogfx_output_stream_printf(canvas->output,
                                  "<<\n"
                                  "/Type /Pages\n"
                                  "/Kids [\n");
    for(int i = 0; i < canvas->page_objects.size; i++)
        plutogfx_output_stream_printf(canvas->output,"%d 0 R\n", canvas->page_objects.data[i]);
    plutogfx_output_stream_printf(canvas->output, "]\n");
    plutogfx_output_stream_printf(canvas->output,
                                  "/Count %d\n"
                                  ">>\n", canvas->page_objects.size);
    pdf_canvas_end_object(canvas);
}

static int pdf_named_dest_compare(const void* a, const void* b)
{
    const pdf_named_dest_t* a_entry = (const pdf_named_dest_t*)a;
    const pdf_named_dest_t* b_entry = (const pdf_named_dest_t*)b;
    return strcmp(a_entry->anchor_name, b_entry->anchor_name);
}

static int pdf_canvas_write_dests_root(plutogfx_pdf_canvas_t* canvas)
{
    pdf_named_dest_array_t* named_dests = &canvas->named_dests;
    if(named_dests->size == 0)
        return 0;
    qsort(named_dests->data, named_dests->size, sizeof(named_dests->data[0]), pdf_named_dest_compare);

    int dests = pdf_canvas_begin_object(canvas, -1);
    plutogfx_output_stream_printf(canvas->output,
                                  "<<\n"
                                  "/Names [\n");

    const char* prev_name = NULL;
    for(int i = 0; i < named_dests->size; i++) {
        const pdf_named_dest_t* named_dest = &named_dests->data[i];
        if(prev_name && strcmp(prev_name, named_dest->anchor_name) == 0)
            continue;
        plutogfx_output_stream_printf(canvas->output, "(%s) [%d 0 R /XYZ %f %f 0]\n",
                                      named_dest->anchor_name, named_dest->page_object,
                                      named_dest->location.x, named_dest->location.y);
        prev_name = named_dest->anchor_name;
    }

    plutogfx_output_stream_printf(canvas->output,
                                  "]\n"
                                  ">>\n");
    pdf_canvas_end_object(canvas);
    return dests;
}

static int pdf_canvas_write_names_root(plutogfx_pdf_canvas_t* canvas)
{
    int dests = pdf_canvas_write_dests_root(canvas);
    if(dests == 0)
        return 0;
    int names = pdf_canvas_begin_object(canvas, -1);
    plutogfx_output_stream_printf(canvas->output,
                                  "<<\n"
                                  "/Dests %d 0 R\n"
                                  ">>\n", dests);
    pdf_canvas_end_object(canvas);
    return names;
}

static int pdf_canvas_write_catalog(plutogfx_pdf_canvas_t* canvas)
{
    int names = pdf_canvas_write_names_root(canvas);

    int catalog = pdf_canvas_begin_object(canvas, -1);
    plutogfx_output_stream_printf(canvas->output,
                                  "<<\n"
                                  "/Type /Catalog\n"
                                  "/Pages %d 0 R\n",
                                  canvas->page_root);
    if(names)
        plutogfx_output_stream_printf(canvas->output, "/Names %d 0 R\n", names);
    plutogfx_output_stream_printf(canvas->output, ">>\n");
    pdf_canvas_end_object(canvas);
    return catalog;
}

static int pdf_canvas_write_info(plutogfx_pdf_canvas_t* canvas)
{
    int info = pdf_canvas_begin_object(canvas, -1);
    plutogfx_output_stream_printf(canvas->output, "<<\n");
    if(canvas->title)
        plutogfx_output_stream_printf(canvas->output, "/Title (%s)\n", canvas->title);
    if(canvas->author)
        plutogfx_output_stream_printf(canvas->output, "/Author (%s)\n", canvas->author);
    plutogfx_output_stream_printf(canvas->output, ">>\n");
    pdf_canvas_end_object(canvas);
    return info;
}

static void pdf_canvas_write_trailer(plutogfx_pdf_canvas_t* canvas)
{
    pdf_canvas_write_page_root(canvas);

    int catalog = pdf_canvas_write_catalog(canvas);
    int info = pdf_canvas_write_info(canvas);

    plutogfx_int_array_t* xref_positions = &canvas->xref_positions;
    plutogfx_array_resize(xref_positions, xref_positions->size + 1 , canvas->output->position);
    plutogfx_output_stream_printf(canvas->output,
                                  "xref\n"
                                  "0 %d\n"
                                  "%010d 65535 f \n",
                                  xref_positions->size - 1,
                                  xref_positions->data[0]);
    for(int i = 1; i < xref_positions->size - 1; i++)
        plutogfx_output_stream_printf(canvas->output, "%010d 00000 n \n", xref_positions->data[i]);
    plutogfx_output_stream_printf(canvas->output,
                                  "trailer\n"
                                  "<<\n"
                                  "/Size %d\n"
                                  "/Root %d 0 R\n"
                                  "/Info %d 0 R\n"
                                  ">>\n"
                                  "startxref\n"
                                  "%d\n"
                                  "%%%%EOF\n",
                                  xref_positions->size - 1, catalog, info,
                                  xref_positions->data[xref_positions->size - 1]);
}

static plutogfx_canvas_t* pdf_canvas_create(plutogfx_output_stream_t* output, plutogfx_pdf_version_t version)
{
    plutogfx_pdf_canvas_t* canvas = malloc(sizeof(plutogfx_pdf_canvas_t));
    plutogfx_canvas_init(&canvas->base, PLUTOGFX_CANVAS_TYPE_PDF, &PLUTOGFX_EMPTY_RECT, &pdf_canvas_backend);
    plutogfx_array_init(&canvas->named_dests);
    plutogfx_array_init(&canvas->gstate_entries);
    plutogfx_array_init(&canvas->xref_positions);

    plutogfx_array_init(&canvas->page_objects);
    plutogfx_array_init(&canvas->page_images);
    plutogfx_array_init(&canvas->page_gstates);
    plutogfx_array_init(&canvas->page_patterns);
    plutogfx_array_init(&canvas->page_fonts);
    plutogfx_array_init(&canvas->page_annotations);

    plutogfx_matrix_init_identity(&canvas->page_matrix);

    canvas->version = version;
    canvas->output = output;
    canvas->stream = NULL;

    canvas->page_width = 0;
    canvas->page_height = 0;

    canvas->current_object = 0;
    canvas->page_root = 0;

    canvas->image_quality = 0;
    canvas->compression_level = -1;

    canvas->title = NULL;
    canvas->author = NULL;
    canvas->subject = NULL;
    canvas->keywords = NULL;
    canvas->creator = NULL;
    canvas->producer = NULL;
    canvas->created = NULL;
    canvas->modified = NULL;

    pdf_canvas_write_header(canvas);
    return &canvas->base;
}

plutogfx_canvas_t* plutogfx_pdf_canvas_create(const char* filename, plutogfx_pdf_version_t version)
{
    plutogfx_output_stream_t* output = plutogfx_output_stream_create_for_file(filename);
    if(output == NULL)
        return NULL;
    return pdf_canvas_create(output, version);
}

plutogfx_canvas_t* plutogfx_pdf_canvas_create_for_stream(plutogfx_stream_write_func_t write_func, plutogfx_stream_close_func_t close_func, void* closure, plutogfx_pdf_version_t version)
{
    plutogfx_output_stream_t* output = plutogfx_output_stream_create(write_func, close_func, closure);
    if(output == NULL)
        return NULL;
    return pdf_canvas_create(output, version);
}

static void pdf_canvas_write_page(plutogfx_pdf_canvas_t* canvas)
{
    if(canvas->stream == NULL) {
        return;
    }

    int page_object = plutogfx_array_back(&canvas->page_objects);

    int contents = pdf_canvas_request_object(canvas);
    int contents_length = pdf_canvas_request_object(canvas);
    int resources = pdf_canvas_request_object(canvas);
    int annots = pdf_canvas_request_object(canvas);

    pdf_canvas_begin_object(canvas, page_object);
    plutogfx_output_stream_printf(canvas->output,
                                  "<<\n"
                                  "/Type /Page\n"
                                  "/Parent %d 0 R\n"
                                  "/Contents %d 0 R\n"
                                  "/Resources %d 0 R\n"
                                  "/Annots %d 0 R\n"
                                  "/MediaBox [0 0 %g %g]\n"
                                  "/TrimBox [0 0 %g %g]\n",
                                  canvas->page_root, contents, resources, annots,
                                  canvas->page_width, canvas->page_height,
                                  canvas->page_width, canvas->page_height);
    plutogfx_output_stream_printf(canvas->output, ">>\n");
    pdf_canvas_end_object(canvas);

    pdf_canvas_begin_object(canvas, resources);
    plutogfx_output_stream_printf(canvas->output, "<<\n");

    plutogfx_output_stream_printf(canvas->output, "/ExtGState <<\n");
    for(int i = 0; i < canvas->page_gstates.size; i++)
        plutogfx_output_stream_printf(canvas->output, "/G%d %d 0 R\n", canvas->page_gstates.data[i], canvas->page_gstates.data[i]);
    plutogfx_output_stream_printf(canvas->output, ">>\n");

    plutogfx_output_stream_printf(canvas->output, "/Pattern <<\n");
    for(int i = 0; i < canvas->page_patterns.size; i++)
        plutogfx_output_stream_printf(canvas->output, "/P%d %d 0 R\n", canvas->page_patterns.data[i], canvas->page_patterns.data[i]);
    plutogfx_output_stream_printf(canvas->output, ">>\n");

    plutogfx_output_stream_printf(canvas->output, ">>\n");
    pdf_canvas_end_object(canvas);

    pdf_canvas_begin_object(canvas, annots);
    plutogfx_output_stream_printf(canvas->output, "[\n");
    for(int i = 0; i < canvas->page_annotations.size; i++)
        plutogfx_output_stream_printf(canvas->output, "%d 0 R\n", canvas->page_annotations.data[i]);
    plutogfx_output_stream_printf(canvas->output, "]\n");
    pdf_canvas_end_object(canvas);

    pdf_canvas_begin_object(canvas, contents);
    plutogfx_output_stream_printf(canvas->output,
                                  "<<\n"
                                  "/Length %d 0 R\n",
                                  contents_length);
    if(canvas->compression_level)
        plutogfx_output_stream_printf(canvas->output, "/Filter /FlateDecode\n");
    plutogfx_output_stream_printf(canvas->output, ">>\n");

    uint8_t* content;
    uint32_t length = plutogfx_memory_stream_get_content(canvas->stream, &content);

    plutogfx_output_stream_printf(canvas->output, "stream\n");
    length = plutogfx_output_stream_write_compressed(canvas->output, content, length, canvas->compression_level);
    plutogfx_output_stream_printf(canvas->output, "\nendstream\n");
    pdf_canvas_end_object(canvas);

    pdf_canvas_begin_object(canvas, contents_length);
    plutogfx_output_stream_printf(canvas->output, "%d\n", length);
    pdf_canvas_end_object(canvas);
}

void plutogfx_pdf_canvas_new_page(plutogfx_canvas_t* canvas, float width, float height, int resolution)
{
    plutogfx_pdf_canvas_t* pdf_canvas = (plutogfx_pdf_canvas_t*)(canvas);

    pdf_canvas_write_page(pdf_canvas);

    plutogfx_array_clear(&pdf_canvas->page_images);
    plutogfx_array_clear(&pdf_canvas->page_gstates);
    plutogfx_array_clear(&pdf_canvas->page_patterns);
    plutogfx_array_clear(&pdf_canvas->page_fonts);
    plutogfx_array_clear(&pdf_canvas->page_annotations);

    if(pdf_canvas->stream == NULL) {
        pdf_canvas->stream = plutogfx_memory_stream_create();
    } else {
        plutogfx_memory_stream_reset(pdf_canvas->stream);
    }

    const float scale = 72.f / resolution;

    plutogfx_matrix_init(&pdf_canvas->page_matrix, scale, 0, 0, -scale, 0, height);

    pdf_canvas->page_width = width;
    pdf_canvas->page_height = height;

    plutogfx_array_ensure(&pdf_canvas->page_objects, 1);
    pdf_canvas->page_objects.data[pdf_canvas->page_objects.size] = pdf_canvas_request_object(pdf_canvas);
    pdf_canvas->page_objects.size += 1;

    plutogfx_rect_t extents;
    plutogfx_rect_init_size(&extents, ceilf(width / scale), ceilf(height / scale));

    plutogfx_array_clear(&canvas->states);
    canvas->states.data[0].extents = extents;
    canvas->states.size += 1;

    write_pdf_matrix(pdf_canvas->stream, &pdf_canvas->page_matrix);
}

void plutogfx_pdf_canvas_close(plutogfx_canvas_t* canvas)
{
    plutogfx_pdf_canvas_t* pdf_canvas = (plutogfx_pdf_canvas_t*)(canvas);
    if(pdf_canvas->output->closed) {
        return;
    }

    pdf_canvas_write_page(pdf_canvas);
    pdf_canvas_write_trailer(pdf_canvas);

    plutogfx_output_stream_close(pdf_canvas->stream);
    plutogfx_output_stream_close(pdf_canvas->output);
}

void plutogfx_pdf_canvas_set_metadata(plutogfx_canvas_t* canvas, plutogfx_pdf_metadata_t meta, const char* value)
{
    plutogfx_pdf_canvas_t* pdf_canvas = (plutogfx_pdf_canvas_t*)(canvas);

    switch(meta) {
    case PLUTOGFX_PDF_METADATA_TITLE:
        pdf_canvas->title = strdup(value);
        break;
    case PLUTOGFX_PDF_METADATA_AUTHOR:
        pdf_canvas->author = strdup(value);
        break;
    case PLUTOGFX_PDF_METADATA_SUBJECT:
        pdf_canvas->subject = strdup(value);
        break;
    case PLUTOGFX_PDF_METADATA_KEYWORDS:
        pdf_canvas->keywords = strdup(value);
        break;
    case PLUTOGFX_PDF_METADATA_CREATOR:
        pdf_canvas->creator = strdup(value);
        break;
    case PLUTOGFX_PDF_METADATA_PRODUCER:
        pdf_canvas->producer = strdup(value);
        break;
    case PLUTOGFX_PDF_METADATA_CREATION_DATE:
        pdf_canvas->created = strdup(value);
        break;
    case PLUTOGFX_PDF_METADATA_MODIFICATION_DATE:
        pdf_canvas->modified = strdup(value);
        break;
    }
}

void plutogfx_pdf_canvas_set_image_quality(plutogfx_canvas_t* canvas, int quality)
{
    plutogfx_pdf_canvas_t* pdf_canvas = (plutogfx_pdf_canvas_t*)(canvas);
    pdf_canvas->image_quality = PLUTOGFX_CLAMP(quality, 1, 100);
}

void plutogfx_pdf_canvas_set_compression_level(plutogfx_canvas_t* canvas, int level)
{
    plutogfx_pdf_canvas_t* pdf_canvas = (plutogfx_pdf_canvas_t*)(canvas);
    pdf_canvas->compression_level = PLUTOGFX_CLAMP(level, -1, 9);
}
