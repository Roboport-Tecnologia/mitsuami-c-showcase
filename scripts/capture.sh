#!/bin/sh
# Captures every page of the showcase to PNGs in a folder, on a private
# GTK Broadway display (Linux): the desktop's compositor stops drawing a
# window it isn't showing, and GTK captures from what it draws.
#
#   scripts/capture.sh [--qt] <showcase binary> <folder>
#
# --qt: for a showcase built on Qt (MITSUAMI_KDE), on Qt's offscreen
# platform instead.
set -eu
qt=false
if [ "$1" = --qt ]; then
    qt=true
    shift
fi
showcase=$1
out=$2
mkdir -p "$out"
# The File icon page lists this checkout, not the home folder: a few known
# files, and nothing private in the captures.
folder=$(cd "$(dirname "$0")/.." && pwd)
if $qt; then
    QT_QPA_PLATFORM=offscreen SHOWCASE_CAPTURE="$out" SHOWCASE_FOLDER="$folder" "$showcase"
    exit
fi
display=$(( 200 + $$ % 500 ))
gtk4-broadwayd ":$display" --address 127.0.0.1 >/dev/null 2>&1 &
daemon=$!
trap 'kill $daemon 2>/dev/null' EXIT
socket="${XDG_RUNTIME_DIR:-$HOME/.cache}/broadway$((display + 1)).socket"
for _ in $(seq 50); do
    [ -S "$socket" ] && break
    sleep 0.1
done
GDK_BACKEND=broadway BROADWAY_DISPLAY=":$display" GDK_DEBUG=no-portals \
    SHOWCASE_CAPTURE="$out" SHOWCASE_FOLDER="$folder" "$showcase"
