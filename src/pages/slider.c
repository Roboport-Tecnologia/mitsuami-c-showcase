/* Slider, as mitsuami's examples/slider.rs:
   - horizontal sliders (without a step, with one, disabled) and vertical
     ones, as each platform draws them;
   - a playground: pick the orientation and whether it's enabled, and move
     it.
   - GTK's wheel step: a notch moves the slider by its page increment,
     set through a native tweak;
   - a raw platform setting, through the platform's native tweak: GTK's
     draw-value, AppKit's circular dial, Qt Quick's snapMode, WinUI's tick marks
     (untested: only compiled). */

#if defined(__APPLE__)
#include <objc/message.h>
#include <objc/runtime.h>
#endif

#include <mitsuami/mitsuami_rop_qt_native.h>
#include <mitsuami/mitsuami_rop_winui_native.h>

#include "pages.h"

/* How far a wheel notch moves the slider on GTK: its page increment,
   which the backend makes ten steps, the whole range without a step. Qt,
   WinUI and AppKit's wheels are their own. */
static void set_page(void* scale, const double* page, bool draw_value) {
  void* (*adjustment)(void*);
  void (*set_increment)(void*, double);
  *(void**)&adjustment = ui_gtk_function("gtk_range_get_adjustment");
  *(void**)&set_increment =
      ui_gtk_function("gtk_adjustment_set_page_increment");
  set_increment(adjustment(scale), *page);
  if (draw_value) {
    void (*draw)(void*, int);
    *(void**)&draw = ui_gtk_function("gtk_scale_set_draw_value");
    draw(scale, 1);
  }
}

static void wheel_tweak(MimiNode node, void* scale, void* user) {
  (void)node;
  set_page(scale, user, false);
}

#if defined(__APPLE__)
static void circular(MimiNode node, void* view, void* user) {
  (void)node;
  (void)user;
  /* NSSliderTypeCircular: a dial, turned around its centre. */
  ((void (*)(void*, SEL, unsigned long))objc_msgSend)(
      view, sel_registerName("setSliderType:"), 1);
}
#elif !defined(_WIN32) && !defined(SHOWCASE_KDE)
static void shown_tweak(MimiNode node, void* scale, void* user) {
  (void)node;
  set_page(scale, user, true);
}
#endif

static const double one = 1, twenty = 20;

static MimiNode wheel(MimiNode slider, const double* page) {
  if (ui_gtk_function("gtk_adjustment_set_page_increment"))
    ui_gtk_tweak(slider, wheel_tweak, (void*)page);
  return slider;
}

static MimiNode slider(MimiNode parent, const char* label, double min,
                       double max, double step, double value, void* on,
                       float grow) {
  MimiNode slider = mimiSlider(parent, on, .grow = grow);
  mimiSetLabel(slider, label);
  ui_check(mimiSetNumberRange(slider, min, max, step), "range");
  mimiSetValueNumber(slider, value);
  return slider;
}

static void horizontal(MimiNode form, const char* label, double value,
                       double step, const double* page) {
  mimiText(form, label);
  wheel(slider(form, label, 0, 100, step, value, NULL, 0), page);
}

static void vertical(MimiNode row, const char* label, double value) {
  MimiNode id = slider(row, label, 0, 100, 0, value, NULL, 0);
  mimiSetOrientation(id, MIMI_ORIENTATION_VERTICAL);
  wheel(id, &one);
}

static void gallery(MimiNode page) {
  MimiNode section = ui_section(page, "Horizontal");
  MimiNode form = ui_form(section);
  /* What a step does is the platform's: tick marks the knob stops at on
     AppKit, snapping on WinUI, keyboard moves on GTK and Qt. */
  horizontal(form, "No step", 30, 0, &one);
  horizontal(form, "A step of 20", 40, 20, &twenty);
  mimiText(form, "Disabled");
  mimiSetEnabled(slider(form, "Disabled", 0, 100, 0, 70, NULL, 0), MIMI_FALSE);
  ui_heading(section, "Vertical");
  MimiNode row = mimiRow(section, .gap = UI_SP(XL), .height = UI_PT(140),
                         .alignItems = MIMI_ALIGN_STRETCH);
  vertical(row, "Bass", 20);
  vertical(row, "Mid", 50);
  vertical(row, "Treble", 80);
}

typedef struct {
  MimiNode slider, value;
  /* The platform option's. */
  MimiNode tweaked_value;
  PFN_mimiSetQtIntPropertyROP qt;
  /* Its WinUI setter. */
  PFN_mimiSetWinUiPropertyROP winui;
} Page;

static void orientation_chosen(void* user, MimiNode node,
                               const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  const MimiEventDataSelectionChanged* chosen =
      mimiEventAsSelectionChanged(event);
  if (!chosen) return;
  /* Tall when vertical, as wide as the row when horizontal: sliders take
     their length from the layout. */
  bool is_vertical = chosen->index == 1;
  mimiSetOrientation(p->slider, is_vertical ? MIMI_ORIENTATION_VERTICAL
                                            : MIMI_ORIENTATION_HORIZONTAL);
  MimiLayoutInfo layout = {
      .type = MIMI_TYPE_LAYOUT_INFO,
      .mask = MIMI_LAYOUT_HEIGHT_BIT | MIMI_LAYOUT_GROW_BIT,
      .height =
          is_vertical ? UI_PT(140) : (MimiLength){MIMI_LENGTH_UNIT_AUTO, 0},
      .grow = is_vertical ? 0 : 1,
  };
  ui_check(mimiSetLayout(p->slider, &layout), "layout");
}

