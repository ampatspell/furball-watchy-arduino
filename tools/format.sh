#!/bin/sh

# Formats the sketch and every C/C++ source under src/ with clang-format (style: .clang-format).
#
# Usage: ./tools/format.sh
cd "$(dirname "$0")/.." || exit 1
find furball-watchy.ino src \( -name '*.ino' -o -name '*.cpp' -o -name '*.h' \) -print0 | xargs -0 clang-format --verbose -i
