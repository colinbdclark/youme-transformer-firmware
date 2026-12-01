cmake_minimum_required(VERSION 3.13)
project(js-stdlib-generator C)

# Generate Micro QuickJS's Atoms Table
add_executable(generate-mquickjs-atoms
    ${MQUICKJS_PATH}/mqjs_stdlib.c
    ${MQUICKJS_PATH}/mquickjs_build.c
    ${MQUICKJS_PATH}/cutils.c
)
target_include_directories(generate-mquickjs-atoms PRIVATE ${MQUICKJS_PATH})
target_compile_options(generate-mquickjs-atoms PRIVATE -Wall -O2)

# Generate the JavaScript standard library bindings
add_executable(generate-js-stdlib
    generate-js-stdlib.c
    ${MQUICKJS_PATH}/mquickjs_build.c
    ${MQUICKJS_PATH}/cutils.c
)
target_include_directories(generate-js-stdlib PRIVATE ${MQUICKJS_PATH})
target_compile_options(generate-js-stdlib PRIVATE -Wall -O2)

# Turn off -Wmissing-field-initializers because Micro QuickJS's JS_PROP_END, JS_PROP_UNDEFINED_DEF, and JS_PROP_NULL_DEF macros have struct fields without initializers.
set_source_files_properties(generate-js-stdlib.c PROPERTIES COMPILE_OPTIONS "-Wextra;-Wpedantic;-Wdouble-promotion;-Wshadow;-Wconversion;-Wsign-conversion;-Wno-missing-field-initializers")
