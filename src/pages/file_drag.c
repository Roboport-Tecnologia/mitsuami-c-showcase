/* Dragging files out, as mitsuami's examples/file_drag.rs:
   - the page makes a few files and a folder in a folder of its own and
     lists them, in a list and in a table. Drag a row to the file manager,
     the desktop or another app: it gets a copy of the file. Select several
     and drag one of them to drag them all;
   - "Notes (no file)" has no file, so it doesn't drag;
   - dragging isn't reachable from the keyboard or a screen reader, so
     Copy Paths puts the selection's paths on the clipboard.
   Paths are the platform's: on Unix its bytes, on Windows UTF-8, made
   through the wide calls (a name with a lone surrogate, which WTF-8
   keeps, comes out replaced). */

#if !defined(_WIN32)
#define _POSIX_C_SOURCE 200809L
#include <sys/stat.h>
#else
#include <windows.h>
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pages.h"
#include "paths.h"

/* A row's key is its item's index. */
static const struct {
  const char *name, *kind;
  bool file, folder;
} items[] = {
    {"Report.txt", "Plain text", true, false},
    {"Budget.csv", "CSV document", true, false},
    {"Draft.md", "Markdown", true, false},
    {"Holiday photos", "Folder", true, true},
    {"Notes (no file)", "Nothing to drag", false, false},
};
#define ITEMS UI_LEN(items)

/* A copy on its way to the clipboard: how many paths it has. */
typedef struct Copy {
  struct State* state;
  unsigned count;
  struct Copy* next;
} Copy;

typedef struct State {
  char* folder;
  char* paths[ITEMS];
  MimiNode page, list, table, copy, status;
  /* The copies not yet answered, freed with the page. */
  Copy* copies;
} State;

static void* must(void* memory) {
  if (!memory) abort();
  return memory;
}

/* The items, their files made if missing: the folder first, which makes
   the one they're in. */
static void make_items(State* s) {
  s->folder = paths_example_folder("mitsuami drag example");
  for (size_t i = 0; i < ITEMS; i++) {
    s->paths[i] = paths_join(s->folder, items[i].name);
    if (items[i].folder) paths_make_folders(s->paths[i]);
  }
  for (size_t i = 0; i < ITEMS; i++) {
    if (!items[i].file || items[i].folder || paths_exists(s->paths[i]))
      continue;
    FILE* file = paths_open(s->paths[i], "w");
    if (file) {
      fprintf(file, "This is %s, dragged out of mitsuami.\n", items[i].name);
      fclose(file);
    }
  }
}

/* Every row, and the files of those that have one. */
static void set_rows(const State* s, MimiNode node) {
  MimiRowKey keys[ITEMS], file_keys[ITEMS];
  const char* paths[ITEMS];
  uint32_t files = 0;
  for (size_t i = 0; i < ITEMS; i++) {
    keys[i] = i;
    if (items[i].file) {
      file_keys[files] = i;
      paths[files++] = s->paths[i];
    }
  }
  ui_check(mimiSetRows(node, ITEMS, keys), "rows");
  ui_check(mimiSetRowFiles(node, files, file_keys, paths), "row files");
}

static void item_row(MimiNode list, MimiNode row, MimiRowKey key,
                     void* userData) {
  (void)list;
  (void)userData;
  if (key >= ITEMS) return;
  MimiNode line =
      mimiRow(row, .alignItems = MIMI_ALIGN_CENTER,
              .padding = {UI_SP(XS), UI_SP(MD), UI_SP(XS), UI_SP(MD)});
  mimiText(line, items[key].name);
}

static void list_event(void* user, MimiNode node,
                       const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  const MimiEventDataRowSelectionChanged* changed =
      mimiEventAsRowSelectionChanged(event);
  if (!changed) return;
  mimiSetEnabled(s->copy, changed->rowCount > 0);
}

/* A copy's answer, heard once. */
static void copied(void* user, MimiNode node,
                   const MimiEventDataBaseHeader* event) {
  (void)node;
  Copy* c = user;
  State* s = c->state;
  const MimiEventDataRequestFinished* finished =
      mimiEventAsRequestFinished(event);
  if (finished && finished->outcome == MIMI_REQUEST_OUTCOME_COMPLETED)
    mimiSetTextf(s->status, MIMI_TEXT_PROPERTY_TEXT, "Copied %u path(s).",
                 c->count);
  else if (finished)
    mimiSetTextf(s->status, MIMI_TEXT_PROPERTY_TEXT, "Couldn't copy: %s",
                 finished->message ? finished->message : "");
  for (Copy** at = &s->copies; *at; at = &(*at)->next)
    if (*at == c) {
      *at = c->next;
      break;
    }
  free(c);
}

