/* Image, as mitsuami's examples/image.rs:
   - images from pixels (at 1× and at 2×) and from a file, at their own
     size;
   - live pixels: an image the app draws again as a slider moves, as a
     preview does;
   - a playground: fit a picture into a frame of another shape.
   - a raw platform setting: GTK's content-fit cover, AppKit's photo frame,
     Qt Quick's smooth off, WinUI's Stretch UniformToFill (untested: only
   compiled). */

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#include <windows.h>
#else
#include <sys/stat.h>
#endif
#if defined(__APPLE__)
#include <objc/message.h>
#include <objc/runtime.h>
#endif
#if defined(SHOWCASE_KDE)
#include <mitsuami/mitsuami_rop_qt_native.h>
#endif
#if defined(_WIN32)
#include <mitsuami/mitsuami_rop_winui_native.h>
#endif

#include "pages.h"

extern const unsigned char blue_red_png[];
extern const size_t blue_red_png_len;

enum { RINGS = 96 };

typedef struct {
  MimiNode rings_image, fitted;
  uint8_t ring_pixels[RINGS * RINGS * 4];
#if defined(SHOWCASE_KDE)
  /* Looked up as the page is built: a tweak can make no mimi calls. */
  PFN_mimiSetQtBoolPropertyROP set_bool;
#elif defined(_WIN32)
  /* Looked up as the page is built: a tweak can make no mimi calls. */
  PFN_mimiSetWinUiPropertyROP set_property;
#endif
} State;

/* A checkerboard of `square`-pixel squares, in `out`. */
static void checkerboard(uint8_t* out, uint32_t width, uint32_t height,
                         uint32_t square, const uint8_t a[4],
                         const uint8_t b[4]) {
  for (uint32_t y = 0; y < height; y++)
    for (uint32_t x = 0; x < width; x++)
      memcpy(out + (y * width + x) * 4,
             (x / square + y / square) % 2 == 0 ? a : b, 4);
}

/* Rings around the middle, `phase` turning them. */
static void rings(uint8_t* out, uint32_t size, double phase) {
  double middle = size / 2.0;
  for (uint32_t y = 0; y < size; y++)
    for (uint32_t x = 0; x < size; x++) {
      double distance =
          sqrt((x - middle) * (x - middle) + (y - middle) * (y - middle));
      double wave = (sin(distance / 6.0 - phase) + 1.0) / 2.0;
      uint8_t* p = out + (y * size + x) * 4;
      p[0] = (uint8_t)(40.0 + 200.0 * wave);
      p[1] = 80;
      p[2] = (uint8_t)(240.0 - 200.0 * wave);
      p[3] = 255;
    }
}

static void set_pixels(MimiNode image, const uint8_t* rgba, uint32_t width,
                       uint32_t height, float scale) {
  MimiImagePixels pixels = {.type = MIMI_TYPE_IMAGE_PIXELS,
                            .width = width,
                            .height = height,
                            .rowPitch = width * 4,
                            .scale = scale,
                            .data = rgba};
  mimiSetImagePixels(image, &pixels);
}

static MimiNode image(MimiNode parent, const char* label, const uint8_t* rgba,
                      uint32_t width, uint32_t height, float scale) {
  MimiNode node = mimiImage(parent);
  mimiSetLabel(node, label);
  set_pixels(node, rgba, width, height, scale);
  return node;
}

static const char png_name[] = "mitsuami-example-blue-red-20x10.png";

static void write_failed(void) {
  fprintf(stderr, "showcase: can't write the example PNG\n");
  abort();
}

#if defined(_WIN32)
/* The built-in PNG, written out in the temporary folder (GetTempPathW, as
   Rust's temp_dir), the folder made first. Its path, in UTF-8. */
static char* png_file(void) {
  DWORD length = GetTempPathW(0, NULL);
  if (length == 0) write_failed();
  size_t name = UI_LEN(png_name);
  wchar_t* path = ui_new((length + name) * sizeof *path);
  DWORD folder = GetTempPathW(length, path);
  if (folder == 0 || folder >= length) write_failed();
  /* Each folder down to it, as create_dir_all: one that can't be made
     shows as the file not opening. */
  for (DWORD i = 1; i < folder; i++)
    if ((path[i] == L'\\' || path[i] == L'/') && path[i - 1] != L':') {
      wchar_t kept = path[i];
      path[i] = 0;
      CreateDirectoryW(path, NULL);
      path[i] = kept;
    }
  for (size_t i = 0; i < name; i++) path[folder + i] = (wchar_t)png_name[i];
  FILE* file = _wfopen(path, L"wb");
  if (!file) write_failed();
  bool written =
      fwrite(blue_red_png, 1, blue_red_png_len, file) == blue_red_png_len;
  if (fclose(file) != 0 || !written) write_failed();
  int size = WideCharToMultiByte(CP_UTF8, 0, path, -1, NULL, 0, NULL, NULL);
  if (size <= 0) write_failed();
  char* utf8 = ui_new((size_t)size);
  WideCharToMultiByte(CP_UTF8, 0, path, -1, utf8, size, NULL, NULL);
  free(path);
  return utf8;
}
#else
/* The built-in PNG, written out where only this user can plant a file at
   its name: the cache folder on Linux, whose temporary folder is shared,
   and $TMPDIR on macOS, as Rust's temp_dir. The folder is made first, as
   create_dir_all. Its path. */
