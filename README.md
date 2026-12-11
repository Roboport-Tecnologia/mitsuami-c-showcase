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

A page that isn't ported says so, and names the API the C ABI still
lacks for it. The showcase decides which parts of the API get added
first.

`scripts/capture.sh build/showcase <folder>` saves every page as a PNG.
It runs on a private GTK Broadway display, so it's Linux only.
`ctest` (from the build folder) builds every page that way and fails if
one doesn't: a C ABI call that fails stops the showcase.

46 of the 47 pages are ported. The GPU surface page still needs the C ABI
to hand out a surface's raw window handles and its input. What each page
leaves out is at the top of its file: mostly the raw platform settings,
which need `Tweak`.

## License

MIT or Apache-2.0, at your option.
