/* Radio group, as mitsuami's examples/radio_group.rs:
   - a few groups: none chosen, one chosen, and disabled;
   - a playground: edit the options, choose one, clear the choice, turn it
     off.
   - a raw platform setting, through the platform's native tweak: a horizontal
     box on GTK, a horizontal stack view on AppKit, no spacing in Qt Quick's
     column, WinUI's Header (untested: only compiled). */

#include <stdlib.h>
#include <string.h>

#if defined(__APPLE__)
#include <objc/message.h>
#include <objc/runtime.h>
#endif

#include <mitsuami/mitsuami_rop_qt_native.h>
#include <mitsuami/mitsuami_rop_winui_native.h>

#include "pages.h"

static const char* const sizes[] = {"Small", "Medium", "Large"};

static MimiNode group(MimiNode parent, const char* label,
                      const char* const* options, uint32_t count,
                      int32_t chosen, void* on) {
  MimiNode group = mimiRadioGroup(parent, on);
  mimiSetLabel(group, label);
  mimiSetOptions(group, count, options);
  mimiSetSelected(group, chosen);
  return group;
}

/* A group of the sizes under its caption: groups draw none, so the label
   is only the accessible name. */
static MimiNode labelled(MimiNode parent, const char* caption, int32_t chosen) {
  MimiNode column = ui_column(parent, MIMI_SPACING_XS);
  mimiText(column, caption);
  return group(column, caption, sizes, UI_LEN(sizes), chosen, NULL);
}

static void gallery(MimiNode page) {
  MimiNode section = ui_section(page, "Radio groups");
  MimiNode row =
      mimiRow(section, .gap = UI_SP(XL), .alignItems = MIMI_ALIGN_START);
  labelled(row, "None chosen", -1);
  labelled(row, "Chosen", 1);
  mimiSetEnabled(labelled(row, "Disabled", 2), MIMI_FALSE);
}

typedef struct {
  MimiNode group, caption;
  /* The options' text, split in place, and the options in it: the page's,
     freed when it goes. */
  char* text;
  const char** options;
  size_t count;
  int32_t chosen;
  /* The platform option's Qt setter. */
  PFN_mimiSetQtIntPropertyROP qt;
  /* Its WinUI setter. */
  PFN_mimiSetWinUiPropertyROP winui;
} Page;

static void gone(void* user, MimiNode node,
                 const MimiEventDataBaseHeader* event) {
  (void)node;
  (void)event;
  Page* p = user;
  free(p->text);
  free(p->options);
}

static void show_chosen(Page* p) {
  if (p->chosen >= 0 && (size_t)p->chosen < p->count)
    mimiSetTextf(p->caption, MIMI_TEXT_PROPERTY_TEXT, "Chosen: %s",
                 p->options[p->chosen]);
  else
    mimiSetText(p->caption, "None chosen");
}

static void choose(Page* p, int32_t index) {
  p->chosen = index;
  mimiSetSelected(p->group, index);
  show_chosen(p);
}

static void set_options(Page* p, const char* text) {
  size_t length = strlen(text), max = 1;
  for (size_t i = 0; i < length; i++) max += text[i] == ',';
  free(p->text);
  free(p->options);
  p->text = ui_new(length + 1);
  memcpy(p->text, text, length);
  p->options = ui_new(max * sizeof *p->options);
  p->count = ui_split(p->text, p->options, max);
  mimiSetOptions(p->group, (uint32_t)p->count, p->options);
  /* The choice stays where it was, past the options while they're fewer:
     the caption says none is chosen. */
  choose(p, p->chosen);
}

static void options_changed(void* user, MimiNode node,
                            const MimiEventDataBaseHeader* event) {
  (void)node;
  const MimiEventDataTextChanged* changed = mimiEventAsTextChanged(event);
  if (changed) set_options(user, changed->text);
}

static void enabled_toggled(void* user, MimiNode node,
                            const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  const MimiEventDataToggled* toggled = mimiEventAsToggled(event);
  if (toggled) mimiSetEnabled(p->group, toggled->checked);
}

static void chosen(void* user, MimiNode node,
                   const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  const MimiEventDataSelectionChanged* chosen =
      mimiEventAsSelectionChanged(event);
  if (!chosen) return;
  p->chosen = (int32_t)chosen->index;
  show_chosen(p);
}

static void cleared(void* user, MimiNode node,
                    const MimiEventDataBaseHeader* event) {
  (void)node;
  if (mimiEventAsClicked(event)) choose(user, -1);
}

