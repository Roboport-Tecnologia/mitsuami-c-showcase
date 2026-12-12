# mitsuami C showcase

mitsuami's showcase (`examples/showcase` in mitsuami) written in C, on
[libmitsuami](../libmitsuami). One window lists every example in its
sidebar and shows the chosen one beside it. Each page is built from the C
ABI alone, as the Rust page is built with mitsuami's builder.

```sh
cmake -S . -B build -G Ninja
cmake --build build
build/showcase
```

CMake builds libmitsuami from a checkout beside this one. To use another
checkout, pass `-DMITSUAMI_SOURCE_DIR=<path>`. Building needs what
libmitsuami needs: Rust, and GTK 4 on Linux.

When a page needed something the C ABI lacked, the ABI gained it: the
showcase decided which parts of the API were added first.

`scripts/capture.sh build/showcase <folder>` saves every page as a PNG.
It runs on a private GTK Broadway display, so it's Linux only.
`ctest` (from the build folder) builds every page that way and fails if
one doesn't: a C ABI call that fails stops the showcase.
`scripts/check-memory.sh build/showcase` does the same under valgrind and
fails on any memory error (minutes). `scripts/check-windows.sh` compiles
every file for Windows with MinGW, for the `_WIN32` code nothing here
runs.

Built on Qt (`-DMITSUAMI_KDE=ON`), the same runs use Qt's offscreen
platform instead: `scripts/capture.sh --qt build/showcase shots`, and
`ctest` does that on its own.

All 47 pages are ported. What each leaves out is at the top of its file.
Their "A platform option" sections set GTK's own options through
`mitsuami_set_native_tweak`, calling GTK functions the process already
has (`ui_gtk_add_class`, `ui_gtk_set_int`, `ui_gtk_function`), so the
showcase doesn't build against GTK. On macOS, Windows and with the Qt
build, they say the port sets them on GTK only; the Button page also
sets AppKit's. The GPU surface page draws a simpler scene than the Rust
page's, a shader written for EGL and OpenGL ES on Wayland or X11 (it needs
their development files; without them, and on macOS and Windows, it only
says so).

`SHOWCASE_PAGE=<title>` opens the showcase on that page.
`SHOWCASE_FOLDER=<folder>` starts the File icon page there instead of in
the home folder; `scripts/capture.sh` points it at this checkout.
`SHOWCASE_CAPTURE_WAIT=<ms>` is how long a capture waits for each page to
settle (200 by default). On the Broadway display `capture.sh` uses, which
nobody watches, frames are slow and tables take seconds to size their
cells: use 3000 for captures where they matter.
`SHOWCASE_GPU_CHECK=1` prints the GPU surface page's status, and a pixel
from its first frame.

## License

MIT or Apache-2.0, at your option.
