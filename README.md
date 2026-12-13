# mitsuami C showcase

mitsuami's showcase (`examples/showcase` in mitsuami) written in C, on
[libmitsuami](../libmitsuami). One window lists every example in its
sidebar and shows the chosen one beside it. Each page is built from the C
API alone, with libmitsuami's C helpers (`mitsuami_helpers.h`), as the
Rust page is built with mitsuami's builder.

```sh
cmake -S . -B build -G Ninja
cmake --build build
build/showcase
```

CMake builds libmitsuami from a checkout beside this one. To use another
checkout, pass `-DMITSUAMI_SOURCE_DIR=<path>`. Building needs what
libmitsuami needs: Rust, and GTK 4 on Linux, or Qt 6 and Kirigami with
`-DMITSUAMI_KDE=ON`. The GPU surface page draws on Linux where EGL's,
OpenGL ES's, wayland-egl's and X11's development files are found.

The pages use only the C API's calls and libmitsuami's helpers, through
`src/ui.c`'s small layer: a handler per node, a page's state owned by its
node, and the showcase's page and section layout. Nothing keeps global
state.

When a page needed something the C API lacked, the API gained it: the
showcase decided which parts of the API were added first.

`scripts/capture.sh build/showcase <folder>` saves every page as a PNG.
It runs on a private GTK Broadway display, so it's Linux only.
`ctest` (from the build folder) builds every page that way and fails if
one doesn't: a C API call that fails stops the showcase (its debug
messenger aborts on any error).
`scripts/check-memory.sh build/showcase` does the same under valgrind and
fails on any memory error (minutes). `scripts/check-windows.sh` compiles
every file for Windows with MinGW, for the `_WIN32` code nothing here
runs (pass the build's staged include folder if it isn't
`build/libmitsuami/stage/include`).

Built on Qt (`-DMITSUAMI_KDE=ON`), the same runs use Qt's offscreen
platform instead: `scripts/capture.sh --qt build/showcase shots`, and
`ctest` does that on its own.

All 48 pages are ported, each doing what its Rust page does on every
platform. Their "A platform option" sections set the platform's own
options through its native tweak, as the Rust pages do: GTK's by calling
GTK functions the process already has (`ui_gtk_add_class`,
`ui_gtk_set_int`, `ui_gtk_function`), so the showcase doesn't build
against GTK; AppKit's through the Objective-C runtime; Qt Quick's and
WinUI's by property name, through the C API's
`mimiSetQt*PropertyROP` and `mimiSetWinUiPropertyROP`. What a page does
differently from its Rust page, if anything, is at the top of its file.

The GPU surface page draws the Rust page's scene, `scene.wgsl` ported to
GLSL (`src/pages/gpu_scene.glsl`; `scripts/gen-gpu-scene.py` writes
`gpu_scene.h` from it), with OpenGL from a render thread: EGL on Wayland
or X11, with GTK or Qt (it needs their development files; without them
it only says so), WGL on Windows and an OpenGL 4.1 context on macOS.

Only Linux has run, on GTK and on Qt. The Windows code compiles with
MinGW; the macOS code has only been checked against stand-in Objective-C
headers. Neither has run.

`SHOWCASE_PAGE=<title>` opens the showcase on that page (on a Broadway
display, that page then takes no input: open it from the sidebar).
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