static void enabled_toggled(void* user, MimiNode node,
                            const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  const MimiEventDataToggled* toggled = mimiEventAsToggled(event);
  if (toggled) mimiSetEnabled(p->slider, toggled->checked);
}

static void moved(void* user, MimiNode node,
                  const MimiEventDataBaseHeader* event) {
  (void)node;
  MimiNode* value = user;
  const MimiEventDataNumberChanged* changed = mimiEventAsNumberChanged(event);
  if (changed)
    mimiSetTextf(*value, MIMI_TEXT_PROPERTY_TEXT, "%.0f", changed->value);
}

static void playground(Page* p, MimiNode page) {
  static const char* const orientations[] = {"Horizontal", "Vertical"};
  MimiNode section = ui_section(page, "Try it");
  MimiNode form = ui_form(section);
  mimiText(form, "Orientation");
  MimiNode orientation =
      mimiSelect(ui_row(form, MIMI_SPACING_NONE), ui_on(orientation_chosen, p));
  mimiSetLabel(orientation, "Orientation");
  mimiSetOptions(orientation, UI_LEN(orientations), orientations);
  mimiSetSelected(orientation, 0);
  mimiText(form, "Enabled");
  MimiNode enabled = mimiSwitch(form, "Enabled", ui_on(enabled_toggled, p));
  mimiSetChecked(enabled, MIMI_TRUE);

  MimiNode row = ui_row(section, MIMI_SPACING_MD);
  p->slider = slider(row, "Value", 0, 100, 0, 50, ui_on(moved, &p->value), 1);
  wheel(p->slider, &one);
  p->value = mimiText(row, "50");
}

#if defined(SHOWCASE_KDE)
/* `set` is the extension's setter, looked up when the page is built: a
   tweak makes no mimi calls. */
static void snap(MimiNode node, void* item, void* user) {
  (void)node;
  const PFN_mimiSetQtIntPropertyROP* set = user;
  /* Slider.SnapAlways */
  ui_check((*set)(item, "snapMode", 1), "snapMode");
}
#elif defined(_WIN32)
/* `set` is the extension's setter, looked up when the page is built: a
   tweak makes no mimi calls. */
static void ticks(MimiNode node, void* element, void* user) {
  (void)node;
  const PFN_mimiSetWinUiPropertyROP* set = user;
  ui_check((*set)(element, "TickFrequency", "1"), "TickFrequency");
  ui_check((*set)(element, "TickPlacement", "Outside"), "TickPlacement");
}
#endif

static void platform_option(Page* p, MimiNode page) {
  MimiNode section = ui_section(page, "A platform option");
  MimiNode row = ui_row(section, MIMI_SPACING_MD);
  /* As wide as the row, as sliders take their length from the layout;
     AppKit's dial has a size of its own. */
#if defined(__APPLE__)
  const float grow = 0;
#else
  const float grow = 1;
#endif
  MimiNode tweaked = slider(row, "Tweaked", 0, 10, 1, 4,
                            ui_on(moved, &p->tweaked_value), grow);
  p->tweaked_value = mimiText(row, "4");
#if defined(__APPLE__)
  const char* about =
      ui_appkit_tweak(tweaked, circular, NULL)
          ? "AppKit: sliderType circular makes a dial, turned around its "
            "centre."
          : "This port doesn't set it here.";
#elif defined(_WIN32)
  p->winui =
      (PFN_mimiSetWinUiPropertyROP)ui_proc(tweaked, "mimiSetWinUiPropertyROP");
  const char* about = p->winui && ui_winui_tweak(tweaked, ticks, &p->winui)
                          ? "WinUI: TickFrequency and TickPlacement draw tick "
                            "marks at every step."
                          : "This port doesn't set it here.";
#elif defined(SHOWCASE_KDE)
  p->qt =
      (PFN_mimiSetQtIntPropertyROP)ui_proc(tweaked, "mimiSetQtIntPropertyROP");
  const char* about = p->qt && ui_qt_tweak(tweaked, snap, &p->qt)
                          ? "Qt Quick: snapMode SnapAlways makes the handle "
                            "jump from step to step while dragged."
                          : "This port doesn't set it here.";
#else
  /* A step per wheel notch too, as the others have. */
  const char* about = ui_gtk_function("gtk_scale_set_draw_value") &&
                              ui_gtk_tweak(tweaked, shown_tweak, (void*)&one)
                          ? "GTK: draw-value shows the value beside the scale."
                          : "This port doesn't set it here.";
#endif
  ui_caption(section, about);
}

void page_slider(Showcase* app, MimiNode parent) {
  (void)app;
  Page* p = ui_new(sizeof *p);
  MimiNode page = ui_page(parent, p, NULL);
  gallery(page);
  playground(p, page);
  platform_option(p, page);
}
