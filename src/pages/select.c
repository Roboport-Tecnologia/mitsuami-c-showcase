/* Select, as mitsuami's examples/select.rs:
   - a few selects: the first option chosen, another chosen, disabled, and
     one with a long option (AppKit sizes pop-ups for their widest option,
     the others for the chosen one);
   - a playground: edit the options, choose one, turn it off.
   - a raw platform setting, through the platform's native tweak: GTK's search
     in the pop-up, AppKit's borderless pop-up, Qt Quick's flat combo box,
     WinUI's Header (untested: only compiled). */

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

static MimiNode select_of(MimiNode parent, const char* label,
                          const char* const* options, uint32_t count,
                          int32_t chosen, void* on) {
  MimiNode select = mimiSelect(parent, on);
  mimiSetLabel(select, label);
  mimiSetOptions(select, count, options);
  mimiSetSelected(select, chosen);
  return select;
}

/* A select beside its caption: selects draw none, so the label is only
   the accessible name. */
static MimiNode labelled(MimiNode grid, const char* caption,
                         const char* const* options, uint32_t count,
                         int32_t chosen, void* on) {
  mimiText(grid, caption);
  return select_of(ui_row(grid, MIMI_SPACING_NONE), caption, options, count,
                   chosen, on);
}

static void gallery(MimiNode page) {
  static const char* const long_options[] = {"Short",
                                             "A much, much longer option"};
  MimiNode section = ui_section(page, "Selects");
  MimiNode form = ui_form(section);
  labelled(form, "First option", sizes, UI_LEN(sizes), 0, NULL);
  labelled(form, "Chosen", sizes, UI_LEN(sizes), 2, NULL);
  MimiNode disabled = labelled(form, "Disabled", sizes, UI_LEN(sizes), 1, NULL);
  mimiSetEnabled(disabled, MIMI_FALSE);
  labelled(form, "A long option", long_options, UI_LEN(long_options), 0, NULL);
}

typedef struct {
  MimiNode select, caption;
  /* The options' text, split in place, and the options in it: the page's,
     freed when it goes. */
  char* text;
  const char** options;
  size_t count, chosen;
  /* The platform option's Qt setter. */
  PFN_mimiSetQtBoolPropertyROP qt;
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
  if (p->chosen < p->count)
    mimiSetTextf(p->caption, MIMI_TEXT_PROPERTY_TEXT, "Chosen: %s (option %lu)",
                 p->options[p->chosen], (unsigned long)p->chosen + 1);
  else
    mimiSetText(p->caption, "No options");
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
  mimiSetOptions(p->select, (uint32_t)p->count, p->options);
  /* The choice stays where it was, past the options while they're fewer:
     the caption says there's none. */
  mimiSetSelected(p->select, (int32_t)p->chosen);
  show_chosen(p);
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
  if (toggled) mimiSetEnabled(p->select, toggled->checked);
}

static void chosen(void* user, MimiNode node,
                   const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  const MimiEventDataSelectionChanged* chosen =
      mimiEventAsSelectionChanged(event);
  if (!chosen) return;
  p->chosen = chosen->index;
  show_chosen(p);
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
  mimiText(form, "Color");
  p->select = mimiSelect(ui_row(form, MIMI_SPACING_NONE), ui_on(chosen, p));
  mimiSetLabel(p->select, "Color");
  p->caption = ui_caption(section, "");
  p->chosen = 0;
  set_options(p, initial);
}

#if defined(__APPLE__)
static void borderless(MimiNode node, void* view, void* user) {
  (void)node;
  (void)user;
  ((void (*)(void*, SEL, BOOL))objc_msgSend)(
      view, sel_registerName("setBordered:"), NO);
}
#elif !defined(_WIN32) && !defined(SHOWCASE_KDE)
static const UiGtkInt search = {"gtk_drop_down_set_enable_search", 1};
#endif

#if defined(SHOWCASE_KDE)
/* `set` is the extension's setter, looked up when the page is built: a
   tweak makes no mimi calls. */
static void flat(MimiNode node, void* item, void* user) {
  (void)node;
  const PFN_mimiSetQtBoolPropertyROP* set = user;
  ui_check((*set)(item, "flat", MIMI_TRUE), "flat");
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

static void platform_option(PFN_mimiSetQtBoolPropertyROP* qt,
                            PFN_mimiSetWinUiPropertyROP* winui, MimiNode page) {
  (void)qt;
  (void)winui;
  MimiNode section = ui_section(page, "A platform option");
  MimiNode row = ui_row(section, MIMI_SPACING_LG);
  select_of(row, "Plain", sizes, UI_LEN(sizes), 1, NULL);
  MimiNode tweaked = select_of(row, "Tweaked", sizes, UI_LEN(sizes), 1, NULL);
#if defined(__APPLE__)
  const char* about =
      ui_appkit_tweak(tweaked, borderless, NULL)
          ? "AppKit: bordered off makes a borderless pop-up, as in toolbars "
            "and \"Sort by\" menus."
          : "This port doesn't set it here.";
#elif defined(_WIN32)
  *winui =
      (PFN_mimiSetWinUiPropertyROP)ui_proc(tweaked, "mimiSetWinUiPropertyROP");
  const char* about = *winui && ui_winui_tweak(tweaked, header, winui)
                          ? "WinUI: Header draws a caption above the combo "
                            "box, WinUI's own way to label it."
                          : "This port doesn't set it here.";
#elif defined(SHOWCASE_KDE)
  *qt = (PFN_mimiSetQtBoolPropertyROP)ui_proc(tweaked,
                                              "mimiSetQtBoolPropertyROP");
  const char* about =
      *qt && ui_qt_tweak(tweaked, flat, qt)
          ? "Qt Quick: flat draws the combo box without a frame until hovered."
          : "This port doesn't set it here.";
#else
  const char* about =
      ui_gtk_set_int(tweaked, &search)
          ? "GTK: enable-search puts a search entry in the pop-up: open it "
            "to see."
          : "This port doesn't set it here.";
#endif
  ui_caption(section, about);
}

void page_select(Showcase* app, MimiNode parent) {
  (void)app;
  Page* p = ui_new(sizeof *p);
  MimiNode page = ui_page(parent, p, gone);
  gallery(page);
  playground(p, page);
  platform_option(&p->qt, &p->winui, page);
}
