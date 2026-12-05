#!/bin/sh

# Counts lines of code in the sketch, src/ and tools/ with cloc (Homebrew), leaving out src/generated/ (bitmaps and the font, made by
# tools). Extra arguments go to cloc, e.g. --by-file.
#
# Usage: ./tools/cloc.sh [cloc options]
cd "$(dirname "$0")/.." || exit 1
exec cloc --fullpath --not-match-d='src/generated' "$@" furball-watchy.ino src tools
