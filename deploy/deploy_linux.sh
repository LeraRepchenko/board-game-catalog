#!/usr/bin/env bash
set -euo pipefail

BUILD_DIR="build-cmake"
DIST_DIR="dist"

cmake -S . -B "$BUILD_DIR" -DCMAKE_BUILD_TYPE=Release
cmake --build "$BUILD_DIR" --parallel

mkdir -p "$DIST_DIR"
cp "$BUILD_DIR/BoardGameCatalog" "$DIST_DIR/"

if command -v linuxdeployqt >/dev/null 2>&1; then
    linuxdeployqt "$DIST_DIR/BoardGameCatalog" -appimage
    echo "Готово: AppImage в каталоге dist/"
else
    echo "linuxdeployqt не найден: бинарник лежит в dist/, зависимости нужно собрать вручную."
fi
