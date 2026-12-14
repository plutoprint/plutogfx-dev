project('plutogfx', 'c',
    version: '0.0.1',
    license: 'MIT',
    meson_version: '>=1.3.0',
    default_options: ['c_std=gnu11']
)

plutogfx_deps = []
plutogfx_compile_args = []
plutogfx_c_args = []

cc = meson.get_compiler('c')

if host_machine.endian() == 'big'
    plutogfx_c_args += ['-DPLUTOGFX_BIG_ENDIAN']
endif

math_dep = cc.find_library('m', required: false)
if math_dep.found()
    plutogfx_deps += [math_dep]
endif

plutogfx_deps += dependency('libturbojpeg', required: true)
plutogfx_deps += dependency('libpng', required: true)
plutogfx_deps += dependency('libwebp', required: true)
plutogfx_deps += dependency('zlib', required: true)
plutogfx_deps += dependency('harfbuzz', required: true)
plutogfx_deps += dependency('cairo', required: true)

plutogfx_sources = [
    'plutogfx-canvas.c',
    'plutogfx-error.c',
    'plutogfx-color.c',
    'plutogfx-color-glyph.c',
    'plutogfx-font-subset.c',
    'plutogfx-font.c',
    'plutogfx-image.c',
    'plutogfx-image-canvas.c',
    'plutogfx-matrix.c',
    'plutogfx-otsvg.c',
    'plutogfx-path.c',
    'plutogfx-picture.c',
    'plutogfx-pdf-canvas.c',
    'plutogfx-rect.c',
    'plutogfx-text.c',
    'plutogfx-shader.c',
    'plutogfx-stream.c',
]

plutogfx_lib = static_library('plutogfx', plutogfx_sources,
    dependencies: plutogfx_deps,
    c_args: plutogfx_c_args
)

plutogfx_dep = declare_dependency(
    link_with: plutogfx_lib,
    compile_args: plutogfx_compile_args
)

executable('example', 'example.c', dependencies: plutogfx_dep)
executable('color-glyph-example', 'color-glyph-example.c', dependencies: plutogfx_dep)