static char* png_file(void) {
#if defined(__APPLE__)
  const char* tmp = getenv("TMPDIR");
  const char* folder = tmp && tmp[0] ? tmp : "/tmp";
  const char* under = "";
#else
  const char *cache = getenv("XDG_CACHE_HOME"), *folder, *under;
  if (cache && cache[0] == '/') {
    folder = cache;
    under = "";
  } else {
    folder = getenv("HOME");
    if (!folder) write_failed();
    under = "/.cache";
  }
#endif
  size_t length = strlen(folder) + strlen(under);
  char* path = ui_new(length + 1 + sizeof png_name);
  strcpy(path, folder);
  strcat(path, under);
  /* Each folder down to it: one that can't be made shows as the file not
     opening. */
  for (size_t i = 1; i <= length; i++)
    if (path[i] == '/' || path[i] == 0) {
      char kept = path[i];
      path[i] = 0;
      mkdir(path, 0777);
      path[i] = kept;
    }
  strcat(path, "/");
  strcat(path, png_name);
  FILE* file = fopen(path, "wb");
  if (!file) write_failed();
  bool written =
      fwrite(blue_red_png, 1, blue_red_png_len, file) == blue_red_png_len;
  if (fclose(file) != 0 || !written) write_failed();
  return path;
}
#endif

/* A column for a picture and the caption under it. */
static MimiNode captioned(MimiNode row) {
  return mimiColumn(row, .gap = UI_SP(XS), .alignItems = MIMI_ALIGN_START);
}

static void gallery(MimiNode page) {
  static const uint8_t blue[4] = {40, 90, 200, 255},
                       light[4] = {240, 240, 240, 255};
  uint8_t board[64 * 64 * 4];
  checkerboard(board, 64, 64, 8, blue, light);
  MimiNode section = ui_section(page, "At their own size");
  MimiNode row =
      mimiRow(section, .gap = UI_SP(LG), .alignItems = MIMI_ALIGN_END);
  MimiNode one = captioned(row);
  image(one, "Pixels at 1\xC3\x97", board, 64, 64, 1);
  ui_caption(one, "64 px at 1\xC3\x97");
  /* Half the points, each pixel its own on a 2× display. */
  MimiNode two = captioned(row);
  image(two, "Pixels at 2\xC3\x97", board, 64, 64, 2);
  ui_caption(two, "64 px at 2\xC3\x97");
  MimiNode png = captioned(row);
  MimiNode file = mimiImage(png);
  mimiSetLabel(file, "A PNG file");
  char* path = png_file();
  mimiSetImageFile(file, path);
  free(path);
  ui_caption(png, "A PNG file");
}

static void phase_changed(void* user, MimiNode node,
                          const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  const MimiEventDataNumberChanged* changed = mimiEventAsNumberChanged(event);
  if (!changed) return;
  rings(s->ring_pixels, RINGS, changed->value / 10.0);
  set_pixels(s->rings_image, s->ring_pixels, RINGS, RINGS, 1);
}

/* Pixels the app makes again whenever what they show changes. */
static void live(State* s, MimiNode page) {
  MimiNode section = ui_section(page, "Live pixels");
  MimiNode row = ui_row(section, MIMI_SPACING_MD);
  rings(s->ring_pixels, RINGS, 0);
  s->rings_image = image(row, "Rings", s->ring_pixels, RINGS, RINGS, 1);
  MimiNode phase = mimiSlider(row, ui_on(phase_changed, s), .grow = 1);
  mimiSetLabel(phase, "Phase");
  mimiSetNumberRange(phase, 0, 100, 0);
}

static void fit_chosen(void* user, MimiNode node,
                       const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  const MimiEventDataSelectionChanged* chosen =
      mimiEventAsSelectionChanged(event);
  if (chosen) mimiSetImageFit(s->fitted, (MimiImageFit)chosen->index);
}

