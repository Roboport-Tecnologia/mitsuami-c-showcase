/* Text, as mitsuami's examples/text.rs:
   - every text style, from the platform's type ramp;
   - a playground: a paragraph at a width and a line limit, in a colour, a
     weight, italics and an alignment, left to right or right to left;
   - selectable text, which can be selected and copied.
   - a raw platform setting, on the native label: Pango's underline on GTK,
     AppKit's expansion tooltip on macOS, Markdown in Qt Quick's text, WinUI's
     CharacterSpacing (untested: only compiled). */

#if defined(__APPLE__)
#include <objc/message.h>
#include <objc/runtime.h>
#endif

#include <mitsuami/mitsuami_rop_qt_native.h>
#include <mitsuami/mitsuami_rop_winui_native.h>

#include "pages.h"

/* Where the page's platform option is GTK's. */
#if !defined(__APPLE__) && !defined(_WIN32) && !defined(SHOWCASE_KDE)
#define TEXT_GTK 1
#endif

static const char paragraph[] =
    "Being native on each platform is this toolkit's reason to exist. "
    "Widgets behave, size, animate and respond as the platform's own "
    "controls do, and text is set in the platform's own type ramp, wrapping "
    "and cut off as it wraps and cuts off.";

static void gallery(MimiNode page) {
  static const struct {
    const char* name;
    MimiTextStyle style;
  } styles[] = {{"Large title", MIMI_TEXT_STYLE_LARGE_TITLE},
                {"Title", MIMI_TEXT_STYLE_TITLE},
                {"Headline", MIMI_TEXT_STYLE_HEADLINE},
                {"Body", MIMI_TEXT_STYLE_BODY},
                {"Callout", MIMI_TEXT_STYLE_CALLOUT},
                {"Caption", MIMI_TEXT_STYLE_CAPTION},
                {"Monospace", MIMI_TEXT_STYLE_MONOSPACE}};
  MimiNode section = ui_section(page, "Styles");
  MimiNode list = ui_column(section, MIMI_SPACING_XS);
  for (size_t i = 0; i < UI_LEN(styles); i++)
    mimiSetTextStyle(mimiText(list, styles[i].name), styles[i].style);
}

static const char* const colors[] = {
    "Label",   "Secondary label", "Accent",      "Error",
    "Warning", "Success",         "Fixed purple"};
/* The colours, in the order they're listed; the last is fixed. */
static const MimiColor color_values[] = {
    {MIMI_SEMANTIC_COLOR_LABEL, 0, 0, 0, 0},
    {MIMI_SEMANTIC_COLOR_SECONDARY_LABEL, 0, 0, 0, 0},
    {MIMI_SEMANTIC_COLOR_ACCENT, 0, 0, 0, 0},
    {MIMI_SEMANTIC_COLOR_ERROR, 0, 0, 0, 0},
    {MIMI_SEMANTIC_COLOR_WARNING, 0, 0, 0, 0},
    {MIMI_SEMANTIC_COLOR_SUCCESS, 0, 0, 0, 0},
    {MIMI_SEMANTIC_COLOR_NONE, 0x80, 0x40, 0xc0, 255}};
static const char* const weights[] = {"Regular", "Medium", "Semibold", "Bold"};
static const MimiFontWeight weight_values[] = {
    MIMI_FONT_WEIGHT_REGULAR, MIMI_FONT_WEIGHT_MEDIUM,
    MIMI_FONT_WEIGHT_SEMIBOLD, MIMI_FONT_WEIGHT_BOLD};
static const char* const alignments[] = {"Start", "Center", "End"};
static const MimiTextAlign alignment_values[] = {
    MIMI_TEXT_ALIGN_START, MIMI_TEXT_ALIGN_CENTER, MIMI_TEXT_ALIGN_END};