static void playground(Page* p, MimiNode page) {
  static const char* const initial = "Red, Green, Blue";
  MimiNode section = ui_section(page, "Try it");
  MimiNode form = ui_form(section);
  mimiText(form, "Options");
  MimiNode options = mimiTextInput(form, initial, ui_on(options_changed, p));
  mimiSetA11yLabel(options, "Options");
  mimiSetPlaceholder(options, "Comma-separated");
  mimiText(form, "Enabled");
  MimiNode enabled = mimiSwitch(form, "Enabled", ui_on(enabled_toggled, p));
  mimiSetChecked(enabled, MIMI_TRUE);

  p->group = mimiRadioGroup(section, ui_on(chosen, p));
  mimiSetLabel(p->group, "Color");
  MimiNode row = ui_row(section, MIMI_SPACING_MD);
  mimiButton(row, "Clear", ui_on(cleared, p));
  p->caption = ui_caption(row, "");
  p->chosen = -1;
  set_options(p, initial);
}

#if defined(__APPLE__)
static void horizontal(MimiNode node, void* view, void* user) {
  (void)node;
  (void)user;
  /* NSUserInterfaceLayoutOrientationHorizontal */
  ((void (*)(void*, SEL, long))objc_msgSend)(
      view, sel_registerName("setOrientation:"), 0);
}
#elif !defined(_WIN32) && !defined(SHOWCASE_KDE)
/* GTK_ORIENTATION_HORIZONTAL: the group's GtkBox is a GtkOrientable. */
static const UiGtkInt horizontal = {"gtk_orientable_set_orientation", 0};
#endif

#if defined(SHOWCASE_KDE)
/* `set` is the extension's setter, looked up when the page is built: a
   tweak makes no mimi calls. */
static void no_spacing(MimiNode node, void* item, void* user) {
  (void)node;
  const PFN_mimiSetQtIntPropertyROP* set = user;
  ui_check((*set)(item, "spacing", 0), "spacing");
}
#elif defined(_WIN32)
/* `set` is the extension's setter, looked up when the page is built: a
   tweak makes no mimi calls. */
static void header(MimiNode node, void* element, void* user) {
  (void)node;
  const PFN_mimiSetWinUiPropertyROP* set = user;
  ui_check((*set)(element, "Header", "Size"), "Header");
}
#endif

static void platform_option(PFN_mimiSetQtIntPropertyROP* qt,
                            PFN_mimiSetWinUiPropertyROP* winui, MimiNode page) {
  (void)qt;
  (void)winui;
  MimiNode section = ui_section(page, "A platform option");
  MimiNode row =
      mimiRow(section, .gap = UI_SP(XL), .alignItems = MIMI_ALIGN_START);
  group(row, "Plain", sizes, UI_LEN(sizes), 1, NULL);
  MimiNode tweaked = group(row, "Tweaked", sizes, UI_LEN(sizes), 1, NULL);
#if defined(__APPLE__)
  const char* about =
      ui_appkit_tweak(tweaked, horizontal, NULL)
          ? "AppKit: a horizontal stack view puts the buttons side by side."
          : "This port doesn't set it here.";
#elif defined(_WIN32)
  *winui =
      (PFN_mimiSetWinUiPropertyROP)ui_proc(tweaked, "mimiSetWinUiPropertyROP");
  const char* about = *winui && ui_winui_tweak(tweaked, header, winui)
                          ? "WinUI: Header draws a caption above the buttons, "
                            "WinUI's own way to label them."
                          : "This port doesn't set it here.";
#elif defined(SHOWCASE_KDE)
  *qt =
      (PFN_mimiSetQtIntPropertyROP)ui_proc(tweaked, "mimiSetQtIntPropertyROP");
  const char* about = *qt && ui_qt_tweak(tweaked, no_spacing, qt)
                          ? "Qt Quick: the column's spacing, here none."
                          : "This port doesn't set it here.";
#else
  const char* about =
      ui_gtk_set_int(tweaked, &horizontal)
          ? "GTK: a horizontal box puts the buttons side by side."
          : "This port doesn't set it here.";
#endif
  ui_caption(section, about);
}

void page_radio_group(Showcase* app, MimiNode parent) {
  (void)app;
  Page* p = ui_new(sizeof *p);
  MimiNode page = ui_page(parent, p, gone);
  gallery(page);
  playground(p, page);
  platform_option(&p->qt, &p->winui, page);
}
