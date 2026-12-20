#!/usr/bin/env bash
# Compile and run the portable core unit tests on the host.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD="$ROOT/build/host"
mkdir -p "$BUILD"

CXX="${CXX:-g++}"
PKG_CFLAGS="$(pkg-config --cflags cairo freetype2)"
PKG_LIBS="$(pkg-config --libs cairo freetype2)"

CORE_SRCS=("$ROOT"/core/src/*.cpp)
"$CXX" -std=c++17 -O2 -Wall -Wextra -I"$ROOT/core/include" $PKG_CFLAGS \
  "${CORE_SRCS[@]}" "$ROOT/core/tests/test_main.cpp" -o "$BUILD/wb_tests" $PKG_LIBS
"$BUILD/wb_tests"
