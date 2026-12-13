/* Scroll view, as mitsuami's examples/scroll_view.rs:
   - scroll views along each axis: a vertical list of rows, a horizontal
     strip, and a grid that scrolls both ways;
   - a playground: hide the scroll bars (it still scrolls), and watch the
     offset as it scrolls.
   - a raw platform setting: classic scroll bars on GTK, a bezel border on
     macOS, a wheel notch of one line on KDE, no scroll inertia on Windows
     (untested: only compiled). */

#include <stdio.h>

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

typedef struct {
  MimiNode view, offset;
#if defined(SHOWCASE_KDE)
  /* Looked up as the page is built: a tweak can make no mimi calls. */
  struct {
    PFN_mimiFindQtObjectROP find;
    PFN_mimiSetQtRealPropertyROP set_real;
  } qt;
#elif defined(_WIN32)
  /* Looked up as the page is built: a tweak can make no mimi calls. */
  PFN_mimiSetWinUiPropertyROP set_property;
#endif
} Page;

/* A scroll view along `axes`, `width` (0: as wide as it's laid out) by
   `height` points; its content goes in `*body`. */
static MimiNode scroll_view(MimiNode parent, MimiScrollAxes axes, float width,
                            float height, MimiNode* body, void* on) {
  return mimiScrollView(parent, axes, on, .content = body,
                        .width = width > 0 ? UI_PT(width) : (MimiLength){0},
                        .height = UI_PT(height));
}

static void rows(MimiNode parent, unsigned count) {
  MimiNode column = ui_column(parent, MIMI_SPACING_XS);
  for (unsigned i = 1; i <= count; i++)
    mimiSetTextf(mimiText(column, ""), MIMI_TEXT_PROPERTY_TEXT, "Row %u", i);
}

/* A scroll view of `count` rows. */
static MimiNode rows_view(MimiNode parent, unsigned count, float width,
                          float height, void* on) {
  MimiNode body;
  MimiNode view =
      scroll_view(parent, MIMI_SCROLL_AXES_VERTICAL, width, height, &body, on);
  rows(body, count);
  return view;
}

/* A tile for the horizontal and two-way scroll views. */
static void tile(MimiNode parent, const char* label) {
  MimiNode tile = mimiColumn(parent, .width = UI_PT(72), .height = UI_PT(48),
                             .justifyContent = MIMI_JUSTIFY_CENTER,
                             .alignItems = MIMI_ALIGN_CENTER);
  mimiText(tile, label);
}

static void gallery(MimiNode page) {
  char text[16];
  MimiNode section = ui_section(page, "Axes");
  MimiNode row =
      mimiRow(section, .gap = UI_SP(LG), .alignItems = MIMI_ALIGN_START);

  MimiNode left = ui_column(row, MIMI_SPACING_SM);
  ui_caption(left, "Vertical");
  rows_view(left, 20, 160, 120, NULL);

  /* Without a least width of 0, the column is as wide as the widest
     content in it (as in CSS), and the scroll views in it with it: they'd
     have nothing to scroll. */
  MimiNode right =
      mimiColumn(row, .gap = UI_SP(SM), .grow = 1, .minWidth = UI_PT(0));
  ui_caption(right, "Horizontal");
  MimiNode body;
  scroll_view(right, MIMI_SCROLL_AXES_HORIZONTAL, 0, 56, &body, NULL);
  MimiNode strip = ui_row(body, MIMI_SPACING_SM);
  for (unsigned i = 1; i <= 12; i++) {
    snprintf(text, sizeof text, "%u", i);
    tile(strip, text);
  }

  ui_caption(right, "Both");
  scroll_view(right, MIMI_SCROLL_AXES_BOTH, 0, 120, &body, NULL);
  MimiTrack columns[8];
  for (size_t i = 0; i < UI_LEN(columns); i++)
    columns[i].min = columns[i].max = UI_PT(72);
  MimiNode grid = mimiContainer(body, .gridColumnCount = UI_LEN(columns),
                                .gridColumns = columns, .gap = UI_SP(SM));
  for (unsigned i = 0; i < 48; i++) {
    snprintf(text, sizeof text, "%u,%u", i / 8 + 1, i % 8 + 1);
    tile(grid, text);
  }
}

static void bars_toggled(void* user, MimiNode node,
                         const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  const MimiEventDataToggled* toggled = mimiEventAsToggled(event);
  if (toggled) mimiSetScrollBars(p->view, toggled->checked);
}

