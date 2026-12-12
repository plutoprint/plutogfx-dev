#include "plutogfx-otsvg.h"

#include <stdlib.h>
#include <stdio.h>

int main(void)
{
    plutogfx_canvas_t* canvas = plutogfx_pdf_canvas_create("hello.pdf", PLUTOGFX_PDF_VERSION_1_7);

    plutogfx_pdf_canvas_set_compression_level(canvas, -1);
    plutogfx_pdf_canvas_set_metadata(canvas, PLUTOGFX_PDF_METADATA_PRODUCER, "Samuel Ugochukwu");

    plutogfx_pdf_canvas_begin_page(canvas, 595, 842, 96);

    plutogfx_otsvg_document_t* document = plutogfx_otsvg_document_load_from_file("/home/sammycage/Downloads/plutogfx-image-test.svg", 595, 842);
    if(document == NULL) {
        printf("%s\n", plutogfx_get_error_message());
        return EXIT_FAILURE;
    }

    plutogfx_matrix_t matrix;
    plutogfx_matrix_init_scale(&matrix, 1, 1);

    if(!plutogfx_otsvg_document_render(document, NULL, canvas, &matrix, NULL, NULL, NULL)) {
        printf("plutogfx_otsvg_document_load_from_file failed\n");
        return EXIT_FAILURE;
    }

    plutogfx_otsvg_document_destroy(document);
    plutogfx_pdf_canvas_end_page(canvas);
    plutogfx_canvas_destroy(canvas);
    return 0;
}
