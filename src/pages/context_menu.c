/* Context menus, as mitsuami's examples/context_menu.rs. Right-click (or
   the platform's other gestures) to show each menu.
   - A machine list whose rows each have a menu: a title that changes, an
     item disabled while the machine runs, a submenu of radio items, a check
     item, separators.
   - A list whose menus are built as they open, from the selection then: a
     selected row's menu deletes every selected machine, another row's only
     its own.
   - A box with a menu, over its text but not over the button in it, which
     has its own.
   - A text field with none of ours: the platform's Cut, Copy and Paste.
   A row's key is its machine's id, so a row stays as the machines change:
   its menu and captions are set again in place. */

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pages.h"

#define CHOSEN 3

typedef struct {
  unsigned id;
  /* The page's, from `text`; fixed in the selection's list. */
  char* name;
  /* Its row's nodes, while the row is built: the one its menu is on, and
     its captions. */
  MimiNode row, number, running;
} Machine;

/* What a box's or a button's menu item says it was. */
struct State;
typedef struct {
  struct State* state;
  const char* what;
} Said;

typedef struct State {
  /* The machines: `count` of them in room for `room`. */
  Machine* all;
  uint32_t count, room;
  unsigned running; /* 0: none */
  MimiBool32 newest, details;
  MimiNode list;
  /* The selection's. */
  Machine chosen[CHOSEN];
  uint32_t chosen_count;
  MimiNode chosen_list;
  char* title;
  /* What the menu last built deletes. */
  unsigned doomed[CHOSEN];
  uint32_t doomed_count;
  /* The box's. */
  Said box_item, button_item;
  MimiNode said;
} State;

enum { START_STOP = 1, DUPLICATE, BY_NAME, BY_NEWEST, DETAILS, DELETE };

/* Text made as printf makes it, the caller's to free. */
static char* text(const char* format, ...) {
  va_list args;
  va_start(args, format);
  int n = vsnprintf(NULL, 0, format, args);
  va_end(args);
  char* out = malloc((size_t)(n < 0 ? 0 : n) + 1);
  if (!out || n < 0) abort();
  va_start(args, format);
  vsnprintf(out, (size_t)n + 1, format, args);
  va_end(args);
  return out;
}

static void gone(void* user, MimiNode node,
                 const MimiEventDataBaseHeader* event) {
  (void)node;
  (void)event;
  State* s = user;
  for (uint32_t i = 0; i < s->count; i++) free(s->all[i].name);
  free(s->all);
  free(s->title);
}

static void add_machine(State* s, unsigned id, char* name) {
  if (s->count == s->room) {
    s->room = s->room ? s->room * 2 : 8;
    Machine* more = realloc(s->all, s->room * sizeof *more);
    if (!more) abort();
    s->all = more;
  }
  s->all[s->count++] = (Machine){.id = id, .name = name};
}

static Machine* find(State* s, unsigned id) {
  for (uint32_t i = 0; i < s->count; i++)
    if (s->all[i].id == id) return &s->all[i];
  return NULL;
}

static int by_newest(const void* a, const void* b) {
  unsigned x = ((const Machine*)a)->id, y = ((const Machine*)b)->id;
  return (x < y) - (x > y);
}

/* Same names in the order they were made, as Rust's stable sort leaves
   them: ids grow as machines are made. */
static int by_name(const void* a, const void* b) {
  int d = strcmp(((const Machine*)a)->name, ((const Machine*)b)->name);
  return d ? d : -by_newest(a, b);
}

/* A row's menu, as its machine is now. */
static void set_menu(State* s, const Machine* machine) {
  MimiBool32 running = s->running == machine->id;
  const MimiMenuItem menu[] = {
      MIMI_MENU_ITEM(START_STOP, running ? "Stop" : "Start"),
      MIMI_MENU_ITEM(DUPLICATE, "Duplicate"),
      MIMI_MENU_SEPARATOR,
      MIMI_MENU_SUBMENU("Sort By"),
      MIMI_MENU_ITEM(BY_NAME, "Name",
                     .check = s->newest ? MIMI_MENU_CHECK_RADIO_OFF
                                        : MIMI_MENU_CHECK_RADIO_ON),
      MIMI_MENU_ITEM(BY_NEWEST, "Newest",
                     .check = s->newest ? MIMI_MENU_CHECK_RADIO_ON
                                        : MIMI_MENU_CHECK_RADIO_OFF),
      MIMI_MENU_SUBMENU_END,
      MIMI_MENU_ITEM(DETAILS, "Show Details",
                     .check = s->details ? MIMI_MENU_CHECK_CHECKBOX_ON
                                         : MIMI_MENU_CHECK_CHECKBOX_OFF),
      MIMI_MENU_SEPARATOR,
      MIMI_MENU_ITEM(DELETE, "Delete", .disabled = running),
  };
  ui_check(mimiSetMenu(machine->row, MIMI_MENU_TARGET_CONTEXT_MENU,
                       UI_LEN(menu), menu),
           "menu");
}

static void set_shown(MimiNode node, MimiBool32 shown) {
  mimiSetHidden(node, !shown);
}

