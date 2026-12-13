/* ColorWell, as mitsuami's examples/color_well.rs:
   - colour wells (a few colours, disabled);
   - a playground: pick a colour, or set one from the app (which reports
     nothing), and turn the well off.
   - a raw platform setting, through the platform's native tweak: the colour
     dialog's title on GTK, the expanded well on AppKit, a flat button on Qt
     Quick, WinUI's corner radius (untested: only compiled). */

#if defined(__APPLE__)
#include <objc/message.h>
#include <objc/runtime.h>
#endif

#include <mitsuami/mitsuami_rop_qt_native.h>
#include <mitsuami/mitsuami_rop_winui_native.h>

#include "pages.h"

static MimiColor rgb(uint32_t rgb) {
  return mimiColorRgba((uint8_t)(rgb >> 16), (uint8_t)(rgb >> 8), (uint8_t)rgb,
                       255);
}

static MimiNode well(MimiNode parent, const char* label, uint32_t color,
                     void* on) {
  MimiNode well = mimiColorWell(parent, on);
  mimiSetLabel(well, label);
  mimiSetColorWell(well, rgb(color));
  return well;
}

static void gallery(MimiNode page) {
  MimiNode section = ui_section(page, "Colour wells");
  MimiNode grid = ui_grid(section, 2, MIMI_SPACING_MD, MIMI_SPACING_SM);
  mimiText(grid, "Blue");
  well(grid, "Blue", 0x0078d7, NULL);
  mimiText(grid, "Orange");
  well(grid, "Orange", 0xff8c00, NULL);
  mimiText(grid, "Disabled");
  mimiSetEnabled(well(grid, "Disabled", 0x107c10, NULL), MIMI_FALSE);
}

static const struct {
  const char* name;
  uint32_t rgb;
} paints[] = {{"Red", 0xe81123}, {"Green", 0x00cc6a}, {"Purple", 0x6b69d6}};

typedef struct Page Page;

/* What a "Set from the app" button sets. */
typedef struct {
  Page* page;
  uint32_t rgb;
} Paint;

struct Page {
  MimiNode well, hex, picks_text;
  unsigned picks;
  Paint paints[UI_LEN(paints)];
  /* The platform option's. */
  MimiNode tweaked_hex;
  PFN_mimiSetQtBoolPropertyROP qt;
  /* Its WinUI setter. */
  PFN_mimiSetWinUiPropertyROP winui;
};

/* The colour as the app has it: its hex, in that colour. */
static void show(Page* p, MimiColor color) {
  mimiSetTextf(p->hex, MIMI_TEXT_PROPERTY_TEXT, "#%02x%02x%02x", color.r,
               color.g, color.b);
  mimiSetTextColor(p->hex, mimiColorRgba(color.r, color.g, color.b, 255));
}

static void picked(void* user, MimiNode node,
                   const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  const MimiEventDataColorChanged* changed = mimiEventAsColorChanged(event);
  if (!changed) return;
  show(p, changed->color);
  mimiSetTextf(p->picks_text, MIMI_TEXT_PROPERTY_TEXT, "Picked %u time(s)",
               ++p->picks);
}

/* The app's sets aren't picks: only the user's count. */
static void set_from_app(void* user, MimiNode node,
                         const MimiEventDataBaseHeader* event) {
  (void)node;
  const Paint* paint = user;
  if (!mimiEventAsClicked(event)) return;
  mimiSetColorWell(paint->page->well, rgb(paint->rgb));
  show(paint->page, rgb(paint->rgb));
}

static void enabled_toggled(void* user, MimiNode node,
                            const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  const MimiEventDataToggled* toggled = mimiEventAsToggled(event);
  if (toggled) mimiSetEnabled(p->well, toggled->checked);
}

