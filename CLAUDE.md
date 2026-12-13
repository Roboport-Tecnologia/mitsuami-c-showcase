# mitsuami C showcase

mitsuami's Rust showcase, page by page, in C99 on libmitsuami
(`../libmitsuami`, which builds `../mitsuami`'s C API, `mimi*`), written
with its C helpers, `mitsuami_helpers.h`.

- Port a page from `../mitsuami/crates/mitsuami/examples/<name>.rs`: same
  sections, same order, same text. A file in `src/pages/`, declared in
  `src/pages.h`, listed in `src/main.c`. Say at the top of the file what's
  left out and why.
- Use the helpers: constructors that take the parent first
  (`mimiButton(row, "Save", on)`), typed setters (`mimiSetLabel`), event
  casts (`mimiEventAsClicked`), `MIMI_MENU_ITEM`. A raw `mimi*` call only
  where no helper exists (timers, requests, the instance). Nodes are made
  top-down, in their parent.
- When a page needs something the C API lacks, add it to mitsuami-ffi
  (`../mitsuami`, branch `c-api`): follow mitsuami's CLAUDE.md and its
  `crates/mitsuami-ffi/DESIGN.md`. A page waits until the API has what it
  needs: there's no placeholder page.
- No mutable global or file-level state (`static const` is fine). A page
  allocates its state with `ui_new` and gives it to `ui_page`, whose node
  owns it and frees it when the page goes; its `gone` handler undoes what
  the page set outside itself (a menu bar, toolbar items, other windows).
  Handlers get the state through `ui_on(handler, state)` as a node's
  userData. Timers, posts and requests name an owner node (`ui_timer`,
  `ui_post`, `ui_request`) and aren't heard once it's gone.
- `src/ui.c` holds the showcase's own helpers: the per-node handler,
  page and section layout, native tweaks, `ui_trim` as Rust's `trim`.
  `src/paths.c` holds paths as Rust's std has them (WTF-8 and the W calls
  on Windows), for the Files pages. The shell (`src/main.c`) gives a
  page its window and the window's and app's events (`showcase_listen`).
- A page's "A platform option" sets the GTK option the Rust page's GTK
  tweak sets, through `MIMI_ROP_gtk_native`'s `mimiSetGtkTweakROP`:
  `ui_gtk_add_class`, `ui_gtk_set_int`, or a tweak of its own
  (`ui_gtk_tweak`) calling `ui_gtk_function`'s pointers. Look GTK up in
  the process rather than build against it, and say "GTK only" where it
  isn't there. A tweak runs again after each prop change: keep it
  idempotent.
- A native tweak is also a probe: hand it a function that prints the
  widget's tree or size, to see what GTK made of a node.
- Check a page by eye: `scripts/capture.sh build/showcase <folder>`, then
  look at `<folder>/NN.png` (NN is the page's place in the sidebar).
  Captures are cut at the window's height: look at a page's end live.
- `scripts/check-memory.sh build/showcase` captures every page under
  valgrind and fails on any memory error: run it after touching a page's
  callbacks or lifetimes (minutes).
- Laid out by clang-format (`.clang-format`, Google's). Builds clean with
  `-Wall -Wextra -pedantic`, with GCC and clang;
  `scripts/check-windows.sh` compiles every file for Windows (MinGW), for
  the `_WIN32` paths. Nothing has run on macOS or Windows.
- `SHOWCASE_PAGE=<title>` opens the showcase on a page. To click through
  the whole window, run it on a Broadway display and drive
  `http://127.0.0.1:<8080 + display>` with Playwright by coordinates.
- Commits: imperative, plain subjects. Tags are signed.