/* Sorted as the menus say; each row there now set as its machine is. */
static void show_machines(State* s) {
  qsort(s->all, s->count, sizeof(Machine), s->newest ? by_newest : by_name);
  MimiRowKey* keys = malloc((s->count ? s->count : 1) * sizeof *keys);
  if (!keys) abort();
  for (uint32_t i = 0; i < s->count; i++) keys[i] = s->all[i].id;
  ui_check(mimiSetRows(s->list, s->count, keys), "rows");
  free(keys);
  for (uint32_t i = 0; i < s->count; i++) {
    const Machine* machine = &s->all[i];
    if (!machine->row) continue;
    set_menu(s, machine);
    set_shown(machine->number, s->details);
    set_shown(machine->running, s->running == machine->id);
  }
}

static void duplicate(State* s, const Machine* machine) {
  unsigned next = 0;
  for (uint32_t i = 0; i < s->count; i++)
    next = s->all[i].id > next ? s->all[i].id : next;
  add_machine(s, next + 1, text("%s copy", machine->name));
}

static void machine_event(void* user, MimiNode node,
                          const MimiEventDataBaseHeader* event) {
  State* s = user;
  Machine* machine = NULL;
  for (uint32_t i = 0; i < s->count; i++)
    if (s->all[i].row == node) machine = &s->all[i];
  if (!machine) return;
  if (mimiEventAsNodeDestroyed(event)) {
    machine->row = machine->number = machine->running = MIMI_NULL_HANDLE;
    return;
  }
  const MimiEventDataMenuItemChosen* item = mimiEventAsMenuItemChosen(event);
  if (!item) return;
  switch (item->itemId) {
    case START_STOP:
      s->running = s->running == machine->id ? 0 : machine->id;
      break;
    case DUPLICATE:
      duplicate(s, machine);
      break;
    case BY_NAME:
    case BY_NEWEST:
      s->newest = item->itemId == BY_NEWEST;
      break;
    case DETAILS:
      s->details = !s->details;
      break;
    case DELETE:
      free(machine->name);
      *machine = s->all[--s->count];
      break;
  }
  show_machines(s);
}

static MimiNode caption_if(MimiNode parent, MimiBool32 shown,
                           const char* text) {
  MimiNode node = mimiText(parent, text, .hidden = !shown);
  mimiSetTextStyle(node, MIMI_TEXT_STYLE_CAPTION);
  return node;
}

/* A row of a list: its own container in the list's, with room around its
   text. */
static MimiNode row_in(MimiNode row, void* on) {
  MimiEdges padding = {UI_PT(0), UI_PT(8), UI_PT(0), UI_PT(8)};
  return mimiRow(row, on, .gap = UI_PT(8), .padding = padding,
                 .height = UI_PT(28), .alignItems = MIMI_ALIGN_CENTER);
}

static void machine_row(MimiNode list, MimiNode parent, MimiRowKey key,
                        void* userData) {
  (void)list;
  State* s = ui_user(userData);
  unsigned id = (unsigned)key;
  Machine* machine = find(s, id);
  if (!machine) return;
  MimiNode row = row_in(parent, ui_on(machine_event, s));
  machine->row = row;
  mimiText(row, machine->name, .grow = 1);
  char number[16];
  snprintf(number, sizeof number, "#%u", id);
  machine->number = caption_if(row, s->details, number);
  machine->running = caption_if(row, s->running == id, "Running");
  set_menu(s, machine);
}

static void machine_list(State* s, MimiNode page) {
  static const char* const names[] = {"Windows 98", "Windows 2000",
                                      "Windows XP"};
  for (unsigned i = 0; i < UI_LEN(names); i++)
    add_machine(s, i + 1, text("%s", names[i]));
  MimiNode section = ui_column(page, MIMI_SPACING_SM);
  ui_heading(section, "Machines");
  s->list = mimiList(section, .userData = ui_on(NULL, s),
                     .pfnBuildRow = machine_row, .height = UI_PT(160));
  /* Nothing is bound to its selection, so it has none, as in Rust. */
  mimiSetSelectionMode(s->list, MIMI_SELECTION_MODE_NONE);
  show_machines(s);
}

static void show_chosen(State* s) {
  MimiRowKey keys[CHOSEN];
  for (uint32_t i = 0; i < s->chosen_count; i++) keys[i] = s->chosen[i].id;
  mimiSetRows(s->chosen_list, s->chosen_count, keys);
}

static Machine* chosen_at(State* s, MimiNode row) {
  for (uint32_t i = 0; i < s->chosen_count; i++)
    if (s->chosen[i].row == row) return &s->chosen[i];
  return NULL;
}

static MimiBool32 is_chosen(State* s, unsigned id) {
  for (uint32_t i = 0; i < s->chosen_count; i++)
    if (s->chosen[i].id == id) return MIMI_TRUE;
  return MIMI_FALSE;
}

/* Built as the menu opens: the selection if the row is in it, else the
   row. */
