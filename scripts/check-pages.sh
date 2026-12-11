#!/bin/sh
# Builds every page in turn, on a private Broadway display, and checks each
# was captured: a page that aborts (a C ABI call failing, which the pages
# treat as a bug) stops the run, and its PNG and the ones after it are
# missing. Linux, with GTK's Broadway server.
#
#   scripts/check-pages.sh <showcase binary>
set -eu
here=$(cd "$(dirname "$0")" && pwd)
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
"$here/capture.sh" "$1" "$out" >/dev/null 2>&1 || { echo "the showcase failed"; exit 1; }
pages=$(grep -c '^    {"' "$here/../src/main.c")
captured=$(ls "$out" | grep -c '\.png$')
if [ "$captured" -ne "$pages" ]; then
    echo "captured $captured of $pages pages"
    exit 1
fi
echo "all $pages pages build"
