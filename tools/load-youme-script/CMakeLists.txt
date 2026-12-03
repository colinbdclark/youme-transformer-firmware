cmake_minimum_required(VERSION 3.13)

project(load-youme-script CXX)

set(REPOSITORY_DIR ${CMAKE_CURRENT_LIST_DIR}/../..)

find_package(PkgConfig REQUIRED)
pkg_check_modules(RTMIDI REQUIRED IMPORTED_TARGET rtmidi)

add_executable(load-youme-script main.cpp)
set_target_properties(load-youme-script PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)
target_include_directories(load-youme-script PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}
    ${REPOSITORY_DIR}/include
)
target_include_directories(load-youme-script SYSTEM PRIVATE
    ${REPOSITORY_DIR}/lib/lichen-cpp/include
    ${REPOSITORY_DIR}/lib/tread/include
)
target_compile_options(load-youme-script PRIVATE
    -Wall -Wextra -Wpedantic -Wdouble-promotion -Wshadow -Wconversion
    -Wsign-conversion
)
target_link_libraries(load-youme-script PRIVATE PkgConfig::RTMIDI)
