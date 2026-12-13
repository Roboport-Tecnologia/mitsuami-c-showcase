/* Popovers, as mitsuami's examples/popover.rs:
   - Contains in: a button whose popover lists branches, under it. A click
     outside or Escape dismisses it, and the status says so.
   - A form in one: Rename… opens a field with the branch's name, and its
     button renames it. Dismissing the popover drops what was typed.
   - Close and Reopen, in the Rename popover: closes it, then opens it
     again a tenth of a second later, while it may still be animating out.
     It should close and come back. */

#include <stdio.h>

#include "pages.h"

typedef struct {
  MimiBool32 branches, rename;
  char name[256], draft[256];
  MimiNode page, branches_popover, rename_popover, field, status;
  UiTimer timer;
} State;

static void show_status(State* s) {
  if (s->branches)
    mimiSetText(s->status, "Branches open: click outside or press Escape.");
  else if (s->rename)
    mimiSetText(s->status, "Rename open: Escape cancels.");
  else
    mimiSetTextf(s->status, MIMI_TEXT_PROPERTY_TEXT, "The branch is %s.",
                 s->name);
  mimiSetPopoverShown(s->branches_popover, s->branches);
  mimiSetPopoverShown(s->rename_popover, s->rename);
}

static void reopen(void* user, MimiNode node,
                   const MimiEventDataBaseHeader* event) {
  (void)node;
  (void)event;
  State* s = user;
  /* A one-shot timer is let go as it fires. */
  s->timer.timer = MIMI_NULL_HANDLE;
  s->rename = MIMI_TRUE;
  show_status(s);
}

/* The user dismissed a popover. */
static void branches_shown(void* user, MimiNode node,
                           const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  const MimiEventDataPopoverShownChanged* changed =
      mimiEventAsPopoverShownChanged(event);
  if (!changed) return;
  s->branches = changed->shown;
  show_status(s);
}

static void rename_shown(void* user, MimiNode node,
                         const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  const MimiEventDataPopoverShownChanged* changed =
      mimiEventAsPopoverShownChanged(event);
  if (!changed) return;
  s->rename = changed->shown;
  show_status(s);
}

static void typed(void* user, MimiNode node,
                  const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  const MimiEventDataTextChanged* changed = mimiEventAsTextChanged(event);
  if (changed) snprintf(s->draft, sizeof s->draft, "%s", changed->text);
}

static void open_branches(void* user, MimiNode node,
                          const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  if (!mimiEventAsClicked(event)) return;
  s->branches = MIMI_TRUE;
  show_status(s);
}

static void open_rename(void* user, MimiNode node,
                        const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  if (!mimiEventAsClicked(event)) return;
  /* Each opening starts from the name. */
  snprintf(s->draft, sizeof s->draft, "%s", s->name);
  mimiSetValue(s->field, s->draft);
  s->rename = MIMI_TRUE;
  show_status(s);
}

static void renamed(void* user, MimiNode node,
                    const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  if (!mimiEventAsClicked(event)) return;
  snprintf(s->name, sizeof s->name, "%s", s->draft);
  s->rename = MIMI_FALSE;
  show_status(s);
}

static void close_and_reopen(void* user, MimiNode node,
                             const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  if (!mimiEventAsClicked(event)) return;
  s->rename = MIMI_FALSE;
  ui_timer_stop(&s->timer);
  s->timer = ui_timer(s->page, 100, false, reopen, s);
  show_status(s);
}

/* A button and the popover it shows, in a row: the popover's parent is
   what it points at. */
static MimiNode with_popover(MimiNode page, const char* label, void* opens,
                             void* shown) {
  MimiNode row = ui_row(page, MIMI_SPACING_NONE);
  mimiButton(row, label, opens);
  return mimiPopover(row, shown, .gap = UI_SP(SM));
}

void page_popover(Showcase* app, MimiNode parent) {
  (void)app;
  State* s = ui_new(sizeof *s);
  snprintf(s->name, sizeof s->name, "feature/popover");
  s->page = ui_page(parent, s, NULL);
  MimiLayoutInfo layout = {
      .type = MIMI_TYPE_LAYOUT_INFO,
      .mask = MIMI_LAYOUT_GAP_BIT | MIMI_LAYOUT_ALIGN_ITEMS_BIT,
      .gap = UI_SP(LG),
      .alignItems = MIMI_ALIGN_START};
  mimiSetLayout(s->page, &layout);

  s->branches_popover =
      with_popover(s->page, "Contains in", ui_on(open_branches, s),
                   ui_on(branches_shown, s));
  ui_heading(s->branches_popover, "Branches");
  mimiText(s->branches_popover, "main");
  mimiText(s->branches_popover, "develop");
  mimiText(s->branches_popover, "release/2026.22");

  s->rename_popover =
      with_popover(s->page, "Rename\xE2\x80\xA6", ui_on(open_rename, s),
                   ui_on(rename_shown, s));
  s->field = mimiTextInput(s->rename_popover, .userData = ui_on(typed, s),
                           .width = UI_PT(240));
  mimiSetA11yLabel(s->field, "Name");
  mimiButton(s->rename_popover, "Rename", ui_on(renamed, s));
  mimiButton(s->rename_popover, "Close and Reopen", ui_on(close_and_reopen, s));

  s->status = mimiText(s->page, "");
  mimiSetTestId(s->status, "status");
  show_status(s);
}
