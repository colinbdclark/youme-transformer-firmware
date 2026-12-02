cmake_minimum_required(VERSION 3.13)

set(NAME youme-transformer)

set(PICO_PLATFORM rp2350)
set(PICO_BOARD youme_transformer)
set(PICO_BOARD_HEADER_DIRS ${CMAKE_CURRENT_LIST_DIR}/boards)

# Set the default build type to Debug if not specified
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

# Specify the compiler to use
if(DEFINED ENV{PICO_TOOLCHAIN_PATH})
    set(CMAKE_C_COMPILER "$ENV{PICO_TOOLCHAIN_PATH}/bin/arm-none-eabi-gcc")
    set(CMAKE_CXX_COMPILER "$ENV{PICO_TOOLCHAIN_PATH}/bin/arm-none-eabi-g++")
endif()

# Set up the Pico SDK
set(PICO_SDK_PATH ${CMAKE_CURRENT_SOURCE_DIR}/lib/pico-sdk)
include(${PICO_SDK_PATH}/external/pico_sdk_import.cmake)
include(${PICO_SDK_PATH}/pico_sdk_init.cmake)

set(PICO_PIO_USB_PATH ${CMAKE_CURRENT_LIST_DIR}/lib/pico-pio-usb)
set(PICO_TINYUSB_PATH ${CMAKE_CURRENT_LIST_DIR}/lib/tinyusb)

# Compiler settings
project(${NAME} C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 20)
add_compile_options(-Wall)

pico_sdk_init()

add_subdirectory(${CMAKE_CURRENT_LIST_DIR}/lib/midi_uart_lib)
add_subdirectory(${PICO_PIO_USB_PATH})
add_subdirectory(${CMAKE_CURRENT_LIST_DIR}/lib/signaletic-midi-parser)
add_subdirectory(${CMAKE_CURRENT_LIST_DIR}/lib/on-device-testing)
add_subdirectory(${CMAKE_CURRENT_LIST_DIR}/lib/tread/drivers/rp-pico tread)

set(MQUICKJS_PATH ${CMAKE_CURRENT_LIST_DIR}/lib/mquickjs)

# Geneate Micro QuickJS JavaScript Standard Library and Bindings
include(ExternalProject)

ExternalProject_Add(js_stdlib_generator
    SOURCE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/src/code-generation
    BINARY_DIR ${CMAKE_CURRENT_BINARY_DIR}/js_stdlib_generator
    CMAKE_ARGS -DMQUICKJS_PATH=${MQUICKJS_PATH}
    BUILD_ALWAYS TRUE
    BUILD_BYPRODUCTS
        ${CMAKE_CURRENT_BINARY_DIR}/js_stdlib_generator/generate-js-stdlib
        ${CMAKE_CURRENT_BINARY_DIR}/js_stdlib_generator/generate-mquickjs-atoms
    INSTALL_COMMAND ""
)

add_custom_command(
    OUTPUT ${CMAKE_CURRENT_SOURCE_DIR}/include/js-stdlib-table.h
    COMMAND ${CMAKE_CURRENT_BINARY_DIR}/js_stdlib_generator/generate-js-stdlib -m32
        > ${CMAKE_CURRENT_SOURCE_DIR}/include/js-stdlib-table.h
    DEPENDS
        js_stdlib_generator
        ${CMAKE_CURRENT_BINARY_DIR}/js_stdlib_generator/generate-js-stdlib
    COMMENT "Generating include/js-stdlib-table.h"
    VERBATIM
)

add_custom_command(
    OUTPUT ${CMAKE_CURRENT_SOURCE_DIR}/include/mquickjs_atom.h
    COMMAND ${CMAKE_CURRENT_BINARY_DIR}/js_stdlib_generator/generate-mquickjs-atoms -a -m32
        > ${CMAKE_CURRENT_SOURCE_DIR}/include/mquickjs_atom.h
    DEPENDS
        js_stdlib_generator
        ${CMAKE_CURRENT_BINARY_DIR}/js_stdlib_generator/generate-mquickjs-atoms
    COMMENT "Generating include/mquickjs_atom.h"
    VERBATIM
)

