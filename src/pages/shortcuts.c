/* Shortcuts with keys that type no character, as mitsuami's
   examples/shortcuts.rs: a folder browser's Go and File menus, in the
   window's menu bar, with the keys the platform's file manager uses. Each
   platform shows them its own way (⌘↑ on macOS, Alt+Up elsewhere).
   - Go › Back, Forward and Enclosing Folder, and Home.
   - File › Move to Trash, and Rename (F2 off macOS; Finder has none).
   - File › Open has none of its own: the list opens a row on a
     double-click or Return.
   The menus go when the page is left. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pages.h"

#define DEPTH 4

/* The folders in a folder, by its depth. */
static const char* const levels[][3] = {{"Documents", "Music", "Pictures"},
                                        {"2025", "2026", NULL},
                                        {"Spring", "Autumn", NULL}};

typedef struct {
  char names[DEPTH][16];
  size_t depth;
} Path;

/* A list of paths that grows as needed: the history, the trashed. */
typedef struct {
  Path* items;
  size_t count, capacity;
} Paths;

static void push(Paths* paths, const Path* path) {
  if (paths->count == paths->capacity) {
    paths->capacity = paths->capacity ? paths->capacity * 2 : 16;
    paths->items =
        realloc(paths->items, paths->capacity * sizeof *paths->items);
    if (!paths->items) abort();
  }
  paths->items[paths->count++] = *path;
}

static Path pop(Paths* paths) { return paths->items[--paths->count]; }

typedef struct {
  MimiInstance instance;
  MimiNode window;
  Path path;
  Paths back, forward, trashed;
  MimiNode title, list, log;
} Page;

/* A folder's row: its depth and its place in its folder. Its name follows
   from both, so a row keeps its key across folders only where it keeps
   its name. */
static MimiRowKey key_of(size_t depth, size_t index) {
  return depth * 16 + index + 1;
}

static const char* name_of(MimiRowKey key) {
  size_t depth = (size_t)(key - 1) / 16, index = (size_t)(key - 1) % 16;
  if (key < 1 || depth >= UI_LEN(levels) || index >= UI_LEN(levels[0]))
    return NULL;
  return levels[depth][index];
}

/* The selected row's name, or NULL: read from the list, which drops a
   selected row the app takes out without saying so. */
static const char* selected_name(const Page* p) {
  uint32_t count = 0;
  MimiRowKey* rows = mimiGetRowSelectionAlloc(p->list, &count);
  const char* name = rows && count ? name_of(rows[0]) : NULL;
  free(rows);
  return name;
}

static MimiBool32 same(const Path* a, const Path* b) {
  if (a->depth != b->depth) return MIMI_FALSE;
  for (size_t i = 0; i < a->depth; i++)
    if (strcmp(a->names[i], b->names[i]) != 0) return MIMI_FALSE;
  return MIMI_TRUE;
}

static Path child(const Path* path, const char* name) {
  Path to = *path;
  if (to.depth < DEPTH)
    snprintf(to.names[to.depth++], sizeof to.names[0], "%s", name);
  return to;
}

enum { OPEN = 1, TRASH, RENAME, BACK, FORWARD, UP, HOME };

/* The window's menus, as the browser's state has them. */
static void set_menus(Page* p) {
  MimiBool32 none = selected_name(p) == NULL, top = p->path.depth == 0;
#if defined(__APPLE__)
  const MimiShortcutModifierFlags primary = MIMI_SHORTCUT_MODIFIER_PRIMARY_BIT;
  MimiShortcut back = {MIMI_KEY_CHARACTER, '[', primary},
               forward = {MIMI_KEY_CHARACTER, ']', primary},
               up = {MIMI_KEY_UP, 0, primary},
               home = {MIMI_KEY_CHARACTER, 'h',
                       primary | MIMI_SHORTCUT_MODIFIER_SHIFT_BIT},
               trash = {MIMI_KEY_BACKSPACE, 0, primary}, rename = {0, 0, 0};
#else
  const MimiShortcutModifierFlags alt = MIMI_SHORTCUT_MODIFIER_ALT_BIT;
  MimiShortcut back = {MIMI_KEY_LEFT, 0, alt},
               forward = {MIMI_KEY_RIGHT, 0, alt}, up = {MIMI_KEY_UP, 0, alt},
               home = {MIMI_KEY_HOME, 0, alt}, trash = {MIMI_KEY_DELETE, 0, 0},
               rename = {MIMI_KEY_FUNCTION, 2, 0};
#endif
  MimiMenuItem menus[] = {
      MIMI_MENU_SUBMENU("File"),
      MIMI_MENU_ITEM(OPEN, "Open", .disabled = none),
      MIMI_MENU_ITEM(TRASH, "Move to Trash", .shortcut = trash,
                     .disabled = none),
      MIMI_MENU_ITEM(RENAME, "Rename\xE2\x80\xA6", .shortcut = rename,
                     .disabled = none),
      MIMI_MENU_SUBMENU_END,
      MIMI_MENU_SUBMENU("Go"),
      MIMI_MENU_ITEM(BACK, "Back", .shortcut = back,
                     .disabled = p->back.count == 0),
      MIMI_MENU_ITEM(FORWARD, "Forward", .shortcut = forward,
                     .disabled = p->forward.count == 0),
      MIMI_MENU_ITEM(UP, "Enclosing Folder", .shortcut = up, .disabled = top),
      MIMI_MENU_SEPARATOR,
      MIMI_MENU_ITEM(HOME, "Home", .shortcut = home, .disabled = top),
      MIMI_MENU_SUBMENU_END,
  };
  ui_check(mimiSetMenuBar(p->instance, p->window, UI_LEN(menus), menus),
           "menu bar");
}

