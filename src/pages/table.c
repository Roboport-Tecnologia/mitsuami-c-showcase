/* Table, as mitsuami's examples/table.rs:
   - files under column headers: a lane, Name (with an icon, taking the
     room left), Size, Kind and Modified;
   - press a header to sort by it; again, the other way round. Kind has no
     sort key, so its header doesn't sort. The app sorts the data: the
     header shows how;
   - select one or several rows, activate one, add and remove rows, and
     scroll to the last;
   - the lane is drawn by the app, as a Git client draws its commit graph:
     a line through every row and a dot in the kind's colour. Its cells
     fill their rows, so the line joins from row to row, and are as wide
     and high as the platform's body font size;
   - a raw platform setting, on a second table of eight files: GTK's
     column separators, AppKit's and Qt Quick's alternating rows, WinUI's
     SingleSelectionFollowsFocus off (untested: only compiled). */

#include <math.h>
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

static const char* const extensions[] = {"txt", "png", "pdf", "zip"};
static const char* const kinds[] = {"Plain Text", "PNG Image", "PDF Document",
                                    "ZIP Archive"};
/* Each kind's dot in the lane. */
static const uint32_t kind_colors[] = {0x3278e6, 0x32aa50, 0xe63c3c, 0xf0961e};

/* A file's id is its row's key. */
typedef struct {
  MimiRowKey id;
  unsigned long long size;
  unsigned modified;
} File;

static File file(MimiRowKey id) {
  File f = {id, (id * 7919 % 5000) * 1024 + 300, (unsigned)(id * 13 % 40)};
  return f;
}

static void human_size(unsigned long long bytes, char* out, size_t size) {
  if (bytes < 1000)
    snprintf(out, size, "%llu bytes", bytes);
  else if (bytes < 1000000)
    snprintf(out, size, "%.0f KB", bytes / 1e3);
  else {
    /* With a point, as Rust's format! writes it. */
    char megabytes[32];
    snprintf(megabytes, sizeof megabytes, "%.1f", bytes / 1e6);
    snprintf(out, size, "%s MB", ui_point(megabytes));
  }
}

enum { LANE, NAME, SIZE, KIND, MODIFIED };
static const char* const by_names[] = {"", "Name", "Size", "", "Modified"};

/* A table's files and how its header sorts them: `count` files in room
   for `room`. */
typedef struct {
  File* files;
  uint32_t count, room;
  uint32_t sort_column;
  MimiSortOrder order;
  MimiNode table;
  /* The lane's cells' side: the platform's body font size, rounded. */
  float lane;
} Files;

/* `main` first: the main table's cells are given the page, as its files. */
typedef struct {
  Files main;
  MimiRowKey next;
  char activated[64];
  MimiNode remove, caption;
  /* The platform option's. */
  Files other;
#if defined(SHOWCASE_KDE)
  /* Looked up as the page is built: a tweak can make no mimi calls. */
  PFN_mimiSetQtBoolPropertyROP set_bool;
#elif defined(_WIN32)
  /* Looked up as the page is built: a tweak can make no mimi calls. */
  PFN_mimiSetWinUiPropertyROP set_property;
#endif
} Page;

/* `items`, with room for `want` of `size` bytes where it has room for
   `*room`. */
static void* reserve(void* items, uint32_t* room, uint32_t want, size_t size) {
  if (want <= *room) return items;
  uint32_t grown = *room ? *room * 2 : 32;
  if (grown < want) grown = want;
  void* more = realloc(items, grown * size);
  if (!more) abort();
  *room = grown;
  return more;
}

static void add_file(Files* f, MimiRowKey id) {
  f->files = reserve(f->files, &f->room, f->count + 1, sizeof *f->files);
  f->files[f->count++] = file(id);
}

static void gone(void* user, MimiNode node,
                 const MimiEventDataBaseHeader* event) {
  (void)node;
  (void)event;
  Page* p = user;
  free(p->main.files);
  free(p->other.files);
}

/* The table's selected rows: `*count` of them, for the caller to free. */
static MimiRowKey* selection(MimiNode table, uint32_t* count) {
  MimiRowKey* keys = mimiGetRowSelectionAlloc(table, count);
  if (!keys) abort();
  return keys;
}

