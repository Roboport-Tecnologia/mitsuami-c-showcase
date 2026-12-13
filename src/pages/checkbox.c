/* Checkbox, as mitsuami's examples/checkbox.rs:
   - unchecked, checked and mixed, then the same disabled;
   - a playground: its label, checked, mixed and enabled;
   - a box that checks the others, mixed while only some are.
   - a raw platform setting, through the platform's native tweak: GTK's
     selection-mode style class, AppKit's box after its label, Qt Quick's
     spacing, WinUI's corner radius (untested: only compiled). */

#if defined(__APPLE__)
#include <objc/message.h>
#include <objc/runtime.h>
#endif

#include <mitsuami/mitsuami_rop_qt_native.h>
#include <mitsuami/mitsuami_rop_winui_native.h>

#include "pages.h"

static MimiNode checkbox(MimiNode parent, const char* label, MimiBool32 checked,
                         MimiBool32 mixed, MimiBool32 enabled, void* on) {
  MimiNode box = mimiCheckbox(parent, label, on);
  mimiSetChecked(box, checked);
  mimiSetMixed(box, mixed);
  mimiSetEnabled(box, enabled);
  return box;
}

static void states(MimiNode parent, MimiBool32 enabled) {
  MimiNode row = ui_row(parent, MIMI_SPACING_LG);
  checkbox(row, "Unchecked", MIMI_FALSE, MIMI_FALSE, enabled, NULL);
  checkbox(row, "Checked", MIMI_TRUE, MIMI_FALSE, enabled, NULL);
  checkbox(row, "Mixed", MIMI_FALSE, MIMI_TRUE, enabled, NULL);
}

static void gallery(MimiNode page) {
  MimiNode section = ui_section(page, "States");
  states(section, MIMI_TRUE);
  states(section, MIMI_FALSE);
}

typedef struct {
  /* The playground's. */
  MimiNode box, last, checked, mixed;
  /* The fruit's. */
  MimiBool32 on[3];
  MimiNode all, boxes[3];
  /* The platform option's Qt setter. */
  PFN_mimiSetQtRealPropertyROP qt;
  /* Its WinUI setter. */
  PFN_mimiSetWinUiPropertyROP winui;
} Page;

static void label_changed(void* user, MimiNode node,
                          const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  const MimiEventDataTextChanged* changed = mimiEventAsTextChanged(event);
  if (changed) mimiSetLabel(p->box, changed->text);
}

static void checked_toggled(void* user, MimiNode node,
                            const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  const MimiEventDataToggled* toggled = mimiEventAsToggled(event);
  if (toggled) mimiSetChecked(p->box, toggled->checked);
}

static void mixed_toggled(void* user, MimiNode node,
                          const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  const MimiEventDataToggled* toggled = mimiEventAsToggled(event);
  if (toggled) mimiSetMixed(p->box, toggled->checked);
}

static void enabled_toggled(void* user, MimiNode node,
                            const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  const MimiEventDataToggled* toggled = mimiEventAsToggled(event);
  if (toggled) mimiSetEnabled(p->box, toggled->checked);
}

static void box_toggled(void* user, MimiNode node,
                        const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  const MimiEventDataToggled* toggled = mimiEventAsToggled(event);
  if (!toggled) return;
  /* A click leaves the mixed state wherever the platform lands. */
  mimiSetMixed(p->box, MIMI_FALSE);
  mimiSetChecked(p->checked, toggled->checked);
  mimiSetChecked(p->mixed, MIMI_FALSE);
  mimiSetText(p->last, toggled->checked ? "Last click checked it"
                                        : "Last click unchecked it");
}

static MimiNode switch_for(MimiNode form, const char* label, MimiBool32 on,
                           UiHandler handler, Page* p) {
  mimiText(form, label);
  MimiNode control = mimiSwitch(form, label, ui_on(handler, p));
  mimiSetChecked(control, on);
  return control;
}

static void playground(Page* p, MimiNode page) {
  MimiNode section = ui_section(page, "Try it");
  MimiNode form = ui_form(section);
  mimiText(form, "Label");
  MimiNode label =
      mimiTextInput(form, "Show hidden files", ui_on(label_changed, p));
  mimiSetA11yLabel(label, "Label");
  p->checked = switch_for(form, "Checked", MIMI_FALSE, checked_toggled, p);
  p->mixed = switch_for(form, "Mixed", MIMI_TRUE, mixed_toggled, p);
  switch_for(form, "Enabled", MIMI_TRUE, enabled_toggled, p);

  MimiNode row = ui_row(section, MIMI_SPACING_MD);
  p->box = checkbox(row, "Show hidden files", MIMI_FALSE, MIMI_TRUE, MIMI_TRUE,
                    ui_on(box_toggled, p));
  p->last = ui_caption(row, "Not clicked yet");
}

