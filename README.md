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

Pages that aren't ported yet say so, and name the API the C ABI still
lacks for them. The showcase decides which parts of the API get added
first.

`scripts/capture.sh build/showcase <folder>` saves every page as a PNG.
It runs on a private GTK Broadway display, so it's Linux only.

## License

MIT or Apache-2.0, at your option.