static void show(Page* p) {
  MimiRowKey keys[UI_LEN(levels[0])];
  uint32_t n = 0;
  for (size_t i = 0; p->path.depth < UI_LEN(levels) && i < UI_LEN(keys) &&
                     levels[p->path.depth][i];
       i++) {
    Path item = child(&p->path, levels[p->path.depth][i]);
    MimiBool32 gone = MIMI_FALSE;
    for (size_t t = 0; t < p->trashed.count; t++)
      gone |= same(&item, &p->trashed.items[t]);
    if (!gone) keys[n++] = key_of(p->path.depth, i);
  }
  ui_check(mimiSetRows(p->list, n, keys), "rows");
  char title[128] = "Home";
  for (size_t i = 0; i < p->path.depth; i++) {
    strncat(title, " \xE2\x80\xBA ", sizeof title - strlen(title) - 1);
    strncat(title, p->path.names[i], sizeof title - strlen(title) - 1);
  }
  mimiSetText(p->title, title);
  set_menus(p);
}

static void deselect(Page* p) {
  ui_check(mimiSetRowSelection(p->list, 0, NULL), "selection");
}

static void go(Page* p, Path to) {
  push(&p->back, &p->path);
  p->forward.count = 0;
  p->path = to;
  deselect(p);
}

static void chosen(Page* p, uint32_t id) {
  const char* selected = selected_name(p);
  switch (id) {
    case OPEN:
      if (selected) go(p, child(&p->path, selected));
      break;
    case TRASH:
      if (selected) {
        Path item = child(&p->path, selected);
        push(&p->trashed, &item);
      }
      deselect(p);
      mimiSetText(p->log, "Moved to the Trash.");
      break;
    case RENAME:
      mimiSetTextf(p->log, MIMI_TEXT_PROPERTY_TEXT, "Rename %s.",
                   selected ? selected : "");
      break;
    case BACK:
      if (!p->back.count) break;
      push(&p->forward, &p->path);
      p->path = pop(&p->back);
      break;
    case FORWARD:
      if (!p->forward.count) break;
      push(&p->back, &p->path);
      p->path = pop(&p->forward);
      break;
    case UP:
      if (p->path.depth) {
        Path to = p->path;
        to.depth--;
        go(p, to);
      }
      break;
    case HOME:
      if (p->path.depth) go(p, (Path){{{0}}, 0});
      break;
  }
  show(p);
}

/* The window's events, while the page is shown: its menu bar's. */
static void window_event(void* user, MimiNode node,
                         const MimiEventDataBaseHeader* event) {
  (void)node;
  const MimiEventDataMenuItemChosen* item = mimiEventAsMenuItemChosen(event);
  if (item && item->menu == MIMI_MENU_TARGET_MENU_BAR)
    chosen(user, item->itemId);
}

static void list_event(void* user, MimiNode node,
                       const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  const MimiEventDataRowSelectionChanged* changed =
      mimiEventAsRowSelectionChanged(event);
  const MimiEventDataRowActivated* activated = mimiEventAsRowActivated(event);
  if (changed) {
    set_menus(p);
  } else if (activated && name_of(activated->row)) {
    go(p, child(&p->path, name_of(activated->row)));
    show(p);
  }
}

static void folder_row(MimiNode list, MimiNode row, MimiRowKey key,
                       void* userData) {
  (void)list;
  (void)userData;
  const char* name = name_of(key);
  if (!name) return;
  MimiEdges padding = {UI_SP(XS), UI_SP(MD), UI_SP(XS), UI_SP(MD)};
  mimiText(mimiRow(row, .padding = padding), name);
}

/* The window's menus go with the page, and its lists with its state. */
static void gone(void* user, MimiNode node,
                 const MimiEventDataBaseHeader* event) {
  (void)node;
  (void)event;
  Page* p = user;
  ui_check(mimiSetMenuBar(p->instance, p->window, 0, NULL), "menu bar");
  free(p->back.items);
  free(p->forward.items);
  free(p->trashed.items);
}

void page_shortcuts(Showcase* app, MimiNode parent) {
  Page* p = ui_new(sizeof *p);
  MimiNode page = ui_page(parent, p, gone);
  p->instance = ui_instance(page);
  p->window = showcase_window(app);
  showcase_listen(app, window_event, p);
  MimiNode column = ui_column(page, MIMI_SPACING_MD);
  p->title = ui_heading(column, "");
  p->list = mimiList(column, ui_on(list_event, p), .pfnBuildRow = folder_row,
                     .height = UI_PT(160));
  mimiSetA11yLabel(p->list, "Folders");
  p->log = mimiText(column, "Nothing chosen yet.");
  mimiSetTestId(p->log, "log");
  show(p);
}
