#!/bin/bash
# 开发期：在仓库内构建并运行（CMake）
set -e
REPO="$(cd "$(dirname "$0")/.." && pwd)"
cd "$REPO"
cmake -S . -B build/dev -DCMAKE_BUILD_TYPE=Release >/dev/null
cmake --build build/dev -j"$(nproc)" >/dev/null
exec ./build/dev/dde-plugin-manager "$@"
