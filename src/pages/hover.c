/* Hover, as mitsuami's examples/hover.rs. Move the pointer over things
   here: each says when the platform reports it over them.
   - A box that stays hovered while the pointer is on the button inside.
   - A list whose rows show their Start button while hovered; their
     context menu has Start too, for the keyboard.
   - A label that turns into a field when double-clicked, as a name is
     renamed in place (the button beside it keeps its own clicks).
   - A hint laid over a text area's first line, in the placeholder colour:
     it lets the pointer through, so a click on it reaches the text area.
     Turn "Clicks pass through" off and the hint takes the click instead. */

#include <stdio.h>

#include "pages.h"

static const char* const machine_names[] = {"Windows 98", "Windows XP",
                                            "Windows 2000"};

typedef struct Page Page;

/* A row of the list, while the list shows it. */
typedef struct {
  Page* page;
  size_t index;
  MimiNode start;
} Row;

struct Page {
  MimiNode box_text;
  Row rows[UI_LEN(machine_names)];
  MimiNode started;
  /* The name renamed in place. */
  char name[128];
  MimiNode name_row, name_shown;
  MimiBool32 editing;
  MimiNode hint_box;
};

static void box_hovered(void* user, MimiNode node,
                        const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  const MimiEventDataHoverChanged* hover = mimiEventAsHoverChanged(event);
  if (hover)
    mimiSetText(p->box_text, hover->hovered ? "Hovered" : "Not hovered");
}

static void a_box(Page* p, MimiNode page) {
  MimiNode section = ui_section(page, "A box and a button inside");
  MimiNode box = mimiRow(section, ui_on(box_hovered, p), .gap = UI_SP(MD),
                         .padding = mimiEdgesAll(UI_SP(MD)),
                         .alignItems = MIMI_ALIGN_CENTER);
  mimiSetReportsHover(box, MIMI_TRUE);
  p->box_text = mimiText(box, "Not hovered");
  mimiButton(box, "Inside");
}

static void row_event(void* user, MimiNode node,
                      const MimiEventDataBaseHeader* event) {
  (void)node;
  Row* row = user;
  const MimiEventDataHoverChanged* hover = mimiEventAsHoverChanged(event);
  if (hover) {
    /* The list may have let the row go. */
    if (ui_alive(row->start)) mimiSetHidden(row->start, !hover->hovered);
  } else if (mimiEventAsMenuItemChosen(event) || mimiEventAsClicked(event)) {
    mimiSetTextf(row->page->started, MIMI_TEXT_PROPERTY_TEXT, "Started %s",
                 machine_names[row->index]);
  }
}

/* Keys 1 to 3, a machine each. */
static void machine_row(MimiNode list, MimiNode row, MimiRowKey key,
                        void* userData) {
  (void)list;
  Page* p = ui_user(userData);
  if (key < 1 || key > UI_LEN(machine_names)) return;
  Row* r = &p->rows[key - 1];
  MimiEdges padding = {UI_PT(0), UI_SP(SM), UI_PT(0), UI_SP(SM)};
  MimiNode content =
      mimiRow(row, ui_on(row_event, r), .gap = UI_SP(MD), .padding = padding,
              .height = UI_PT(32), .alignItems = MIMI_ALIGN_CENTER);
  mimiSetReportsHover(content, MIMI_TRUE);
  MimiMenuItem menu[] = {MIMI_MENU_ITEM(1, "Start")};
  ui_check(
      mimiSetMenu(content, MIMI_MENU_TARGET_CONTEXT_MENU, UI_LEN(menu), menu),
      "context menu");
  mimiText(content, machine_names[r->index], .grow = 1);
  r->start =
      mimiButton(content, "Start", ui_on(row_event, r), .hidden = MIMI_TRUE);
}

static void machine_rows(Page* p, MimiNode page) {
  static const MimiRowKey keys[] = {1, 2, 3};
  MimiNode section = ui_section(page, "Rows");
  for (size_t i = 0; i < UI_LEN(p->rows); i++) {
    p->rows[i].page = p;
    p->rows[i].index = i;
  }
  MimiNode list = mimiList(section, ui_on(NULL, p), .pfnBuildRow = machine_row,
                           .width = UI_PT(320), .height = UI_PT(120));
  ui_check(mimiSetRows(list, UI_LEN(keys), keys), "rows");
  p->started = mimiText(section, "Nothing started");
}