static const char* const truncations[] = {"Start", "Middle", "End"};
static const MimiTruncation truncation_values[] = {
    MIMI_TRUNCATION_START, MIMI_TRUNCATION_MIDDLE, MIMI_TRUNCATION_END};

typedef struct {
  MimiNode text, lines_label, width_label;
  /* The platform option's Qt setter. */
  PFN_mimiSetQtIntPropertyROP qt;
  /* Its WinUI setter. */
  PFN_mimiSetWinUiPropertyROP winui;
} State;

static void lines_changed(void* user, MimiNode node,
                          const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  const MimiEventDataNumberChanged* changed = mimiEventAsNumberChanged(event);
  if (!changed) return;
  mimiSetMaxLines(s->text, changed->value);
  if ((unsigned)changed->value == 0)
    mimiSetText(s->lines_label, "Lines (all)");
  else
    mimiSetTextf(s->lines_label, MIMI_TEXT_PROPERTY_TEXT, "Lines (%u)",
                 (unsigned)changed->value);
}

static void width_changed(void* user, MimiNode node,
                          const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  const MimiEventDataNumberChanged* changed = mimiEventAsNumberChanged(event);
  if (!changed) return;
  mimiSetWidth(s->text, UI_PT((float)changed->value));
  mimiSetTextf(s->width_label, MIMI_TEXT_PROPERTY_TEXT, "Width (%.0f)",
               changed->value);
}

static void truncation_chosen(void* user, MimiNode node,
                              const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  const MimiEventDataSelectionChanged* chosen =
      mimiEventAsSelectionChanged(event);
  if (chosen && chosen->index < UI_LEN(truncation_values))
    mimiSetTruncation(s->text, truncation_values[chosen->index]);
}

static void color_chosen(void* user, MimiNode node,
                         const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  const MimiEventDataSelectionChanged* chosen =
      mimiEventAsSelectionChanged(event);
  if (chosen && chosen->index < UI_LEN(color_values))
    mimiSetTextColor(s->text, color_values[chosen->index]);
}

static void weight_chosen(void* user, MimiNode node,
                          const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  const MimiEventDataSelectionChanged* chosen =
      mimiEventAsSelectionChanged(event);
  if (chosen && chosen->index < UI_LEN(weight_values))
    mimiSetFontWeight(s->text, weight_values[chosen->index]);
}

static void alignment_chosen(void* user, MimiNode node,
                             const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  const MimiEventDataSelectionChanged* chosen =
      mimiEventAsSelectionChanged(event);
  if (chosen && chosen->index < UI_LEN(alignment_values))
    mimiSetTextAlign(s->text, alignment_values[chosen->index]);
}

static void italic_toggled(void* user, MimiNode node,
                           const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  const MimiEventDataToggled* toggled = mimiEventAsToggled(event);
  if (toggled) mimiSetItalic(s->text, toggled->checked);
}

static void rtl_toggled(void* user, MimiNode node,
                        const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  const MimiEventDataToggled* toggled = mimiEventAsToggled(event);
  if (toggled)
    mimiSetTextDirection(s->text, toggled->checked ? MIMI_TEXT_DIRECTION_RTL
                                                   : MIMI_TEXT_DIRECTION_LTR);
}

static void slider(MimiNode form, const char* label, double min, double max,
                   double step, double value, void* on) {
  MimiNode node = mimiSlider(form, on);
  mimiSetLabel(node, label);
  mimiSetNumberRange(node, min, max, step);
  mimiSetValueNumber(node, value);
}

static void choice(MimiNode form, const char* label, const char* const* options,
                   uint32_t count, int32_t chosen, void* on) {
  MimiNode select = mimiSelect(ui_row(form, MIMI_SPACING_NONE), on);
  mimiSetLabel(select, label);
  mimiSetOptions(select, count, options);
  mimiSetSelected(select, chosen);
}

static void toggle(MimiNode form, const char* label, void* on) {
  mimiSwitch(ui_row(form, MIMI_SPACING_NONE), label, on);
}

