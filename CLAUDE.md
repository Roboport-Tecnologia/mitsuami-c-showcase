# mitsuami C showcase

mitsuami's Rust showcase, page by page, in C99 on libmitsuami
(`../libmitsuami`, which builds `../mitsuami`'s C ABI).

- Port a page from `../mitsuami/crates/mitsuami/examples/<name>.rs`: same
  sections, same order, same text. A file in `src/pages/`, declared in
  `src/pages.h`, listed in `src/main.c`. Say at the top of the file what's
  left out and why.
- When a page needs something the C ABI lacks, add it to mitsuami-ffi
  (`../mitsuami`, branch `c-api`): follow mitsuami's CLAUDE.md, add a test
  in `tests/ffi.rs`, regenerate the header, and update its row in
  `docs/ARCHITECTURE.md`. A page waits until the ABI has what it needs:
  there's no placeholder page.
- `src/ui.c` holds small helpers over the ABI. Pages keep their state in
  file-level statics and reset them when they're built, since a page is
  built again each time it's shown.
- A page's "A platform option" sets the GTK option the Rust page's GTK
  tweak sets, through `mitsuami_set_native_tweak`: `ui_gtk_add_class`,
  `ui_gtk_set_int`, or a tweak of its own calling `ui_gtk_function`'s
  pointers. Look GTK up in the process rather than build against it, and
  say "GTK only" where it isn't there. A tweak runs again after each prop
  change: keep it idempotent.
- A native tweak is also a probe: hand it a function that prints the
  widget's tree or size, to see what GTK made of a node.
- Check a page by eye: `scripts/capture.sh build/showcase <folder>`, then
  look at `<folder>/NN.png` (NN is the page's place in the sidebar).
  Captures are cut at the window's height: look at a page's end live.
- `scripts/check-memory.sh build/showcase` captures every page under
  valgrind and fails on any memory error: run it after touching a page's
  callbacks or lifetimes (minutes).
- Builds clean with `-Wall -Wextra -pedantic`, with GCC and clang;
  `scripts/check-windows.sh` compiles every file for Windows (MinGW), for
  the `_WIN32` paths. Nothing has run on macOS or Windows.
- `SHOWCASE_PAGE=<title>` opens the showcase on a page. To click through
  the whole window, run it on a Broadway display and drive
  `http://127.0.0.1:<8080 + display>` with Playwright by coordinates.
- Commits: imperative, plain subjects. Tags are signed.
