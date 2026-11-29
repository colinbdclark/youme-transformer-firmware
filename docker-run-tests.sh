#!/bin/sh

set -eu
cmake -S tests -B build-docker/tests -DCMAKE_BUILD_TYPE=Debug
cmake --build build-docker/tests
ctest --test-dir build-docker/tests --output-on-failure --no-tests=error "$@"