/* Whether `x` goes before `y`, as the header shows. */
static bool before(const Files* p, const File* x, const File* y) {
  long long d = 0;
  if (p->sort_column == SIZE)
    d = (long long)x->size - (long long)y->size;
  else if (p->sort_column == MODIFIED)
    d = (long long)x->modified - (long long)y->modified;
  if (d == 0) d = (long long)x->id - (long long)y->id;
  return p->order == MIMI_SORT_ORDER_DESCENDING ? d > 0 : d < 0;
}

/* An insertion sort: the files are mostly in order already. */
static void sort(Files* p) {
  for (uint32_t i = 1; i < p->count; i++) {
    File f = p->files[i];
    uint32_t j = i;
    for (; j > 0 && before(p, &f, &p->files[j - 1]); j--)
      p->files[j] = p->files[j - 1];
    p->files[j] = f;
  }
}

static File* find(Files* p, MimiRowKey id) {
  for (uint32_t i = 0; i < p->count; i++)
    if (p->files[i].id == id) return &p->files[i];
  return NULL;
}

/* Sorted as the header shows. */
static void show_files(Files* f) {
  sort(f);
  MimiRowKey* keys = malloc((f->count ? f->count : 1) * sizeof *keys);
  if (!keys) abort();
  for (uint32_t i = 0; i < f->count; i++) keys[i] = f->files[i].id;
  ui_check(mimiSetRows(f->table, f->count, keys), "rows");
  free(keys);
}

static void show(Page* p) {
  show_files(&p->main);
  uint32_t selected = 0;
  free(selection(p->main.table, &selected));
  mimiSetEnabled(p->remove, selected > 0);
  mimiSetTextf(
      p->caption, MIMI_TEXT_PROPERTY_TEXT,
      "Sorted by %s, %s; %u of %u selected; last activated: %s",
      by_names[p->main.sort_column],
      p->main.order == MIMI_SORT_ORDER_DESCENDING ? "Descending" : "Ascending",
      selected, p->main.count, p->activated);
}

/* A lane through the rows, drawn to the cell's size: the row is as high as
   the platform makes it. Its `user` is the kind. */
static void draw_lane(MimiNode node, MimiCanvas canvas, MimiExtent2Df size,
                      void* userData) {
  (void)node;
  uint32_t rgb = kind_colors[(uintptr_t)ui_user(userData)];
  float x = size.width / 2, d = 8;
  MimiRect2Df line = {{x - 1, 0}, {2, size.height}};
  mimiCanvasDrawRect(canvas, &line, 0,
                     mimiColorSemantic(MIMI_SEMANTIC_COLOR_SECONDARY_LABEL), 0);
  MimiRect2Df dot = {{x - d / 2, size.height / 2 - d / 2}, {d, d}};
  mimiCanvasDrawEllipse(canvas, &dot,
                        mimiColorRgba((uint8_t)(rgb >> 16), (uint8_t)(rgb >> 8),
                                      (uint8_t)rgb, 255),
                        0);
}

static MimiNode cell_text(MimiNode parent, const char* text, bool end) {
  MimiNode node = mimiText(parent, text);
  mimiSetMaxLines(node, 1);
  if (end) mimiSetTextAlign(node, MIMI_TEXT_ALIGN_END);
  return node;
}

static void build_cell(MimiNode table, MimiNode cell, MimiRowKey key,
                       uint32_t column, void* userData) {
  (void)table;
  Files* files = ui_user(userData);
  const File* f = find(files, key);
  if (!f) return;
  size_t kind = f->id % 4;
  char text[64];
  switch (column) {
    case LANE: {
      MimiNode lane =
          mimiDrawn(cell, .userData = ui_on(NULL, (void*)(uintptr_t)kind),
                    .size = {files->lane, files->lane}, .pfnDraw = draw_lane,
                    .grow = 1, .alignSelf = MIMI_ALIGN_STRETCH);
      mimiSetA11yRole(lane, MIMI_A11Y_ROLE_IMAGE);
      break;
    }
    case NAME: {
      MimiNode row = ui_row(cell, MIMI_SPACING_SM);
      bool image = kind == 1;
      MimiNode icon =
          mimiIcon(row, image ? UI_ICON("photo", "image-x-generic",
                                        "image-x-generic", "\xEE\xAE\x9F")
                              : UI_ICON("doc", "text-x-generic",
                                        "text-x-generic", "\xEE\xA2\xA5"));
      mimiSetA11yHidden(icon, MIMI_TRUE);
      snprintf(text, sizeof text, "File %llu.%s", (unsigned long long)f->id,
               extensions[kind]);
      MimiNode name =
          mimiText(row, text, .grow = 1, .shrink = 1, .basis = UI_PT(0));
      mimiSetMaxLines(name, 1);
      break;
    }
    case SIZE:
      human_size(f->size, text, sizeof text);
      cell_text(cell, text, true);
      break;
    case KIND:
      cell_text(cell, kinds[kind], false);
      break;
    default:
      if (f->modified == 0)
        snprintf(text, sizeof text, "Today");
      else if (f->modified == 1)
        snprintf(text, sizeof text, "Yesterday");
      else
        snprintf(text, sizeof text, "%u days ago", f->modified);
      cell_text(cell, text, false);
  }
}

