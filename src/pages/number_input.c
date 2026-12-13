/* NumberInput, as mitsuami's examples/number_input.rs:
   - spin boxes (small and large ranges, a step, disabled);
   - a playground: set the range and step, whether it's enabled and
     whether it wraps round.
   - a raw platform setting, through the platform's native tweak: a vertical
     spin button on GTK, a rounded bezel on AppKit's field, Qt Quick's
     wheelEnabled, WinUI's compact spin buttons (untested: only compiled). */

#if defined(__APPLE__)
#include <objc/message.h>
#include <objc/runtime.h>
#endif

#include <mitsuami/mitsuami_rop_qt_native.h>
#include <mitsuami/mitsuami_rop_winui_native.h>

#include "pages.h"

static MimiNode spin(MimiNode parent, const char* label, double min, double max,
                     double step, double value, void* on) {
  MimiNode spin = mimiNumberInput(parent, on);
  mimiSetLabel(spin, label);
  ui_check(mimiSetNumberRange(spin, min, max, step), "range");
  mimiSetValueNumber(spin, value);
  return spin;
}

static void gallery(MimiNode page) {
  MimiNode section = ui_section(page, "Spin boxes");
  MimiNode grid = ui_grid(section, 2, MIMI_SPACING_MD, MIMI_SPACING_SM);
  /* GTK sizes a spin box for its range's widest number. */
  mimiText(grid, "Copies (1 to 99)");
  spin(grid, "Copies", 1, 99, 0, 2, NULL);
  mimiText(grid, "Memory, MB (16 to 4096, by 16)");
  spin(grid, "Memory", 16, 4096, 16, 512, NULL);
  mimiText(grid, "Disabled");
  mimiSetEnabled(spin(grid, "Disabled", 0, 100, 0, 7, NULL), MIMI_FALSE);
}

typedef struct {
  MimiNode value, text;
  double max, step, now;
  /* The platform option's. */
  MimiNode tweaked_text;
  PFN_mimiSetQtBoolPropertyROP qt;
  /* Its WinUI setter. */
  PFN_mimiSetWinUiPropertyROP winui;
} Page;

static void show_value(Page* p) {
  mimiSetTextf(p->text, MIMI_TEXT_PROPERTY_TEXT, "The app has %.0f", p->now);
}

static void set_range(Page* p) {
  ui_check(mimiSetNumberRange(p->value, 0, p->max, p->step), "range");
  /* The range clamps it: the app follows. */
  if (p->now > p->max) {
    p->now = p->max;
    show_value(p);
  }
}

static void max_changed(void* user, MimiNode node,
                        const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  const MimiEventDataNumberChanged* changed = mimiEventAsNumberChanged(event);
  if (!changed) return;
  p->max = changed->value;
  set_range(p);
}

static void step_changed(void* user, MimiNode node,
                         const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  const MimiEventDataNumberChanged* changed = mimiEventAsNumberChanged(event);
  if (!changed) return;
  p->step = changed->value;
  set_range(p);
}

static void enabled_toggled(void* user, MimiNode node,
                            const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  const MimiEventDataToggled* toggled = mimiEventAsToggled(event);
  if (toggled) mimiSetEnabled(p->value, toggled->checked);
}

static void wraps_toggled(void* user, MimiNode node,
                          const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  const MimiEventDataToggled* toggled = mimiEventAsToggled(event);
  if (toggled) mimiSetWrapAround(p->value, toggled->checked);
}

static void value_changed(void* user, MimiNode node,
                          const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  const MimiEventDataNumberChanged* changed = mimiEventAsNumberChanged(event);
  if (!changed) return;
  p->now = changed->value;
  show_value(p);
}

static void a_switch(MimiNode grid, const char* label, MimiBool32 checked,
                     UiHandler handler, Page* p) {
  mimiText(grid, label);
  MimiNode control = mimiSwitch(grid, label, ui_on(handler, p));
  mimiSetChecked(control, checked);
}

static void playground(Page* p, MimiNode page) {
  p->max = 100;
  p->step = 1;
  p->now = 10;
  MimiNode section = ui_section(page, "Try it");
  MimiNode grid = ui_grid(section, 2, MIMI_SPACING_MD, MIMI_SPACING_SM);
  mimiText(grid, "Maximum");
  spin(grid, "Maximum", 1, 100000, 0, p->max, ui_on(max_changed, p));
  mimiText(grid, "Step");
  spin(grid, "Step", 1, 1000, 0, p->step, ui_on(step_changed, p));
  a_switch(grid, "Enabled", MIMI_TRUE, enabled_toggled, p);
  a_switch(grid, "Wraps round", MIMI_FALSE, wraps_toggled, p);
  mimiText(grid, "Value");
  p->value =
      spin(grid, "Value", 0, p->max, p->step, p->now, ui_on(value_changed, p));
  /* As the switch says: AppKit's stepper wraps unless told. */
  mimiSetWrapAround(p->value, MIMI_FALSE);
  p->text = mimiText(section, "");
  show_value(p);
}

