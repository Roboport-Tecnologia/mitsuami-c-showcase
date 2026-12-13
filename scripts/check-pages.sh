#!/bin/sh
# Builds every page in turn, on a private Broadway display, and checks each
# was captured: a page that aborts (a C API call failing, which the pages
# treat as a bug) stops the run, and its PNG and the ones after it are
# missing. Linux, with GTK's Broadway server.
#
#   scripts/check-pages.sh [--qt] <showcase binary>
#
# --qt: for a showcase built on Qt, on Qt's offscreen platform.
set -eu
qt=
if [ "$1" = --qt ]; then
    qt=--qt
    shift
fi
here=$(cd "$(dirname "$0")" && pwd)
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
log="$out/showcase.log"
"$here/capture.sh" $qt "$1" "$out" >"$log" 2>&1 || { echo "the showcase failed:"; grep -v Gtk-WARNING "$log" | tail -20; exit 1; }
pages=$(grep -o '{"[^"]*", page_' "$here/../src/main.c" | wc -l)
captured=$(ls "$out" | grep -c '\.png$')
if [ "$captured" -ne "$pages" ]; then
    echo "captured $captured of $pages pages:"
    grep -v Gtk-WARNING "$log" | tail -20
    exit 1
fi
echo "all $pages pages build"
