#!/bin/sh

set -eu
ROOT="$(cd "$(dirname "$0")" && pwd)"
BUILD_DIR="${ROOT}/build/load-youme-script"

cmake -S "${ROOT}/tools/load-youme-script" -B "${BUILD_DIR}" -DCMAKE_BUILD_TYPE=Release > /dev/null
cmake --build "${BUILD_DIR}" > /dev/null
"${BUILD_DIR}/load-youme-script" "$@"