static void table_event(void* user, MimiNode node,
                        const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  const MimiEventDataRowActivated* activated = mimiEventAsRowActivated(event);
  const MimiEventDataTableSortChanged* sorted =
      mimiEventAsTableSortChanged(event);
  if (activated) {
    snprintf(p->activated, sizeof p->activated, "File %llu.%s",
             (unsigned long long)activated->row,
             extensions[activated->row % 4]);
  } else if (sorted) {
    p->main.sort_column = sorted->column;
    p->main.order = sorted->order;
  } else if (!mimiEventAsRowSelectionChanged(event)) {
    return;
  }
  show(p);
}

static void add(void* user, MimiNode node,
                const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  if (!mimiEventAsClicked(event)) return;
  MimiRowKey id = p->next++;
  add_file(&p->main, id);
  show_files(&p->main);
  ui_check(mimiSetRowSelection(p->main.table, 1, &id), "selection");
  show(p);
}

static void remove_selected(void* user, MimiNode node,
                            const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  if (!mimiEventAsClicked(event)) return;
  Files* f = &p->main;
  uint32_t count = 0, kept = 0;
  MimiRowKey* selected = selection(f->table, &count);
  for (uint32_t i = 0; i < f->count; i++) {
    bool doomed = false;
    for (uint32_t j = 0; j < count; j++)
      doomed |= selected[j] == f->files[i].id;
    if (!doomed) f->files[kept++] = f->files[i];
  }
  free(selected);
  f->count = kept;
  ui_check(mimiSetRowSelection(p->main.table, 0, NULL), "selection");
  show(p);
}

static void scroll_to_last(void* user, MimiNode node,
                           const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  Files* f = &p->main;
  if (mimiEventAsClicked(event) && f->count)
    ui_check(mimiScrollToRow(f->table, f->files[f->count - 1].id), "scroll");
}

static void several_toggled(void* user, MimiNode node,
                            const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  const MimiEventDataToggled* toggled = mimiEventAsToggled(event);
  if (toggled)
    mimiSetSelectionMode(p->main.table, toggled->checked
                                            ? MIMI_SELECTION_MODE_MULTIPLE
                                            : MIMI_SELECTION_MODE_SINGLE);
}

/* The page's columns, and a table of them sorted by Name. */
static MimiNode files_table(MimiNode parent, Files* f, UiHandler handler,
                            void* user, float height, float grow) {
  /* WinUI's header pads its title more, and keeps room for the sort
     glyph. */
#ifdef _WIN32
  float lane = mimiGetToolkit() == MIMI_TOOLKIT_WINUI ? 72 : 44;
#else
  float lane = 44;
#endif
  const MimiTableColumn columns[] = {
      {MIMI_TYPE_TABLE_COLUMN, NULL, "Lane", lane,
       MIMI_TABLE_COLUMN_FILLS_ROW_BIT},
      {MIMI_TYPE_TABLE_COLUMN, NULL, "Name", 0,
       MIMI_TABLE_COLUMN_EXPAND_BIT | MIMI_TABLE_COLUMN_SORTABLE_BIT},
      {MIMI_TYPE_TABLE_COLUMN, NULL, "Size", 80,
       MIMI_TABLE_COLUMN_SORTABLE_BIT},
      {MIMI_TYPE_TABLE_COLUMN, NULL, "Kind", 110, 0},
      {MIMI_TYPE_TABLE_COLUMN, NULL, "Modified", 100,
       MIMI_TABLE_COLUMN_SORTABLE_BIT},
  };
  f->sort_column = NAME;
  f->order = MIMI_SORT_ORDER_ASCENDING;
  MimiPlatformMetrics metrics = {.type = MIMI_TYPE_PLATFORM_METRICS};
  ui_check(mimiGetPlatformMetrics(ui_instance(parent), &metrics), "metrics");
  f->lane = roundf(metrics.bodySize);
  f->table =
      mimiTable(parent, ui_on(handler, user), .columnCount = UI_LEN(columns),
                .columns = columns, .pfnBuildCell = build_cell,
                .height = UI_PT(height), .grow = grow);
  ui_check(mimiSetTableSort(f->table, NAME, MIMI_SORT_ORDER_ASCENDING), "sort");
  return f->table;
}

