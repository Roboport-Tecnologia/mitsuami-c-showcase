#!/bin/sh
# Captures every page with the showcase running under valgrind, and fails
# if valgrind reports an error (a read of freed memory, a bad free, a
# use of an uninitialised value) in the showcase, libmitsuami or the
# toolkit under them. Linux, with GTK's Broadway server; slow (minutes).
#
#   scripts/check-memory.sh <showcase binary>
set -eu
here=$(cd "$(dirname "$0")" && pwd)
showcase=$(cd "$(dirname "$1")" && pwd)/$(basename "$1")
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
wrapper="$out/showcase"
cat >"$wrapper" <<WRAP
#!/bin/sh
exec valgrind --error-exitcode=99 --num-callers=30 --log-file="$out/valgrind.%p.log" "$showcase" "\$@"
WRAP
chmod +x "$wrapper"
status=0
"$here/capture.sh" "$wrapper" "$out/pages" >"$out/showcase.log" 2>&1 || status=$?
errors=$(grep -h 'ERROR SUMMARY' "$out"/valgrind.*.log | sed 's/^==[0-9]*== //')
echo "$errors"
case "$errors" in
"ERROR SUMMARY: 0 errors"*) ;;
*)
    grep -h -A30 -E 'Invalid|uninitialised|free' "$out"/valgrind.*.log | head -60
    exit 1
    ;;
esac
pages=$(grep -o '{"[^"]*", page_' "$here/../src/main.c" | wc -l)
captured=$(ls "$out/pages" | grep -c '\.png$' || true)
if [ "$status" -ne 0 ] || [ "$captured" -ne "$pages" ]; then
    echo "captured $captured of $pages pages:"
    grep -v Gtk-WARNING "$out/showcase.log" | tail -20
    exit 1
fi
echo "all $pages pages clean"
