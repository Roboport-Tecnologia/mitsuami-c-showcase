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
  `docs/ARCHITECTURE.md`. Otherwise leave the page as a placeholder that
  names what's missing.
- `src/ui.c` holds small helpers over the ABI. Pages keep their state in
  file-level statics and reset them when they're built, since a page is
  built again each time it's shown.
- Check a page by eye: `scripts/capture.sh build/showcase <folder>`, then
  look at `<folder>/NN.png` (NN is the page's place in the sidebar).
- Builds clean with `-Wall -Wextra -pedantic`, with GCC and clang;
  `scripts/check-windows.sh` compiles every file for Windows (MinGW), for
  the `_WIN32` paths. Nothing has run on macOS or Windows.
- `SHOWCASE_PAGE=<title>` opens the showcase on a page. To click through
  the whole window, run it on a Broadway display and drive
  `http://127.0.0.1:<8080 + display>` with Playwright by coordinates.
- Commits: imperative, plain subjects. Tags are signed.