static void playground(State* s, MimiNode page) {
  MimiNode section = ui_section(page, "Try it");
  MimiNode form = ui_form(section);
  s->lines_label = mimiText(form, "Lines (2)");
  slider(form, "Lines", 0, 6, 1, 2, ui_on(lines_changed, s));
  mimiText(form, "Cut off at");
  choice(form, "Cut off at", truncations, UI_LEN(truncations), 2,
         ui_on(truncation_chosen, s));
  s->width_label = mimiText(form, "Width (320)");
  slider(form, "Width", 120, 480, 0, 320, ui_on(width_changed, s));
  mimiText(form, "Colour");
  choice(form, "Colour", colors, UI_LEN(colors), 0, ui_on(color_chosen, s));
  mimiText(form, "Weight");
  choice(form, "Weight", weights, UI_LEN(weights), 0, ui_on(weight_chosen, s));
  mimiText(form, "Alignment");
  choice(form, "Alignment", alignments, UI_LEN(alignments), 0,
         ui_on(alignment_chosen, s));
  mimiText(form, "Italic");
  toggle(form, "Italic", ui_on(italic_toggled, s));
  mimiText(form, "Right to left");
  toggle(form, "Right to left", ui_on(rtl_toggled, s));
  s->text = mimiText(section, paragraph, .width = UI_PT(320));
  mimiSetMaxLines(s->text, 2);
  /* Left to right while the switch is off, whatever the app's language. */
  mimiSetTextDirection(s->text, MIMI_TEXT_DIRECTION_LTR);
}

/* Made outside the tree, then put in it: selectable is set before the text
   is in a window, as a platform may not change it after. */
static void selectable(MimiNode parent, const char* text) {
  MimiNodeCreateInfo info = {.type = MIMI_TYPE_NODE_CREATE_INFO,
                             .kind = MIMI_NODE_KIND_TEXT,
                             .text = text};
  MimiNode node = MIMI_NULL_HANDLE;
  ui_check(mimiCreateNode(ui_instance(parent), &info, &node), "text");
  mimiSetSelectable(node, MIMI_TRUE);
  ui_check(mimiAppendChildren(parent, 1, &node), "append");
}

/* Text that can be selected and copied, beside a label that can't: drawn
   the same, as each platform draws a selectable label. */
static void selectables(MimiNode page) {
  MimiNode section = ui_section(page, "Selectable");
  MimiNode grid = ui_grid(section, 2, MIMI_SPACING_MD, MIMI_SPACING_SM);
  mimiText(grid, "Licence key");
  selectable(grid, "ABCD-1234-EFGH-5678");
  mimiText(grid, "Machine");
  selectable(grid, "Windows 98 SE, 64 MB");
  ui_caption(section, "Drag across the values to select them, and copy them.");
}

/* The platform's own setting for a label, past what mitsuami's props say.
   It runs again when they change: setting the same again changes
   nothing. */
#if defined(__APPLE__)
static void expansion_tooltips(MimiNode node, void* field, void* user) {
  (void)node;
  (void)user;
  ((void (*)(void*, SEL, BOOL))objc_msgSend)(
      field, sel_registerName("setAllowsExpansionToolTips:"), YES);
}
#elif defined(TEXT_GTK)
static void underline(MimiNode node, void* label, void* user) {
  (void)node;
  (void)user;
  void* (*list_new)(void);
  void* (*underline_new)(int);
  void (*insert)(void*, void*);
  void (*set_attributes)(void*, void*);
  void (*unref)(void*);
  *(void**)&list_new = ui_gtk_function("pango_attr_list_new");
  *(void**)&underline_new = ui_gtk_function("pango_attr_underline_new");
  *(void**)&insert = ui_gtk_function("pango_attr_list_insert");
  *(void**)&set_attributes = ui_gtk_function("gtk_label_set_attributes");
  *(void**)&unref = ui_gtk_function("pango_attr_list_unref");
  if (!list_new || !underline_new || !insert || !set_attributes || !unref)
    return;
  void* attributes = list_new();
  /* PANGO_UNDERLINE_SINGLE; the list takes the attribute. */
  insert(attributes, underline_new(1));
  set_attributes(label, attributes);
  unref(attributes);
}
#endif