static void tweaked_changed(void* user, MimiNode node,
                            const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  const MimiEventDataNumberChanged* changed = mimiEventAsNumberChanged(event);
  if (changed)
    mimiSetTextf(p->tweaked_text, MIMI_TEXT_PROPERTY_TEXT, "%.0f",
                 changed->value);
}

#if defined(__APPLE__)
/* The NumberField's text field, among its subviews (the other is its
   stepper), takes the rounded bezel. */
static void rounded(MimiNode node, void* view, void* user) {
  (void)node;
  (void)user;
  void* subviews =
      ((void* (*)(void*, SEL))objc_msgSend)(view, sel_registerName("subviews"));
  unsigned long count = ((unsigned long (*)(void*, SEL))objc_msgSend)(
      subviews, sel_registerName("count"));
  void* text_field = (void*)objc_getClass("NSTextField");
  for (unsigned long i = 0; i < count; i++) {
    void* sub = ((void* (*)(void*, SEL, unsigned long))objc_msgSend)(
        subviews, sel_registerName("objectAtIndex:"), i);
    if (!((BOOL (*)(void*, SEL, void*))objc_msgSend)(
            sub, sel_registerName("isKindOfClass:"), text_field))
      continue;
    /* NSTextFieldRoundedBezel */
    ((void (*)(void*, SEL, unsigned long))objc_msgSend)(
        sub, sel_registerName("setBezelStyle:"), 1);
    return;
  }
}
#elif !defined(_WIN32) && !defined(SHOWCASE_KDE)
/* GTK_ORIENTATION_VERTICAL */
static const UiGtkInt vertical = {"gtk_orientable_set_orientation", 1};
#endif

#if defined(SHOWCASE_KDE)
/* `set` is the extension's setter, looked up when the page is built: a
   tweak makes no mimi calls. */
static void wheel_enabled(MimiNode node, void* item, void* user) {
  (void)node;
  const PFN_mimiSetQtBoolPropertyROP* set = user;
  ui_check((*set)(item, "wheelEnabled", MIMI_TRUE), "wheelEnabled");
}
#elif defined(_WIN32)
/* `set` is the extension's setter, looked up when the page is built: a
   tweak makes no mimi calls. */
static void compact(MimiNode node, void* element, void* user) {
  (void)node;
  const PFN_mimiSetWinUiPropertyROP* set = user;
  ui_check((*set)(element, "SpinButtonPlacementMode", "Compact"),
           "SpinButtonPlacementMode");
}
#endif

static void platform_option(Page* p, MimiNode page) {
  MimiNode section = ui_section(page, "A platform option");
  MimiNode row = ui_row(section, MIMI_SPACING_MD);
  MimiNode tweaked =
      spin(row, "Tweaked", 1, 10, 1, 5, ui_on(tweaked_changed, p));
  p->tweaked_text = mimiText(row, "5");
#if defined(__APPLE__)
  const char* about =
      ui_appkit_tweak(tweaked, rounded, NULL)
          ? "AppKit: the rounded bezel style gives the field round ends."
          : "This port doesn't set it here.";
#elif defined(_WIN32)
  p->winui =
      (PFN_mimiSetWinUiPropertyROP)ui_proc(tweaked, "mimiSetWinUiPropertyROP");
  const char* about = p->winui && ui_winui_tweak(tweaked, compact, &p->winui)
                          ? "WinUI: compact spin buttons show in a pop-up "
                            "while the box has focus."
                          : "This port doesn't set it here.";
#elif defined(SHOWCASE_KDE)
  p->qt = (PFN_mimiSetQtBoolPropertyROP)ui_proc(tweaked,
                                                "mimiSetQtBoolPropertyROP");
  const char* about = p->qt && ui_qt_tweak(tweaked, wheel_enabled, &p->qt)
                          ? "Qt Quick: wheelEnabled lets the mouse wheel "
                            "change the number under the pointer."
                          : "This port doesn't set it here.";
#else
  const char* about =
      ui_gtk_set_int(tweaked, &vertical)
          ? "GTK: a vertical spin button puts its buttons above and below "
            "the number."
          : "This port doesn't set it here.";
#endif
  ui_caption(section, about);
}

void page_number_input(Showcase* app, MimiNode parent) {
  (void)app;
  Page* p = ui_new(sizeof *p);
  MimiNode page = ui_page(parent, p, NULL);
  gallery(page);
  playground(p, page);
  platform_option(p, page);
}
