#!/bin/sh
# Compiles every source file as Windows would (MinGW, -fsyntax-only), for
# the #ifdef _WIN32 paths nothing here runs. Needs x86_64-w64-mingw32-gcc
# and the headers a CMake build staged.
#
#   scripts/check-windows.sh [include folder, by default build's]
set -eu
here=$(cd "$(dirname "$0")/.." && pwd)
include=${1:-$here/build/libmitsuami/stage/include}
status=0
for f in "$here"/src/*.c "$here"/src/pages/*.c; do
    x86_64-w64-mingw32-gcc -std=c99 -Wall -Wextra -pedantic -Werror -fsyntax-only \
        -I"$here/src" -I"$include" "$f" || status=1
done
[ $status = 0 ] && echo "every file compiles for Windows"
exit $status