static void build_menu(State* s, MimiNode row, const Machine* machine) {
  MimiBool32 in_selection = MIMI_FALSE;
  s->doomed_count = 0;
  uint32_t count = 0;
  MimiRowKey* selected = mimiGetRowSelectionAlloc(s->chosen_list, &count);
  if (!selected) abort();
  for (uint32_t i = 0; i < count && s->doomed_count < CHOSEN; i++) {
    unsigned id = (unsigned)selected[i];
    /* Only the machines still there. */
    if (!is_chosen(s, id)) continue;
    s->doomed[s->doomed_count++] = id;
    in_selection |= id == machine->id;
  }
  free(selected);
  if (!in_selection) {
    s->doomed[0] = machine->id;
    s->doomed_count = 1;
  }
  free(s->title);
  s->title = s->doomed_count == 1
                 ? text("Delete %s", machine->name)
                 : text("Delete %u Machines", (unsigned)s->doomed_count);
  const MimiMenuItem menu[] = {MIMI_MENU_ITEM(1, s->title)};
  mimiSetMenu(row, MIMI_MENU_TARGET_CONTEXT_MENU, UI_LEN(menu), menu);
}

static void delete_chosen(State* s) {
  uint32_t kept = 0;
  for (uint32_t i = 0; i < s->chosen_count; i++) {
    MimiBool32 doomed = MIMI_FALSE;
    for (uint32_t j = 0; j < s->doomed_count; j++)
      doomed |= s->doomed[j] == s->chosen[i].id;
    if (!doomed) s->chosen[kept++] = s->chosen[i];
  }
  s->chosen_count = kept;
  show_chosen(s);
}

static void chosen_row_event(void* user, MimiNode node,
                             const MimiEventDataBaseHeader* event) {
  State* s = user;
  MimiBool32 opening = mimiEventAsMenuOpening(event) != NULL;
  if (!opening && !mimiEventAsMenuItemChosen(event)) return;
  Machine* machine = chosen_at(s, node);
  if (!machine) return;
  if (opening)
    build_menu(s, node, machine);
  else
    delete_chosen(s);
}

static void chosen_row(MimiNode list, MimiNode parent, MimiRowKey key,
                       void* userData) {
  (void)list;
  State* s = ui_user(userData);
  for (uint32_t i = 0; i < s->chosen_count; i++) {
    if (s->chosen[i].id != key) continue;
    MimiNode row = row_in(parent, ui_on(chosen_row_event, s));
    s->chosen[i].row = row;
    mimiText(row, s->chosen[i].name);
    mimiSetBuildsContextMenu(row, MIMI_TRUE);
  }
}

static void selection(State* s, MimiNode page) {
  static const char* const names[] = {"Windows 98", "Windows XP", "Windows 7"};
  for (unsigned i = 0; i < CHOSEN; i++)
    s->chosen[i] = (Machine){.id = i + 1, .name = (char*)names[i]};
  s->chosen_count = CHOSEN;
  MimiNode section = ui_column(page, MIMI_SPACING_SM);
  ui_heading(section, "The selection");
  s->chosen_list = mimiList(section, ui_on(NULL, s), .pfnBuildRow = chosen_row,
                            .height = UI_PT(120));
  mimiSetSelectionMode(s->chosen_list, MIMI_SELECTION_MODE_MULTIPLE);
  show_chosen(s);
}

static void box_event(void* user, MimiNode node,
                      const MimiEventDataBaseHeader* event) {
  (void)node;
  const Said* said = user;
  if (mimiEventAsMenuItemChosen(event))
    mimiSetText(said->state->said, said->what);
}

static void boxes(State* s, MimiNode page) {
  s->box_item = (Said){s, "The box's item"};
  s->button_item = (Said){s, "The button's item"};
  MimiNode section = ui_column(page, MIMI_SPACING_SM);
  ui_heading(section, "A box and a button");
  MimiNode box = mimiRow(section, ui_on(box_event, &s->box_item),
                         .gap = UI_SP(MD), .padding = mimiEdgesAll(UI_SP(MD)),
                         .alignItems = MIMI_ALIGN_CENTER);
  const MimiMenuItem box_menu[] = {MIMI_MENU_ITEM(1, "The Box's Item")};
  mimiSetMenu(box, MIMI_MENU_TARGET_CONTEXT_MENU, UI_LEN(box_menu), box_menu);
  s->said = mimiText(box, "Nothing chosen yet", .grow = 1);
  MimiNode button =
      mimiButton(box, "Button", ui_on(box_event, &s->button_item));
  const MimiMenuItem button_menu[] = {MIMI_MENU_ITEM(1, "The Button's Item")};
  mimiSetMenu(button, MIMI_MENU_TARGET_CONTEXT_MENU, UI_LEN(button_menu),
              button_menu);
  MimiNode field = mimiTextInput(section);
  mimiSetPlaceholder(field, "The platform's own menu");
}

void page_context_menu(Showcase* app, MimiNode parent) {
  (void)app;
  State* s = ui_new(sizeof *s);
  MimiNode page = ui_page(parent, s, gone);
  machine_list(s, page);
  selection(s, page);
  boxes(s, page);
}
