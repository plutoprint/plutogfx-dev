#include "plutogfx.h"

#include <stdio.h>

#define EMOJI_FONT "/home/sammycage/Projects/lunasvg_perf_issue-main/fonts/OpenMoji-color-colr0_svg.ttf"

static const uint16_t text[] = u"\U0001F600\U0001F44D\U0001F3FD\U0001F1F3\U0001F1EC❤️\U0001F468‍\U0001F469‍\U0001F467";
static const int text_length = sizeof(text) / sizeof(text[0]) - 1;

static void draw_line(plutogfx_canvas_t* canvas, plutogfx_text_shaper_t* shaper, plutogfx_font_face_t* face,
    float size, float slant, float opacity, float x, float y)
{
    plutogfx_font_t* font = plutogfx_font_create(face, size, slant, 0.f, NULL, 0);
    const plutogfx_text_shape_options_t options = {PLUTOGFX_TEXT_DIRECTION_LTR, NULL, NULL, NULL, 0};

    int num_glyphs = 0;
    const plutogfx_text_shape_glyph_t* shaped = plutogfx_shape_text(shaper, &options, font, text, text_length, 0, text_length, &num_glyphs);

    plutogfx_glyph_t glyphs[64];
    for(int i = 0; i < num_glyphs && i < 64; i++) {
        glyphs[i].index = shaped[i].index;
        glyphs[i].cluster = shaped[i].cluster;
        glyphs[i].x = x + shaped[i].x_offset;
        glyphs[i].y = y + shaped[i].y_offset;
        x += shaped[i].advance;
    }

    const plutogfx_glyph_run_t glyph_run = {font, text, text_length, glyphs, num_glyphs < 64 ? num_glyphs : 64};
    const plutogfx_paint_t paint = {PLUTOGFX_MAKE_COLOR(0, 0, 0, 1), NULL, opacity, PLUTOGFX_BLEND_MODE_NORMAL};
    plutogfx_canvas_draw_glyphs(canvas, &glyph_run, NULL, &paint);
    plutogfx_font_destroy(font);
}

int main(int argc, char* argv[])
{
    const char* filename = argc > 1 ? argv[1] : "color-glyphs.pdf";
    const char* font_path = argc > 2 ? argv[2] : EMOJI_FONT;

    plutogfx_font_face_t* face = plutogfx_font_face_create_from_file(font_path, 0);
    if(face == NULL) {
        fprintf(stderr, "%s\n", plutogfx_get_error_message());
        return 1;
    }

    printf("has color: %d\n", plutogfx_font_face_has_color(face));

    plutogfx_canvas_t* canvas = plutogfx_pdf_canvas_create(filename, PLUTOGFX_PDF_VERSION_1_7);
    plutogfx_text_shaper_t* shaper = plutogfx_text_shaper_create();

    plutogfx_pdf_canvas_begin_page(canvas, 595, 842, 72);
    draw_line(canvas, shaper, face, 32.f, 0.f, 1.f, 40.f, 80.f);
    draw_line(canvas, shaper, face, 32.f, 0.f, 0.5f, 40.f, 140.f);
    draw_line(canvas, shaper, face, 32.f, -0.25f, 1.f, 40.f, 200.f);
    draw_line(canvas, shaper, face, 64.f, 0.f, 1.f, 40.f, 300.f);
    plutogfx_pdf_canvas_end_page(canvas);

    plutogfx_pdf_canvas_begin_page(canvas, 595, 842, 72);
    draw_line(canvas, shaper, face, 32.f, 0.f, 1.f, 40.f, 80.f);
    plutogfx_pdf_canvas_end_page(canvas);

    plutogfx_text_shaper_destroy(shaper);
    plutogfx_canvas_destroy(canvas);
    plutogfx_font_face_destroy(face);
    printf("wrote %s\n", filename);
    return 0;
}