/* Markup only where the tweak renders it; elsewhere it would show as
   is. On AppKit, a line too long to fit, for the tooltip. */
#if defined(__APPLE__)
#define SAMPLE                                                             \
  "text, cut off where the line ends: hover over it to read the rest, as " \
  "Finder shows a file name too long for its column"
#elif defined(SHOWCASE_KDE)
#define SAMPLE "text, with **some** of it _marked up_"
#else
#define SAMPLE "text, as the tweak shows it"
#endif

#if defined(SHOWCASE_KDE)
/* `set` is the extension's setter, looked up when the page is built: a
   tweak makes no mimi calls. */
static void markdown(MimiNode node, void* item, void* user) {
  (void)node;
  const PFN_mimiSetQtIntPropertyROP* set = user;
  /* Text.MarkdownText */
  ui_check((*set)(item, "textFormat", 3), "textFormat");
}
#elif defined(_WIN32)
/* `set` is the extension's setter, looked up when the page is built: a
   tweak makes no mimi calls. */
static void spaced(MimiNode node, void* element, void* user) {
  (void)node;
  const PFN_mimiSetWinUiPropertyROP* set = user;
  ui_check((*set)(element, "CharacterSpacing", "200"), "CharacterSpacing");
}
#endif

static void platform_option(PFN_mimiSetQtIntPropertyROP* qt,
                            PFN_mimiSetWinUiPropertyROP* winui, MimiNode page) {
  (void)qt;
  (void)winui;
  MimiNode section = ui_section(page, "A platform option");
  MimiNode plain = mimiText(section, "Plain " SAMPLE);
  mimiSetMaxLines(plain, 1);
  MimiNode tweaked = mimiText(section, "Tweaked " SAMPLE);
  mimiSetMaxLines(tweaked, 1);
#if defined(__APPLE__)
  const char* about =
      ui_appkit_tweak(tweaked, expansion_tooltips, NULL)
          ? "AppKit: allowsExpansionToolTips shows the whole text in a "
            "tooltip, under the pointer, when it's cut off."
          : "This port doesn't set it here.";
#elif defined(_WIN32)
  *winui =
      (PFN_mimiSetWinUiPropertyROP)ui_proc(tweaked, "mimiSetWinUiPropertyROP");
  const char* about = *winui && ui_winui_tweak(tweaked, spaced, winui)
                          ? "WinUI: CharacterSpacing spreads the letters, in "
                            "thousandths of an em."
                          : "This port doesn't set it here.";
#elif defined(SHOWCASE_KDE)
  *qt =
      (PFN_mimiSetQtIntPropertyROP)ui_proc(tweaked, "mimiSetQtIntPropertyROP");
  const char* about =
      *qt && ui_qt_tweak(tweaked, markdown, qt)
          ? "Qt Quick: textFormat MarkdownText renders the text as Markdown."
          : "This port doesn't set it here.";
#else
  bool gtk = ui_gtk_function("gtk_label_set_attributes") &&
             ui_gtk_function("pango_attr_underline_new") &&
             ui_gtk_tweak(tweaked, underline, NULL);
  const char* about = gtk ? "GTK: Pango attributes style runs of the text, "
                            "here all of it underlined."
                          : "This port doesn't set it here.";
#endif
  ui_caption(section, about);
}

void page_text(Showcase* app, MimiNode parent) {
  (void)app;
  State* s = ui_new(sizeof *s);
  MimiNode page = ui_page(parent, s, NULL);
  gallery(page);
  playground(s, page);
  selectables(page);
  platform_option(&s->qt, &s->winui, page);
}