/* A picture in a wide frame, fitted as chosen. */
static void playground(State* s, MimiNode page) {
  static const char* const fits[] = {"Contain", "Stretch"};
  static const uint8_t red[4] = {200, 60, 60, 255},
                       light[4] = {240, 240, 240, 255};
  uint8_t red_board[64 * 64 * 4];
  checkerboard(red_board, 64, 64, 8, red, light);
  MimiNode section = ui_section(page, "Try it");
  MimiNode row = ui_row(section, MIMI_SPACING_MD);
  mimiText(row, "Fit");
  MimiNode fit = mimiSelect(row, ui_on(fit_chosen, s));
  mimiSetLabel(fit, "Fit");
  mimiSetOptions(fit, UI_LEN(fits), fits);
  mimiSetSelected(fit, 0);
  s->fitted = mimiImage(section, .width = UI_PT(240), .height = UI_PT(80));
  mimiSetLabel(s->fitted, "Fitted");
  set_pixels(s->fitted, red_board, 64, 64, 1);
}

/* The platform's own setting for the image, past mitsuami's props. It runs
   again when they change, so it has to be idempotent. */
#if defined(__APPLE__)
static void tweak(MimiNode node, void* view, void* user) {
  (void)node;
  (void)user;
  /* NSImageFramePhoto */
  ((void (*)(void*, SEL, unsigned long))objc_msgSend)(
      view, sel_registerName("setImageFrameStyle:"), 1);
}
#elif defined(SHOWCASE_KDE)
static void tweak(MimiNode node, void* item, void* user) {
  (void)node;
  PFN_mimiSetQtBoolPropertyROP set_bool = *(PFN_mimiSetQtBoolPropertyROP*)user;
  ui_check(set_bool(item, "smooth", MIMI_FALSE), "smooth");
}
#elif defined(_WIN32)
static void tweak(MimiNode node, void* image, void* user) {
  (void)node;
  PFN_mimiSetWinUiPropertyROP set_property =
      *(PFN_mimiSetWinUiPropertyROP*)user;
  ui_check(set_property(image, "Stretch", "UniformToFill"), "Stretch");
}
#endif

static void platform_option(State* s, MimiNode page) {
  (void)s;
  static const uint8_t dark[4] = {30, 30, 30, 255},
                       yellow[4] = {250, 200, 40, 255};
  uint8_t board[24 * 12 * 4];
  checkerboard(board, 24, 12, 4, dark, yellow);
  MimiNode section = ui_section(page, "A platform option");
  MimiNode tweaked =
      mimiImage(section, .width = UI_PT(192), .height = UI_PT(64));
  mimiSetLabel(tweaked, "Tweaked");
  set_pixels(tweaked, board, 24, 12, 1);
#if defined(__APPLE__)
  const char* about =
      ui_appkit_tweak(tweaked, tweak, NULL)
          ? "AppKit: imageFrameStyle photo draws a photo's frame and shadow "
            "around it."
          : "This port doesn't set it here.";
#elif defined(_WIN32)
  s->set_property =
      (PFN_mimiSetWinUiPropertyROP)ui_proc(tweaked, "mimiSetWinUiPropertyROP");
  const char* about =
      s->set_property && ui_winui_tweak(tweaked, tweak, &s->set_property)
          ? "WinUI: Stretch UniformToFill fills the frame, cropping what "
            "doesn't fit."
          : "This port doesn't set it here.";
#elif defined(SHOWCASE_KDE)
  s->set_bool = (PFN_mimiSetQtBoolPropertyROP)ui_proc(
      tweaked, "mimiSetQtBoolPropertyROP");
  const char* about = s->set_bool && ui_qt_tweak(tweaked, tweak, &s->set_bool)
                          ? "Qt Quick: smooth off scales it pixel by pixel, "
                            "sharp edges and all."
                          : "This port doesn't set it here.";
#else
  /* GTK_CONTENT_FIT_COVER */
  static const UiGtkInt cover = {"gtk_picture_set_content_fit", 2};
  const char* about = ui_gtk_set_int(tweaked, &cover)
                          ? "GTK: content-fit cover fills the frame, "
                            "cropping what doesn't fit."
                          : "This port doesn't set it here.";
#endif
  ui_caption(section, about);
}

void page_image(Showcase* app, MimiNode parent) {
  (void)app;
  State* s = ui_new(sizeof *s);
  MimiNode page = ui_page(parent, s, NULL);
  gallery(page);
  live(s, page);
  playground(s, page);
  platform_option(s, page);
}