static void name_event(void* user, MimiNode node,
                       const MimiEventDataBaseHeader* event);

/* The name as a label, or as a field while it's renamed: in the row's
   first place either way. */
static void show_name(Page* p) {
  if (p->name_shown) ui_check(mimiDestroyNode(p->name_shown), "destroy");
  if (p->editing) {
    p->name_shown =
        mimiTextInput(p->name_row, .userData = ui_on(name_event, p));
    mimiSetA11yLabel(p->name_shown, "Name");
    mimiSetValue(p->name_shown, p->name);
  } else {
    p->name_shown = mimiText(p->name_row, p->name);
  }
  ui_check(mimiInsertChild(p->name_row, p->name_shown, 0), "insert");
}

static void name_event(void* user, MimiNode node,
                       const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  const MimiEventDataTextChanged* changed = mimiEventAsTextChanged(event);
  if (changed) {
    snprintf(p->name, sizeof p->name, "%s", changed->text);
  } else if (mimiEventAsSubmitted(event)) {
    p->editing = MIMI_FALSE;
    show_name(p);
  }
}

static void row_double_clicked(void* user, MimiNode node,
                               const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  if (!mimiEventAsDoubleClicked(event) || p->editing) return;
  p->editing = MIMI_TRUE;
  show_name(p);
}

static void renaming(Page* p, MimiNode page) {
  snprintf(p->name, sizeof p->name, "Windows 98");
  MimiNode section = ui_section(page, "Double-click to rename");
  p->name_row = mimiRow(section, ui_on(row_double_clicked, p), .gap = UI_SP(MD),
                        .alignItems = MIMI_ALIGN_CENTER);
  mimiSetDoubleClickable(p->name_row, MIMI_TRUE);
  mimiButton(p->name_row, "Inside");
  show_name(p);
}

static void message_changed(void* user, MimiNode node,
                            const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  const MimiEventDataTextChanged* changed = mimiEventAsTextChanged(event);
  if (changed) mimiSetHidden(p->hint_box, changed->text[0] != '\0');
}

static void through_toggled(void* user, MimiNode node,
                            const MimiEventDataBaseHeader* event) {
  (void)node;
  Page* p = user;
  const MimiEventDataToggled* toggled = mimiEventAsToggled(event);
  if (toggled) mimiSetClickThrough(p->hint_box, toggled->checked);
}

/* A hint over a text area, as an app lays one where the platform's text
   area shows no placeholder: where its first line starts. */
static void hint(Page* p, MimiNode page) {
  MimiNode section = ui_section(page, "A hint over a text area");
  MimiNode holder =
      mimiColumn(section, .width = UI_PT(320), .height = UI_PT(100));
  MimiNode area =
      mimiTextArea(holder, .userData = ui_on(message_changed, p), .grow = 1);
  mimiSetA11yLabel(area, "Message");
  MimiInsets insets;
  ui_check(mimiGetTextAreaInsets(ui_instance(page), &insets), "insets");
  MimiEdges at = {.top = UI_PT(insets.top), .start = UI_PT(insets.start)};
  p->hint_box =
      mimiColumn(holder, .position = MIMI_POSITION_ABSOLUTE, .inset = at);
  mimiSetClickThrough(p->hint_box, MIMI_TRUE);
  MimiNode hint_text = mimiText(p->hint_box, "Write a message");
  mimiSetTextColor(hint_text,
                   mimiColorSemantic(MIMI_SEMANTIC_COLOR_PLACEHOLDER));
  MimiNode row = ui_row(section, MIMI_SPACING_MD);
  mimiText(row, "Clicks pass through");
  MimiNode through =
      mimiSwitch(row, "Clicks pass through", ui_on(through_toggled, p));
  mimiSetChecked(through, MIMI_TRUE);
}

void page_hover(Showcase* app, MimiNode parent) {
  (void)app;
  Page* p = ui_new(sizeof *p);
  MimiNode page = ui_page(parent, p, NULL);
  a_box(p, page);
  machine_rows(p, page);
  renaming(p, page);
  hint(p, page);
}