static void copy_paths(void* user, MimiNode node,
                       const MimiEventDataBaseHeader* event) {
  State* s = user;
  if (!mimiEventAsClicked(event)) return;
  uint32_t rows = 0;
  MimiRowKey* chosen = must(mimiGetRowSelectionAlloc(s->list, &rows));
  bool selected[ITEMS] = {false};
  for (uint32_t i = 0; i < rows; i++)
    if (chosen[i] < ITEMS) selected[chosen[i]] = true;
  free(chosen);
  /* The paths, a line each. */
  size_t size = 1;
  unsigned count = 0;
  for (size_t i = 0; i < ITEMS; i++)
    if (selected[i] && items[i].file) size += strlen(s->paths[i]) + 1;
  char* text = must(malloc(size));
  char* end = text;
  for (size_t i = 0; i < ITEMS; i++) {
    if (!selected[i] || !items[i].file) continue;
    if (count++) *end++ = '\n';
    size_t n = strlen(s->paths[i]);
    memcpy(end, s->paths[i], n);
    end += n;
  }
  *end = '\0';
  Copy* c = must(calloc(1, sizeof *c));
  c->state = s;
  c->count = count;
  c->next = s->copies;
  s->copies = c;
  ui_check(mimiSetClipboardText(ui_instance(node), text,
                                ui_request(s->page, copied, c), NULL),
           "clipboard");
  free(text);
}

static void build_cell(MimiNode table, MimiNode cell, MimiRowKey key,
                       uint32_t column, void* userData) {
  (void)table;
  (void)userData;
  if (key < ITEMS)
    mimiText(cell, column == 0 ? items[key].name : items[key].kind);
}

/* The paths go with the page. */
static void gone(void* user, MimiNode node,
                 const MimiEventDataBaseHeader* event) {
  (void)node;
  (void)event;
  State* s = user;
  for (size_t i = 0; i < ITEMS; i++) free(s->paths[i]);
  free(s->folder);
  while (s->copies) {
    Copy* next = s->copies->next;
    free(s->copies);
    s->copies = next;
  }
}

void page_file_drag(Showcase* app, MimiNode parent) {
  (void)app;
  State* s = ui_new(sizeof *s);
  make_items(s);
  /* The page fills the window, as Rust's column grows. */
  MimiNode outer = s->page = ui_page(parent, s, gone);
  mimiSetGrow(outer, 1);
  MimiNode page = mimiColumn(outer, .gap = UI_SP(MD), .grow = 1);
  MimiNode where = mimiText(page, "");
  mimiSetTextf(where, MIMI_TEXT_PROPERTY_TEXT, "In %s", s->folder);
  mimiSetTextColor(where,
                   mimiColorSemantic(MIMI_SEMANTIC_COLOR_SECONDARY_LABEL));

  ui_heading(page, "List");
  s->list = mimiList(page, ui_on(list_event, s), .pfnBuildRow = item_row,
                     .height = UI_PT(150));
  mimiSetSelectionMode(s->list, MIMI_SELECTION_MODE_MULTIPLE);
  mimiSetListStyle(s->list, MIMI_LIST_STYLE_FRAMED);
  set_rows(s, s->list);

  MimiNode copy_row = ui_row(page, MIMI_SPACING_SM);
  s->copy = mimiButton(copy_row, "Copy Paths", ui_on(copy_paths, s));
  mimiSetEnabled(s->copy, MIMI_FALSE);
  s->status = mimiText(copy_row, "");
  mimiSetTestId(s->status, "status");

  ui_heading(page, "Table");
  const MimiTableColumn columns[] = {
      {.type = MIMI_TYPE_TABLE_COLUMN,
       .title = "Name",
       .flags = MIMI_TABLE_COLUMN_EXPAND_BIT},
      {.type = MIMI_TYPE_TABLE_COLUMN, .title = "Kind", .width = 140},
  };
  s->table = mimiTable(page, .columnCount = UI_LEN(columns), .columns = columns,
                       .pfnBuildCell = build_cell, .height = UI_PT(170));
  mimiSetSelectionMode(s->table, MIMI_SELECTION_MODE_MULTIPLE);
  mimiSetListStyle(s->table, MIMI_LIST_STYLE_FRAMED);
  set_rows(s, s->table);
}
