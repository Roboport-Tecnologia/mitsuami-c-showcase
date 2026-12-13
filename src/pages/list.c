/* List, as mitsuami's examples/list.rs:
   - the two styles: edge to edge, and framed, as inside a form;
   - a playground: add and remove rows, select one or several (a switch
     changes the selection mode), activate one (double-click or Return),
     and scroll to the last.
   - a raw platform setting: GTK's separators between rows, AppKit's
     alternating row colours, Qt Quick's keyNavigationWraps, WinUI's
     SingleSelectionFollowsFocus off (untested: only compiled). */

#include <stdio.h>
#include <stdlib.h>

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

static const char* const fruit[] = {
    "Apple", "Banana",   "Cherry", "Date",  "Elderberry", "Fig",
    "Grape", "Honeydew", "Kiwi",   "Lemon", "Mango",      "Nectarine"};

typedef struct {
  /* The rows' numbers, which are their keys, in order: `count` of them in
     room for `room`. */
  MimiRowKey* rows;
  uint32_t count, room;
  MimiRowKey next;
  char activated[32];
  MimiNode list, remove, caption;
#if defined(SHOWCASE_KDE)
  /* Looked up as the page is built: a tweak can make no mimi calls. */
  PFN_mimiSetQtBoolPropertyROP set_bool;
#elif defined(_WIN32)
  /* Looked up as the page is built: a tweak can make no mimi calls. */
  PFN_mimiSetWinUiPropertyROP set_property;
#endif
} Page;

/* Makes room for `want` keys in `*keys`, which has room for `*room`. */
static void reserve(MimiRowKey** keys, uint32_t* room, uint32_t want) {
  if (want <= *room) return;
  uint32_t grown = *room ? *room * 2 : 32;
  if (grown < want) grown = want;
  MimiRowKey* more = realloc(*keys, grown * sizeof *more);
  if (!more) abort();
  *keys = more;
  *room = grown;
}

static void gone(void* user, MimiNode node,
                 const MimiEventDataBaseHeader* event) {
  (void)node;
  (void)event;
  Page* p = user;
  free(p->rows);
}

/* The list's selected rows: `*count` of them, for the caller to free. */
static MimiRowKey* selection(MimiNode list, uint32_t* count) {
  MimiRowKey* keys = mimiGetRowSelectionAlloc(list, count);
  if (!keys) abort();
  return keys;
}

/* A row's content, padded as the Rust page's rows are. */
static void row(MimiNode parent, const char* text) {
  MimiLength x = UI_SP(MD), y = UI_SP(XS);
  MimiNode row =
      mimiRow(parent, .alignItems = MIMI_ALIGN_CENTER,
              .padding = {.top = y, .end = x, .bottom = y, .start = x});
  mimiText(row, text);
}

/* A fruit's key is its place in `fruit`. */
static void fruit_row(MimiNode list, MimiNode parent, MimiRowKey key,
                      void* userData) {
  (void)list;
  (void)userData;
  if (key < UI_LEN(fruit)) row(parent, fruit[key]);
}

/* The fruit, its rows selectable as `mode` says. */
static MimiNode fruit_list(MimiNode parent, MimiListStyle style,
                           MimiSelectionMode mode, float grow) {
  MimiNode list = mimiList(parent, NULL, 0, .pfnBuildRow = fruit_row,
                           .height = UI_PT(140), .grow = grow);
  mimiSetListStyle(list, style);
  mimiSetSelectionMode(list, mode);
  MimiRowKey keys[UI_LEN(fruit)];
  for (size_t i = 0; i < UI_LEN(fruit); i++) keys[i] = i;
  ui_check(mimiSetRows(list, UI_LEN(keys), keys), "rows");
  return list;
}

static void styled(MimiNode parent, const char* caption, MimiListStyle style) {
  MimiNode column = mimiColumn(parent, .gap = UI_SP(SM), .grow = 1);
  ui_caption(column, caption);
  /* Nothing is bound to its selection, so it has none, as in Rust. */
  fruit_list(column, style, MIMI_SELECTION_MODE_NONE, 1);
}

static void gallery(MimiNode page) {
  MimiNode section = ui_section(page, "Styles");
  MimiNode columns = mimiRow(section, .gap = UI_SP(LG));
  styled(columns, "Plain", MIMI_LIST_STYLE_PLAIN);
  styled(columns, "Framed", MIMI_LIST_STYLE_FRAMED);
}

static void show(Page* p) {
  ui_check(mimiSetRows(p->list, p->count, p->rows), "rows");
  uint32_t selected = 0;
  free(selection(p->list, &selected));
  mimiSetEnabled(p->remove, selected > 0);
  mimiSetTextf(p->caption, MIMI_TEXT_PROPERTY_TEXT,
               "%u of %u selected; last activated: %s", selected, p->count,
               p->activated);
}

static void numbered_row(MimiNode list, MimiNode parent, MimiRowKey key,
                         void* userData) {
  (void)list;
  (void)userData;
  char text[32];
  snprintf(text, sizeof text, "Row %llu", (unsigned long long)key);
  row(parent, text);
}

static void list_event(void* user, MimiNode node,
                       const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  const MimiEventDataRowActivated* activated = mimiEventAsRowActivated(event);
  if (activated)
    snprintf(p->activated, sizeof p->activated, "Row %llu",
             (unsigned long long)activated->row);
  else if (!mimiEventAsRowSelectionChanged(event))
    return;
  show(p);
}

static void add(void* user, MimiNode node,
                const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  if (!mimiEventAsClicked(event)) return;
  reserve(&p->rows, &p->room, p->count + 1);
  p->rows[p->count++] = p->next++;
  show(p);
}

