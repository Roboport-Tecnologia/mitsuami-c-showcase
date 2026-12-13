/* Keys on lists and containers, as mitsuami's examples/keys.rs: a
   folder's files in a list. Focus the list and press the keys the
   platform's file manager uses:
   - Move to Trash, on the list: ⌘⌫ on macOS, Delete elsewhere;
   - Quick Look on Space, on macOS only;
   - Rename with F2 and Refresh with F5, off macOS, on the column around
     the list: the list doesn't use them, so they go up to it.
   The focused control's own keys stay its own. Nothing shows keys taken
   this way, so each command has a button too. */

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pages.h"

/* The files, by their row's key less one. */
static const char* const files[] = {"Notes.txt", "Photo.png", "Report.pdf",
                                    "Todo.md", "Budget.numbers"};

enum { TRASH, PREVIEW, RENAME, REFRESH };

typedef struct Page Page;

/* What a command's button runs. */
typedef struct {
  Page* page;
  int command;
} Command;

struct Page {
  MimiBool32 there[UI_LEN(files)];
  char filter[128];
  char log[512];
  MimiNode list, log_text, buttons[3];
  Command commands[4];
};

static MimiBool32 matches(const Page* p, const char* name) {
  size_t n = strlen(p->filter), h = strlen(name);
  for (size_t at = 0; at + n <= h; at++) {
    size_t i = 0;
    while (i < n && tolower((unsigned char)name[at + i]) ==
                        tolower((unsigned char)p->filter[i]))
      i++;
    if (i == n) return MIMI_TRUE;
  }
  return MIMI_FALSE;
}

static MimiBool32 shown(const Page* p, size_t i) {
  return p->there[i] && matches(p, files[i]);
}

/* Which files the list has selected, by index, into `out`. */
static void selection(const Page* p, MimiBool32 out[UI_LEN(files)]) {
  uint32_t count = 0;
  MimiRowKey* rows = mimiGetRowSelectionAlloc(p->list, &count);
  if (!rows) abort();
  memset(out, 0, UI_LEN(files) * sizeof *out);
  for (uint32_t i = 0; i < count; i++)
    if (rows[i] >= 1 && rows[i] <= UI_LEN(files)) out[rows[i] - 1] = MIMI_TRUE;
  free(rows);
}

/* The selected names the list shows, joined, into `out`; how many. */
static size_t selected(const Page* p, char* out, size_t size) {
  MimiBool32 chosen[UI_LEN(files)];
  selection(p, chosen);
  size_t n = 0;
  out[0] = '\0';
  for (size_t i = 0; i < UI_LEN(files); i++) {
    if (!chosen[i] || !shown(p, i)) continue;
    if (n++) strncat(out, ", ", size - strlen(out) - 1);
    strncat(out, files[i], size - strlen(out) - 1);
  }
  return n;
}

static void show_rows(Page* p) {
  MimiRowKey keys[UI_LEN(files)];
  uint32_t n = 0;
  for (size_t i = 0; i < UI_LEN(files); i++)
    if (shown(p, i)) keys[n++] = i + 1;
  ui_check(mimiSetRows(p->list, n, keys), "rows");
}

static void show(Page* p) {
  char names[256];
  MimiBool32 some = selected(p, names, sizeof names) > 0;
  for (size_t i = 0; i < UI_LEN(p->buttons); i++)
    mimiSetEnabled(p->buttons[i], some);
  mimiSetText(p->log_text, p->log);
}

static void command(Page* p, int which) {
  char names[256];
  size_t n = selected(p, names, sizeof names);
  if (which == TRASH && n) {
    MimiBool32 chosen[UI_LEN(files)];
    selection(p, chosen);
    for (size_t i = 0; i < UI_LEN(files); i++)
      if (chosen[i] && shown(p, i)) p->there[i] = MIMI_FALSE;
    ui_check(mimiSetRowSelection(p->list, 0, NULL), "selection");
    show_rows(p);
    snprintf(p->log, sizeof p->log, "Moved %s to the Trash.", names);
  } else if (which == PREVIEW) {
    snprintf(p->log, sizeof p->log, "Quick Look: %s.", names);
  } else if (which == RENAME) {
    snprintf(p->log, sizeof p->log, "Rename %s.", names);
  } else if (which == REFRESH) {
    for (size_t i = 0; i < UI_LEN(files); i++) p->there[i] = MIMI_TRUE;
    show_rows(p);
    snprintf(p->log, sizeof p->log, "Refreshed.");
  }
  show(p);
}

