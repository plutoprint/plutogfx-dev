# Add test names here once the library implements what they use
plutogfx_tests = []

foreach name : plutogfx_tests
    test(name, executable(name, name + '.c',
        dependencies: plutogfx_dep,
        install: false
    ))
endforeach