add_custom_target(js_stdlib_table
    DEPENDS
        ${CMAKE_CURRENT_SOURCE_DIR}/include/js-stdlib-table.h
        ${CMAKE_CURRENT_SOURCE_DIR}/include/mquickjs_atom.h
)

add_library(mquickjs STATIC
    ${MQUICKJS_PATH}/mquickjs.c
    ${MQUICKJS_PATH}/dtoa.c
    ${MQUICKJS_PATH}/libm.c
    ${MQUICKJS_PATH}/cutils.c
)

target_include_directories(mquickjs SYSTEM PUBLIC ${MQUICKJS_PATH})
target_include_directories(mquickjs PUBLIC ${CMAKE_CURRENT_LIST_DIR}/include)

target_compile_options(mquickjs PRIVATE -Wno-format)

set_source_files_properties(${MQUICKJS_PATH}/libm.c PROPERTIES COMPILE_OPTIONS -UNDEBUG)

set(SOURCE_FILES
    src/main.cpp
    src/usb-midi-host-port.cpp
    src/usb-midi-device-port.cpp
    src/usb_descriptors.c
    src/js-stdlib.c
)

add_executable(${NAME}
    ${SOURCE_FILES}
)

add_dependencies(${NAME} js_stdlib_table)

set(BUILT_IN_SCRIPT ${CMAKE_CURRENT_LIST_DIR}/scripts/forward.js CACHE FILEPATH "The JavaScript file to be compiled into the firmware")
include(src/code-generation/script-header.cmake)
configure_script_header(${BUILT_IN_SCRIPT} ${CMAKE_CURRENT_BINARY_DIR}/include/built-in-script.h BUILT_IN_SCRIPT)

set_source_files_properties(${SOURCE_FILES} PROPERTIES COMPILE_OPTIONS "-Wextra;-Wpedantic;-Wdouble-promotion;-Wshadow;-Wconversion;-Wsign-conversion")

target_include_directories(${NAME} PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}/include
    ${CMAKE_CURRENT_BINARY_DIR}/include
)

target_include_directories(${NAME} SYSTEM PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}/lib/tread/include
    ${CMAKE_CURRENT_LIST_DIR}/lib/tread/drivers/rp-pico/include
)

target_link_libraries(${NAME}
    pico_bootsel_via_double_reset
    on_device_testing_pico_usb_reset
    pico_pio_usb
    pico_stdlib
    pico_unique_id
    ring_buffer_lib
    midi_uart_lib
    tinyusb_device
    tinyusb_host
    mquickjs
    signaletic_midi_parser
    tread
)

target_compile_definitions(${NAME} PRIVATE PIO_USB_USE_TINYUSB)

pico_add_extra_outputs(${NAME})

install(FILES
    ${CMAKE_CURRENT_BINARY_DIR}/${NAME}.uf2
    ${CMAKE_CURRENT_LIST_DIR}/README.md
    DESTINATION .
)

set(CPACK_INCLUDE_TOPLEVEL_DIRECTORY OFF)
set(CPACK_GENERATOR "ZIP" "TGZ")
include(CPack)

# Mark TinyUSB includes as system headers
# To suppress warnings when -Wextra is set.
if(TARGET tinyusb_common_base)
    get_target_property(TINYUSB_INCLUDES tinyusb_common_base INTERFACE_INCLUDE_DIRECTORIES)
    target_include_directories(tinyusb_common_base SYSTEM INTERFACE ${TINYUSB_INCLUDES})
endif()

if(TARGET tinyusb_device)
    get_target_property(TINYUSB_INCLUDES tinyusb_device INTERFACE_INCLUDE_DIRECTORIES)
    target_include_directories(tinyusb_device SYSTEM INTERFACE ${TINYUSB_INCLUDES})
endif()

if(TARGET tinyusb_host)
    get_target_property(TINYUSB_INCLUDES tinyusb_host INTERFACE_INCLUDE_DIRECTORIES)
    target_include_directories(tinyusb_host SYSTEM INTERFACE ${TINYUSB_INCLUDES})
endif()