/* Finder's keys, and those Nautilus, Dolphin and File Explorer agree on:
   Finder renames with Return and has no Refresh. The keys a node takes
   report their place here. */
#if defined(__APPLE__)
static const int list_commands[] = {TRASH, PREVIEW};
static const MimiShortcut list_keys[] = {
    {MIMI_KEY_BACKSPACE, 0, MIMI_SHORTCUT_MODIFIER_PRIMARY_BIT},
    {MIMI_KEY_CHARACTER, ' ', 0}};
#else
static const int list_commands[] = {TRASH};
static const MimiShortcut list_keys[] = {{MIMI_KEY_DELETE, 0, 0}};
static const int column_commands[] = {RENAME, REFRESH};
static const MimiShortcut column_keys[] = {{MIMI_KEY_FUNCTION, 2, 0},
                                           {MIMI_KEY_FUNCTION, 5, 0}};

static void column_event(void* user, MimiNode node,
                         const MimiEventDataBaseHeader* event) {
  (void)node;
  const MimiEventDataKeyPressed* key = mimiEventAsKeyPressed(event);
  if (key && key->index < UI_LEN(column_commands))
    command(user, column_commands[key->index]);
}
#endif

static void list_event(void* user, MimiNode node,
                       const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  const MimiEventDataKeyPressed* key = mimiEventAsKeyPressed(event);
  const MimiEventDataRowSelectionChanged* changed =
      mimiEventAsRowSelectionChanged(event);
  if (key && key->index < UI_LEN(list_commands)) {
    command(p, list_commands[key->index]);
  } else if (changed) {
    show(p);
  }
}

static void button_clicked(void* user, MimiNode node,
                           const MimiEventDataBaseHeader* event) {
  (void)node;
  const Command* c = user;
  if (mimiEventAsClicked(event)) command(c->page, c->command);
}

static void filter_changed(void* user, MimiNode node,
                           const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  const MimiEventDataTextChanged* changed = mimiEventAsTextChanged(event);
  if (!changed) return;
  snprintf(p->filter, sizeof p->filter, "%s", changed->text);
  show_rows(p);
  show(p);
}

static void file_row(MimiNode list, MimiNode row, MimiRowKey key,
                     void* userData) {
  (void)list;
  (void)userData;
  if (key < 1 || key > UI_LEN(files)) return;
  MimiEdges padding = {UI_SP(XS), UI_SP(MD), UI_SP(XS), UI_SP(MD)};
  MimiNode content = mimiRow(row, .padding = padding);
  mimiText(content, files[key - 1]);
}

void page_keys(Showcase* app, MimiNode parent) {
  (void)app;
  static const char* const titles[] = {"Move to Trash", "Quick Look", "Rename",
                                       "Refresh"};
  Page* p = ui_new(sizeof *p);
  MimiNode page = ui_page(parent, p, NULL);
  for (size_t i = 0; i < UI_LEN(files); i++) p->there[i] = MIMI_TRUE;
  snprintf(p->log, sizeof p->log, "Focus the list and press a key.");

#if defined(__APPLE__)
  MimiNode column = ui_column(page, MIMI_SPACING_MD);
#else
  MimiNode column = mimiColumn(page, ui_on(column_event, p), .gap = UI_SP(MD));
  ui_check(mimiSetKeys(column, UI_LEN(column_keys), column_keys), "keys");
#endif
  MimiNode filter =
      mimiSearchInput(column, .userData = ui_on(filter_changed, p));
  mimiSetA11yLabel(filter, "Filter");
  mimiSetPlaceholder(filter, "Filter");

  p->list = mimiList(column, ui_on(list_event, p), .pfnBuildRow = file_row,
                     .height = UI_PT(180));
  mimiSetSelectionMode(p->list, MIMI_SELECTION_MODE_MULTIPLE);
  mimiSetA11yLabel(p->list, "Files");
  ui_check(mimiSetKeys(p->list, UI_LEN(list_keys), list_keys), "keys");

  MimiNode buttons = ui_row(column, MIMI_SPACING_SM);
  for (size_t i = 0; i < UI_LEN(titles); i++) {
    p->commands[i] = (Command){p, (int)i};
    MimiNode button =
        mimiButton(buttons, titles[i], ui_on(button_clicked, &p->commands[i]));
    if (i < UI_LEN(p->buttons)) p->buttons[i] = button;
  }
  p->log_text = mimiText(column, "");
  mimiSetTestId(p->log_text, "log");
  show_rows(p);
  show(p);
}
