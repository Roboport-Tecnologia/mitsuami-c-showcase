/* Splits, as mitsuami's examples/split.rs: a Git client's window, the
   branches beside the history, and the history over a commit's details,
   each split by the platform's divider.
   - Drag a divider: the label under the branches follows it.
   - The branches are at least 160 wide and the history 200: the divider
     stops there.
   - "Reset" puts the sidebar back at 220, which isn't reported as a move.
   - "Hide Branches" hides the sidebar: its pane collapses with the
     divider, and the history fills the window. Shown again, it comes
     back at the width it had.
   - The branches are a sidebar pane: on Windows, under tabs in the title
     bar, it's on the layer WinUI puts navigation on.
   - The history pane is a scroll view: dragged smaller than its content,
     it scrolls. A pane is cut at its divider on every platform; what
     doesn't fit scrolls only if the app puts it in a scroll view (or a
     list). */

#include "pages.h"

typedef struct {
  MimiBool32 branches_shown;
  MimiNode outer, branches, width, toggle;
} State;

static MimiNode secondary(MimiNode parent, const char* text) {
  MimiNode node = mimiText(parent, text);
  mimiSetTextColor(node,
                   mimiColorSemantic(MIMI_SEMANTIC_COLOR_SECONDARY_LABEL));
  return node;
}

static MimiNode pane(MimiNode split, float min_width, float min_height,
                     float gap) {
  return mimiColumn(
      split, .gap = UI_PT(gap), .padding = mimiEdgesAll(UI_PT(12)),
      .minWidth = min_width > 0 ? UI_PT(min_width) : (MimiLength){0},
      .minHeight = min_height > 0 ? UI_PT(min_height) : (MimiLength){0});
}

static void show_width(State* s, double width) {
  mimiSetTextf(s->width, MIMI_TEXT_PROPERTY_TEXT, "%.0f wide", width);
}

static void moved(void* user, MimiNode node,
                  const MimiEventDataBaseHeader* event) {
  (void)node;
  const MimiEventDataNumberChanged* changed = mimiEventAsNumberChanged(event);
  if (changed) show_width(user, changed->value);
}

static void reset(void* user, MimiNode node,
                  const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  if (!mimiEventAsClicked(event)) return;
  mimiSetValueNumber(s->outer, 220);
  show_width(s, 220);
}

static void toggled(void* user, MimiNode node,
                    const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  if (!mimiEventAsClicked(event)) return;
  s->branches_shown = !s->branches_shown;
  mimiSetHidden(s->branches, !s->branches_shown);
  mimiSetLabel(s->toggle,
               s->branches_shown ? "Hide Branches" : "Show Branches");
}

void page_split(Showcase* app, MimiNode parent) {
  (void)app;
  State* s = ui_new(sizeof *s);
  s->branches_shown = MIMI_TRUE;
  /* The split fills the page, at least as tall as the window has room
     for, as the Rust page's does. */
  MimiNode page = ui_page(parent, s, NULL);
  MimiLayoutInfo layout = {.type = MIMI_TYPE_LAYOUT_INFO,
                           .mask = MIMI_LAYOUT_GAP_BIT |
                                   MIMI_LAYOUT_PADDING_BIT |
                                   MIMI_LAYOUT_GROW_BIT,
                           .gap = UI_PT(0),
                           .padding = mimiEdgesAll(UI_PT(0)),
                           .grow = 1};
  mimiSetLayout(page, &layout);

  s->outer = mimiSplit(page, ui_on(moved, s), .grow = 1);
  mimiSetValueNumber(s->outer, 220);

  s->branches = pane(s->outer, 160, 0, 6);
  mimiSetSidebarPane(s->branches, MIMI_TRUE);
  MimiNode heading = ui_caption(s->branches, "LOCAL BRANCHES");
  mimiSetTextColor(heading,
                   mimiColorSemantic(MIMI_SEMANTIC_COLOR_SECONDARY_LABEL));
  mimiText(s->branches, "main");
  mimiText(s->branches, "feature/split");
  s->width = secondary(s->branches, "");
  show_width(s, 220);
  mimiButton(s->branches, "Reset", ui_on(reset, s));

  MimiNode inner = mimiSplit(s->outer, .minWidth = UI_PT(200));
  mimiSetOrientation(inner, MIMI_ORIENTATION_VERTICAL);
  mimiSetValueNumber(inner, 260);
  MimiNode history;
  mimiScrollView(inner, .content = &history, .minHeight = UI_PT(80));
  mimiSetGap(history, UI_PT(6));
  mimiSetPadding(history, mimiEdgesAll(UI_PT(12)));
  s->toggle = mimiButton(ui_row(history, MIMI_SPACING_NONE), "Hide Branches",
                         ui_on(toggled, s));
  mimiText(history, "Add splits");
  mimiText(history, "Colour buttons' and toggle buttons' icons");
  mimiText(history, "Send every node's first frame");
  MimiNode details = pane(inner, 0, 80, 0);
  secondary(details, "Commit 54b9153");
}
