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
  top-down, in their parent. Pass a constructor's fields by name past the
  parent, the text and the userData: the generated order changes, and C
  turns a flag into a float field without a word (a list's moveFlags
  once became its estimatedRowHeight, and its rows couldn't be dragged).
  Name an enum field whose value matters even when it's the default: what
  0 means can change (a window's sizing became fit-the-content).
- Don't set the C library's locale: GTK and mitsuami format numbers in the
  user's, as in Rust. A number a page formats itself with printf goes
  through `ui_point`, so it has a point whatever the locale, as Rust's
  `format!` does.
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
- A page's "A platform option" sets what the Rust page's tweak sets on
  each platform, with the Rust page's caption for it:
  - GTK: `ui_gtk_add_class`, `ui_gtk_set_int`, or a tweak of its own
    (`ui_gtk_tweak`) calling `ui_gtk_function`'s pointers. GTK is looked
    up in the process, never built against.
  - AppKit: `ui_appkit_tweak`, with `objc_msgSend` cast to each call's
    exact signature.
  - Qt (`SHOWCASE_KDE`): `ui_qt_tweak`, calling
    `mimiSetQt*PropertyROP`, `mimiFindQtObjectROP` and
    `mimiGetQtObjectPropertyROP`.
  - WinUI: `ui_winui_tweak`, calling `mimiSetWinUiPropertyROP` (a XAML
    property by name, its value in XAML's syntax) and
    `mimiMergeWinUiResourcesROP`. Windows' toolkit is chosen as the app
    starts: `ui_winui_tweak` gives false on Win32, and the caption is then
    `ui_no_winui()`; ask `mimiGetToolkit` for anything else only WinUI
    needs. Linux's is chosen as the showcase is compiled (`SHOWCASE_KDE`),
    and `src/main.c` allows no other.

  A tweak may make no `mimi*` call: look the extension's functions up
  with `ui_proc` while the page is built and hand them to it in the
  page's state. Where a platform's extension isn't there, the caption
  says "This port doesn't set it here." A tweak runs again after each
  prop change: keep it idempotent.
- An icon is `UI_ICON(macos, gtk, kde, windows)`: an SF Symbol, a GTK
  symbolic name, the Breeze name the Rust page uses on KDE, a Segoe
  Fluent glyph.
- A native tweak is also a probe: hand it a function that prints the
  widget's tree or size, to see what GTK made of a node.
- Check a page by eye: `scripts/capture.sh build/showcase <folder>`, then
  look at `<folder>/NN.png` (NN is the page's place in the sidebar).
  Captures are cut at the window's height: look at a page's end live.
- `scripts/check-memory.sh build/showcase` captures every page under
  valgrind and fails on any memory error: run it after touching a page's
  callbacks or lifetimes (minutes).
- A build on Qt (`-DMITSUAMI_KDE=ON`, Qt 6 and Kirigami) runs here too:
  `scripts/check-pages.sh --qt`, `scripts/capture.sh --qt`, or a page
  with `QT_QPA_PLATFORM=offscreen SHOWCASE_PAGE=<title>`. Check every
  KDE option on it.
- The GPU surface page draws with EGL only where its build found EGL's
  development files (`SHOWCASE_EGL`), and not on Broadway or Qt's
  offscreen platform: check it on a private headless compositor (sway),
  never on the user's own display. `src/pages/gpu_scene.h` is generated
  from `gpu_scene.glsl` by `scripts/gen-gpu-scene.py`.
- Laid out by clang-format (`.clang-format`, Google's;
  `.clang-format-ignore` keeps generated files out). Builds clean with
  `-Wall -Wextra -pedantic`, with GCC and clang, also with
  `-DSHOWCASE_KDE` and `-DSHOWCASE_EGL`; `scripts/check-windows.sh
  <stage include folder>` compiles every file for Windows (MinGW), for
  the `_WIN32` paths. Nothing has run on macOS or Windows: their code is
  written to the Rust page's calls and checked by compiling only.
- `SHOWCASE_PAGE=<title>` opens the showcase on a page. To click through
  the whole window, run it on a Broadway display and drive
  `http://127.0.0.1:<8080 + display>` with Playwright by coordinates, in
  one browser session: the showcase loses its display when the browser
  disconnects. On Broadway a page opened with `SHOWCASE_PAGE` takes no
  input (it does in a real window): reach it from the sidebar instead,
  scrolling it with the mouse wheel.
- Commits: imperative, plain subjects. Tags are signed.