static void show_fruit(Page* p) {
  MimiBool32 all = p->on[0] && p->on[1] && p->on[2];
  MimiBool32 any = p->on[0] || p->on[1] || p->on[2];
  mimiSetChecked(p->all, all);
  mimiSetMixed(p->all, any && !all);
  for (size_t i = 0; i < 3; i++) mimiSetChecked(p->boxes[i], p->on[i]);
}

static void all_toggled(void* user, MimiNode node,
                        const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  const MimiEventDataToggled* toggled = mimiEventAsToggled(event);
  if (!toggled) return;
  for (size_t i = 0; i < 3; i++) p->on[i] = toggled->checked;
  show_fruit(p);
}

static void fruit_toggled(void* user, MimiNode node,
                          const MimiEventDataBaseHeader* event) {
  Page* p = user;
  const MimiEventDataToggled* toggled = mimiEventAsToggled(event);
  if (!toggled) return;
  for (size_t i = 0; i < 3; i++)
    if (p->boxes[i] == node) p->on[i] = toggled->checked;
  show_fruit(p);
}

static void select_all(Page* p, MimiNode page) {
  static const char* const names[] = {"Apples", "Pears", "Plums"};
  MimiNode section = ui_column(page, MIMI_SPACING_SM);
  ui_heading(section, "Select all");
  p->all = mimiCheckbox(section, "All fruit", ui_on(all_toggled, p));
  MimiEdges indent = {UI_PT(0), UI_SP(XL), UI_PT(0), UI_SP(XL)};
  MimiNode list = mimiColumn(section, .gap = UI_SP(SM), .padding = indent);
  for (size_t i = 0; i < 3; i++) {
    p->on[i] = i == 0;
    p->boxes[i] = mimiCheckbox(list, names[i], ui_on(fruit_toggled, p));
  }
  show_fruit(p);
}

#if defined(__APPLE__)
static void trailing(MimiNode node, void* view, void* user) {
  (void)node;
  (void)user;
  /* NSImageTrailing: the box after its label. */
  ((void (*)(void*, SEL, unsigned long))objc_msgSend)(
      view, sel_registerName("setImagePosition:"), 8);
}
#endif

#if defined(SHOWCASE_KDE)
/* `set` is the extension's setter, looked up when the page is built: a
   tweak makes no mimi calls. */
static void spacing(MimiNode node, void* item, void* user) {
  (void)node;
  const PFN_mimiSetQtRealPropertyROP* set = user;
  ui_check((*set)(item, "spacing", 24.0), "spacing");
}
#elif defined(_WIN32)
/* `set` is the extension's setter, looked up when the page is built: a
   tweak makes no mimi calls. */
static void corner_radius(MimiNode node, void* element, void* user) {
  (void)node;
  const PFN_mimiSetWinUiPropertyROP* set = user;
  ui_check((*set)(element, "CornerRadius", "10"), "CornerRadius");
}
#endif

static void platform_option(PFN_mimiSetQtRealPropertyROP* qt,
                            PFN_mimiSetWinUiPropertyROP* winui, MimiNode page) {
  (void)qt;
  (void)winui;
  MimiNode section = ui_section(page, "A platform option");
  MimiNode row = ui_row(section, MIMI_SPACING_LG);
  checkbox(row, "Plain", MIMI_TRUE, MIMI_FALSE, MIMI_TRUE, NULL);
  MimiNode tweaked =
      checkbox(row, "Tweaked", MIMI_TRUE, MIMI_FALSE, MIMI_TRUE, NULL);
#if defined(__APPLE__)
  const char* about =
      ui_appkit_tweak(tweaked, trailing, NULL)
          ? "AppKit: imagePosition trailing puts the box after its label."
          : "This port doesn't set it here.";
#elif defined(_WIN32)
  *winui =
      (PFN_mimiSetWinUiPropertyROP)ui_proc(tweaked, "mimiSetWinUiPropertyROP");
  const char* about = *winui && ui_winui_tweak(tweaked, corner_radius, winui)
                          ? "WinUI: a CornerRadius of 10 makes the box round."
                          : "This port doesn't set it here.";
#elif defined(SHOWCASE_KDE)
  *qt = (PFN_mimiSetQtRealPropertyROP)ui_proc(tweaked,
                                              "mimiSetQtRealPropertyROP");
  const char* about = *qt && ui_qt_tweak(tweaked, spacing, qt)
                          ? "Qt Quick: a spacing of 24 puts more room between "
                            "the box and its label."
                          : "This port doesn't set it here.";
#else
  const char* about =
      ui_gtk_add_class(tweaked, "selection-mode")
          ? "GTK: the selection-mode style class, which themes draw as a "
            "round check."
          : "This port doesn't set it here.";
#endif
  ui_caption(section, about);
}

void page_checkbox(Showcase* app, MimiNode parent) {
  (void)app;
  Page* p = ui_new(sizeof *p);
  MimiNode page = ui_page(parent, p, NULL);
  gallery(page);
  playground(p, page);
  select_all(p, page);
  platform_option(&p->qt, &p->winui, page);
}