static void playground(Page* p, MimiNode page) {
  MimiNode section = ui_section(page, "Try it");
  MimiNode row = ui_row(section, MIMI_SPACING_MD);
  p->well = well(row, "Colour", 0x0078d7, ui_on(picked, p));
  p->hex = mimiText(row, "");
  mimiSetFontWeight(p->hex, MIMI_FONT_WEIGHT_BOLD);
  show(p, rgb(0x0078d7));

  MimiNode buttons = ui_row(section, MIMI_SPACING_SM);
  mimiText(buttons, "Set from the app:");
  for (size_t i = 0; i < UI_LEN(paints); i++) {
    p->paints[i] = (Paint){p, paints[i].rgb};
    mimiButton(buttons, paints[i].name, ui_on(set_from_app, &p->paints[i]));
  }
  MimiNode on = mimiSwitch(ui_row(section, MIMI_SPACING_NONE), "Enabled",
                           ui_on(enabled_toggled, p));
  mimiSetChecked(on, MIMI_TRUE);
  p->picks_text = ui_caption(section, "Picked 0 time(s)");
}

static void tweaked_picked(void* user, MimiNode node,
                           const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  const MimiEventDataColorChanged* changed = mimiEventAsColorChanged(event);
  if (changed)
    mimiSetTextf(p->tweaked_hex, MIMI_TEXT_PROPERTY_TEXT, "#%02x%02x%02x",
                 changed->color.r, changed->color.g, changed->color.b);
}

#if defined(__APPLE__)
static void expanded(MimiNode node, void* view, void* user) {
  (void)node;
  (void)user;
  /* NSColorWellStyleExpanded */
  ((void (*)(void*, SEL, long))objc_msgSend)(
      view, sel_registerName("setColorWellStyle:"), 2);
}
#elif !defined(_WIN32) && !defined(SHOWCASE_KDE)
static void dialog_title(MimiNode node, void* button, void* user) {
  (void)node;
  (void)user;
  void* (*get_dialog)(void*);
  void (*set_title)(void*, const char*);
  *(void**)&get_dialog = ui_gtk_function("gtk_color_dialog_button_get_dialog");
  *(void**)&set_title = ui_gtk_function("gtk_color_dialog_set_title");
  void* dialog = get_dialog(button);
  if (dialog) set_title(dialog, "Pick a Highlight");
}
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
static void corner_radius(MimiNode node, void* element, void* user) {
  (void)node;
  const PFN_mimiSetWinUiPropertyROP* set = user;
  ui_check((*set)(element, "CornerRadius", "16"), "CornerRadius");
}
#endif

static void platform_option(Page* p, MimiNode page) {
  MimiNode section = ui_section(page, "A platform option");
  MimiNode row = ui_row(section, MIMI_SPACING_MD);
  MimiNode tweaked = well(row, "Highlight", 0xffb900, ui_on(tweaked_picked, p));
  p->tweaked_hex = mimiText(row, "#ffb900");
#if defined(__APPLE__)
  const char* about =
      ui_appkit_tweak(tweaked, expanded, NULL)
          ? "AppKit: the expanded style adds a button for the colour panel "
            "beside the swatch."
          : "This port doesn't set it here.";
#elif defined(_WIN32)
  p->winui =
      (PFN_mimiSetWinUiPropertyROP)ui_proc(tweaked, "mimiSetWinUiPropertyROP");
  const char* about =
      p->winui && ui_winui_tweak(tweaked, corner_radius, &p->winui)
          ? "WinUI: a corner radius makes the button a pill."
          : "This port doesn't set it here.";
#elif defined(SHOWCASE_KDE)
  p->qt = (PFN_mimiSetQtBoolPropertyROP)ui_proc(tweaked,
                                                "mimiSetQtBoolPropertyROP");
  const char* about = p->qt && ui_qt_tweak(tweaked, flat, &p->qt)
                          ? "Qt Quick: a flat button shows only its swatch "
                            "until the pointer is over it."
                          : "This port doesn't set it here.";
#else
  const char* about = ui_gtk_function("gtk_color_dialog_button_get_dialog") &&
                              ui_gtk_tweak(tweaked, dialog_title, NULL)
                          ? "GTK: the colour dialog takes the app's title."
                          : "This port doesn't set it here.";
#endif
  ui_caption(section, about);
}

void page_color_well(Showcase* app, MimiNode parent) {
  (void)app;
  Page* p = ui_new(sizeof *p);
  MimiNode page = ui_page(parent, p, NULL);
  gallery(page);
  playground(p, page);
  platform_option(p, page);
}