static void remove_selected(void* user, MimiNode node,
                            const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  if (!mimiEventAsClicked(event)) return;
  uint32_t count = 0, kept = 0;
  MimiRowKey* chosen = selection(p->list, &count);
  for (uint32_t i = 0; i < p->count; i++) {
    bool selected = false;
    for (uint32_t j = 0; j < count; j++) selected |= chosen[j] == p->rows[i];
    if (!selected) p->rows[kept++] = p->rows[i];
  }
  free(chosen);
  p->count = kept;
  ui_check(mimiSetRowSelection(p->list, 0, NULL), "selection");
  show(p);
}

static void scroll_to_last(void* user, MimiNode node,
                           const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  if (mimiEventAsClicked(event) && p->count)
    ui_check(mimiScrollToRow(p->list, p->rows[p->count - 1]), "scroll");
}

static void several_toggled(void* user, MimiNode node,
                            const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  const MimiEventDataToggled* toggled = mimiEventAsToggled(event);
  if (toggled)
    mimiSetSelectionMode(p->list, toggled->checked
                                      ? MIMI_SELECTION_MODE_MULTIPLE
                                      : MIMI_SELECTION_MODE_SINGLE);
}

static void playground(Page* p, MimiNode page) {
  reserve(&p->rows, &p->room, 20);
  for (unsigned n = 1; n <= 20; n++) p->rows[p->count++] = n;
  p->next = 21;
  snprintf(p->activated, sizeof p->activated, "none");

  MimiNode section = ui_section(page, "Try it");
  MimiNode buttons = ui_row(section, MIMI_SPACING_SM);
  mimiButton(buttons, "Add", ui_on(add, p));
  p->remove = mimiButton(buttons, "Remove selected", ui_on(remove_selected, p));
  mimiButton(buttons, "Scroll to last", ui_on(scroll_to_last, p));
  MimiNode several_row = ui_row(section, MIMI_SPACING_MD);
  mimiText(several_row, "Select several");
  MimiNode several =
      mimiSwitch(several_row, "Select several", ui_on(several_toggled, p));
  mimiSetChecked(several, MIMI_TRUE);
  p->list = mimiList(section, ui_on(list_event, p), 0,
                     .pfnBuildRow = numbered_row, .height = UI_PT(160));
  mimiSetSelectionMode(p->list, MIMI_SELECTION_MODE_MULTIPLE);
  mimiSetListStyle(p->list, MIMI_LIST_STYLE_FRAMED);
  p->caption = ui_caption(section, "");
  show(p);
}

#if defined(__APPLE__)
/* As Rust's tweak: on the list's NSTableView. */
static void stripes(MimiNode node, void* view, void* user) {
  (void)node;
  (void)user;
  BOOL table = ((BOOL (*)(void*, SEL, Class))objc_msgSend)(
      view, sel_registerName("isKindOfClass:"), objc_getClass("NSTableView"));
  if (!table) return;
  ((void (*)(void*, SEL, BOOL))objc_msgSend)(
      view, sel_registerName("setUsesAlternatingRowBackgroundColors:"), YES);
}
#elif defined(SHOWCASE_KDE)
static void wraps(MimiNode node, void* view, void* user) {
  (void)node;
  PFN_mimiSetQtBoolPropertyROP set_bool = *(PFN_mimiSetQtBoolPropertyROP*)user;
  ui_check(set_bool(view, "keyNavigationWraps", MIMI_TRUE),
           "keyNavigationWraps");
}
#elif defined(_WIN32)
static void select_on_space(MimiNode node, void* view, void* user) {
  (void)node;
  PFN_mimiSetWinUiPropertyROP set_property =
      *(PFN_mimiSetWinUiPropertyROP*)user;
  ui_check(set_property(view, "SingleSelectionFollowsFocus", "False"),
           "SingleSelectionFollowsFocus");
}
#endif

static void platform_option(Page* p, MimiNode page) {
  (void)p;
  MimiNode section = ui_section(page, "A platform option");
  /* Its selection is bound in Rust: one row at a time. */
  MimiNode list = fruit_list(section, MIMI_LIST_STYLE_FRAMED,
                             MIMI_SELECTION_MODE_SINGLE, 0);
#if defined(__APPLE__)
  const char* about =
      ui_appkit_tweak(list, stripes, NULL)
          ? "AppKit: usesAlternatingRowBackgroundColors stripes the rows."
          : "This port doesn't set it here.";
#elif defined(_WIN32)
  p->set_property =
      (PFN_mimiSetWinUiPropertyROP)ui_proc(list, "mimiSetWinUiPropertyROP");
  const char* about =
      p->set_property && ui_winui_tweak(list, select_on_space, &p->set_property)
          ? "WinUI: SingleSelectionFollowsFocus off lets the arrow keys move "
            "without selecting; Space selects."
          : "This port doesn't set it here.";
#elif defined(SHOWCASE_KDE)
  p->set_bool =
      (PFN_mimiSetQtBoolPropertyROP)ui_proc(list, "mimiSetQtBoolPropertyROP");
  const char* about = p->set_bool && ui_qt_tweak(list, wraps, &p->set_bool)
                          ? "Qt Quick: keyNavigationWraps moves from the last "
                            "row to the first with the arrow keys, and back."
                          : "This port doesn't set it here.";
#else
  static const UiGtkInt separators = {"gtk_list_view_set_show_separators", 1};
  const char* about = ui_gtk_set_int(list, &separators)
                          ? "GTK: show-separators draws a line between rows."
                          : "This port doesn't set it here.";
#endif
  ui_caption(section, about);
}

void page_list(Showcase* app, MimiNode parent) {
  (void)app;
  Page* p = ui_new(sizeof *p);
  MimiNode page = ui_page(parent, p, gone);
  gallery(page);
  playground(p, page);
  platform_option(p, page);
}