static void scrolled(void* user, MimiNode node,
                     const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  const MimiEventDataScrolled* scrolled = mimiEventAsScrolled(event);
  if (scrolled)
    mimiSetTextf(p->offset, MIMI_TEXT_PROPERTY_TEXT, "Scrolled to %.0f",
                 scrolled->offset.y);
}

/* One scroll view, its scroll bars to turn off, and its offset. */
static void playground(Page* p, MimiNode page) {
  MimiNode section = ui_section(page, "Try it");
  MimiNode row = ui_row(section, MIMI_SPACING_MD);
  mimiText(row, "Scroll bars");
  MimiNode bars = mimiSwitch(row, "Scroll bars", ui_on(bars_toggled, p));
  mimiSetChecked(bars, MIMI_TRUE);
  p->offset = ui_caption(row, "Scrolled to 0");
  p->view = rows_view(section, 40, 0, 120, ui_on(scrolled, p));
}

#if defined(__APPLE__)
static void bezel(MimiNode node, void* view, void* user) {
  (void)node;
  (void)user;
  /* NSBezelBorder. */
  ((void (*)(void*, SEL, unsigned long))objc_msgSend)(
      view, sel_registerName("setBorderType:"), 2);
}
#elif defined(SHOWCASE_KDE)
static void one_line(MimiNode node, void* view, void* user) {
  (void)node;
  const Page* p = user;
  /* The desktop style's Kirigami.WheelHandler, the one object with this
     property. */
  void* wheel = NULL;
  ui_check(p->qt.find(view, "scrollFlickableTarget", "true", &wheel),
           "wheel handler");
  if (wheel)
    ui_check(p->qt.set_real(wheel, "verticalStepSize", 20.0),
             "verticalStepSize");
}
#elif defined(_WIN32)
static void no_inertia(MimiNode node, void* view, void* user) {
  (void)node;
  PFN_mimiSetWinUiPropertyROP set_property =
      *(PFN_mimiSetWinUiPropertyROP*)user;
  ui_check(set_property(view, "ScrollViewer.IsScrollInertiaEnabled", "False"),
           "IsScrollInertiaEnabled");
}
#endif

/* A setting only this platform has, straight on the native scroll view. */
static void platform_option(Page* p, MimiNode page) {
  (void)p;
  MimiNode section = ui_section(page, "A platform option");
  MimiNode row = ui_row(section, MIMI_SPACING_LG);
  rows_view(row, 20, 160, 120, NULL);
  MimiNode tweaked = rows_view(row, 20, 160, 120, NULL);
#if defined(__APPLE__)
  const char* about =
      ui_appkit_tweak(tweaked, bezel, NULL)
          ? "AppKit: borderType bezel draws a sunken border around the "
            "scroll view."
          : "This port doesn't set it here.";
#elif defined(_WIN32)
  p->set_property =
      (PFN_mimiSetWinUiPropertyROP)ui_proc(tweaked, "mimiSetWinUiPropertyROP");
  const char* about =
      p->set_property && ui_winui_tweak(tweaked, no_inertia, &p->set_property)
          ? "WinUI: IsScrollInertiaEnabled off stops a touch or touchpad "
            "scroll as soon as you let go."
          : "This port doesn't set it here.";
#elif defined(SHOWCASE_KDE)
  p->qt.find = (PFN_mimiFindQtObjectROP)ui_proc(tweaked, "mimiFindQtObjectROP");
  p->qt.set_real = (PFN_mimiSetQtRealPropertyROP)ui_proc(
      tweaked, "mimiSetQtRealPropertyROP");
  const char* about =
      p->qt.find && p->qt.set_real && ui_qt_tweak(tweaked, one_line, p)
          ? "Kirigami: WheelHandler's verticalStepSize sets how far a wheel "
            "notch scrolls: one line here, instead of the system's three."
          : "This port doesn't set it here.";
#else
  static const UiGtkInt classic = {"gtk_scrolled_window_set_overlay_scrolling",
                                   0};
  const char* about =
      ui_gtk_set_int(tweaked, &classic)
          ? "GTK: overlay-scrolling off gives classic scroll bars, beside "
            "the content and always shown."
          : "This port doesn't set it here.";
#endif
  ui_caption(section, about);
}

void page_scroll_view(Showcase* app, MimiNode parent) {
  (void)app;
  Page* p = ui_new(sizeof *p);
  MimiNode page = ui_page(parent, p, NULL);
  gallery(page);
  playground(p, page);
  platform_option(p, page);
}