static void playground(Page* p, MimiNode page) {
  for (MimiRowKey id = 0; id < 200; id++) add_file(&p->main, id);
  p->next = 200;
  snprintf(p->activated, sizeof p->activated, "none");

  MimiNode section = ui_section(page, "Files");
  mimiSetGrow(section, 1);
  MimiNode buttons = ui_row(section, MIMI_SPACING_SM);
  mimiButton(buttons, "Add", ui_on(add, p));
  p->remove = mimiButton(buttons, "Remove selected", ui_on(remove_selected, p));
  mimiButton(buttons, "Scroll to last", ui_on(scroll_to_last, p));
  mimiText(buttons, "Select several");
  MimiNode several =
      mimiSwitch(buttons, "Select several", ui_on(several_toggled, p));
  mimiSetChecked(several, MIMI_TRUE);

  MimiNode table = files_table(section, &p->main, table_event, p, 300, 1);
  mimiSetSelectionMode(table, MIMI_SELECTION_MODE_MULTIPLE);
  mimiSetListStyle(table, MIMI_LIST_STYLE_FRAMED);
  p->caption = ui_caption(section, "");
  show(p);
}

/* The platform option's table sorts itself, as the header asks. */
static void other_event(void* user, MimiNode node,
                        const MimiEventDataBaseHeader* event) {
  (void)node;
  Files* f = user;
  const MimiEventDataTableSortChanged* sorted =
      mimiEventAsTableSortChanged(event);
  if (!sorted) return;
  f->sort_column = sorted->column;
  f->order = sorted->order;
  show_files(f);
}

#if defined(__APPLE__)
/* As Rust's tweak: on the table's NSTableView. */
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
static void stripes(MimiNode node, void* view, void* user) {
  (void)node;
  PFN_mimiSetQtBoolPropertyROP set_bool = *(PFN_mimiSetQtBoolPropertyROP*)user;
  ui_check(set_bool(view, "alternatingRows", MIMI_TRUE), "alternatingRows");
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
  Files* f = &p->other;
  for (MimiRowKey id = 0; id < 8; id++) add_file(f, id);
  MimiNode section = ui_section(page, "A platform option");
  MimiNode table = files_table(section, f, other_event, f, 180, 0);
  /* Nothing is bound to its selection, so it has none, as in Rust. */
  mimiSetSelectionMode(table, MIMI_SELECTION_MODE_NONE);
  show_files(f);
#if defined(__APPLE__)
  const char* about =
      ui_appkit_tweak(table, stripes, NULL)
          ? "AppKit: usesAlternatingRowBackgroundColors stripes the rows."
          : "This port doesn't set it here.";
#elif defined(_WIN32)
  p->set_property =
      (PFN_mimiSetWinUiPropertyROP)ui_proc(table, "mimiSetWinUiPropertyROP");
  const char* about =
      p->set_property &&
              ui_winui_tweak(table, select_on_space, &p->set_property)
          ? "WinUI: SingleSelectionFollowsFocus off lets the arrow keys move "
            "without selecting; Space selects."
          : ui_no_winui();
#elif defined(SHOWCASE_KDE)
  p->set_bool =
      (PFN_mimiSetQtBoolPropertyROP)ui_proc(table, "mimiSetQtBoolPropertyROP");
  const char* about = p->set_bool && ui_qt_tweak(table, stripes, &p->set_bool)
                          ? "Qt Quick: alternatingRows stripes the rows."
                          : "This port doesn't set it here.";
#else
  static const UiGtkInt separators = {
      "gtk_column_view_set_show_column_separators", 1};
  const char* about =
      ui_gtk_set_int(table, &separators)
          ? "GTK: show-column-separators draws a line between columns."
          : "This port doesn't set it here.";
#endif
  ui_caption(section, about);
}

void page_table(Showcase* app, MimiNode parent) {
  (void)app;
  Page* p = ui_new(sizeof *p);
  MimiNode page = ui_page(parent, p, gone);
  playground(p, page);
  platform_option(p, page);
}
