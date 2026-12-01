project('plutogfx', 'c',
    version: '0.1.0',
    license: 'MIT',
    meson_version: '>=0.64.0',
    default_options: ['c_std=c99', 'warning_level=2']
)

pixman_dep = dependency('pixman-1',
    required: true,
    version: '>=0.42.0',
    default_options: ['default_library=static', 'tests=disabled', 'demos=disabled']
)

freetype_dep = dependency('freetype2',
    required: true,
    default_options: ['default_library=static', 'harfbuzz=disabled', 'brotli=disabled', 'bzip2=disabled', 'png=disabled', 'error_strings=true']
)

png_dep = dependency('libpng',
    required: true,
    default_options: ['default_library=static']
)

zlib_dep = dependency('zlib',
    required: true,
    default_options: ['default_library=static']
)

jpeg_dep = dependency('libjpeg',
    required: true,
    default_options: ['default_library=static', 'tests=disabled']
)

cc = meson.get_compiler('c')
math_dep = cc.find_library('m', required: false)

plutogfx_deps = [
    pixman_dep,
    freetype_dep,
    png_dep,
    zlib_dep,
    jpeg_dep,
    math_dep
]

plutogfx_sources = [
    'source/plutogfx.c',
    'source/plutogfx-matrix.c',
    'source/plutogfx-path.c',
    'source/plutogfx-shader.c',
    'source/plutogfx-image.c',
    'source/plutogfx-font.c',
    'source/plutogfx-canvas.c',
    'source/plutogfx-image-canvas.c',
    'source/plutogfx-pdf-canvas.c',
    'source/plutogfx-recording-canvas.c'
]

plutogfx_c_args = ['-DPLUTOGFX_BUILD']
plutogfx_c_args += cc.get_supported_arguments(
    '-Wno-unused-parameter',
    '-Wno-unused-function'
)

plutogfx_link_args = []
if host_machine.system() == 'darwin'
    plutogfx_link_args += ['-Wl,-exported_symbol,_plutogfx_*']
else
    plutogfx_link_args += cc.get_supported_link_arguments('-Wl,--exclude-libs,ALL')
endif

plutogfx_compile_args = []
if get_option('default_library') == 'static'
    plutogfx_compile_args += ['-DPLUTOGFX_BUILD_STATIC']
    plutogfx_c_args += ['-DPLUTOGFX_BUILD_STATIC']
endif

plutogfx_lib = library('plutogfx', plutogfx_sources,
    include_directories: include_directories('include', 'source'),
    version: meson.project_version(),
    dependencies: plutogfx_deps,
    c_args: plutogfx_c_args,
    link_args: plutogfx_link_args,
    gnu_symbol_visibility: 'hidden',
    install: true
)

plutogfx_dep = declare_dependency(
    link_with: plutogfx_lib,
    include_directories: include_directories('include'),
    compile_args: plutogfx_compile_args
)

meson.override_dependency('plutogfx', plutogfx_dep)
install_headers('include/plutogfx.h', subdir: 'plutogfx')

pkgmod = import('pkgconfig')
pkgmod.generate(plutogfx_lib,
    name: 'PlutoGFX',
    description: '2D graphics library with image and PDF backends',
    filebase: 'plutogfx',
    subdirs: 'plutogfx',
    extra_cflags: plutogfx_compile_args
)

if not get_option('examples').disabled()
    subdir('examples')
endif

if not get_option('tests').disabled()
    subdir('tests')
endif
