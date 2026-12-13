/* Measurements, as mitsuami's examples/measurements.rs. Resize the window
   and watch the layout adapt:
   - a media query: the window's content size. Below 640 wide, the sidebar
     moves above the content. The page stands for the Rust page's window:
     it's measured itself, as tall as the showcase's window and as wide as
     the room beside the sidebar;
   - a container query: the panel's size. Its cards go in as many columns
     as it has room for, whatever the window's width, so they change when
     the sidebar moves too. */

#include "pages.h"

#define CARDS 6

typedef struct {
  MimiBool32 wide;
  unsigned columns;
  MimiNode window_text, layout, sidebar, panel_text, cards[CARDS];
} State;

static void set_wide(State* s, MimiBool32 wide) {
  s->wide = wide;
  mimiSetDirection(s->layout, wide ? MIMI_LAYOUT_DIRECTION_ROW
                                   : MIMI_LAYOUT_DIRECTION_COLUMN);
  /* A column beside the content, or a row above it. */
  MimiLayoutInfo sidebar = {
      .type = MIMI_TYPE_LAYOUT_INFO,
      .mask = MIMI_LAYOUT_DIRECTION_BIT | MIMI_LAYOUT_WIDTH_BIT,
      .direction =
          wide ? MIMI_LAYOUT_DIRECTION_COLUMN : MIMI_LAYOUT_DIRECTION_ROW,
      .width = wide ? UI_PT(160) : (MimiLength){0}};
  mimiSetLayout(s->sidebar, &sidebar);
}

static void page_sized(State* s, MimiExtent2Df size) {
  MimiBool32 wide = size.width >= 640;
  if (wide != s->wide) set_wide(s, wide);
  mimiSetTextf(s->window_text, MIMI_TEXT_PROPERTY_TEXT,
               "Window %.0f \xC3\x97 %.0f: %s", size.width, size.height,
               wide ? "sidebar beside" : "sidebar above");
}

/* The page's events: its size, as the Rust page's window's. */
static void page_event(void* user, MimiNode node,
                       const MimiEventDataBaseHeader* event) {
  (void)node;
  const MimiEventDataNodeResized* resized = mimiEventAsNodeResized(event);
  /* Not laid out yet, or no longer. */
  if (resized && resized->size.width > 0) page_sized(user, resized->size);
}

static void panel_sized(void* user, MimiNode node,
                        const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  const MimiEventDataNodeResized* resized = mimiEventAsNodeResized(event);
  /* Not laid out yet, or no longer: it's 0 wide before its first layout,
     and once more as it goes, after it's destroyed. */
  if (!resized || resized->size.width <= 0) return;
  float width = resized->size.width;
  unsigned columns = width >= 480 ? 3 : width >= 300 ? 2 : 1;
  if (columns != s->columns) {
    s->columns = columns;
    MimiLayoutInfo layout = {.type = MIMI_TYPE_LAYOUT_INFO,
                             .mask = MIMI_LAYOUT_WIDTH_BIT,
                             .width = mimiLengthPercent(100.0f / columns)};
    for (size_t i = 0; i < CARDS; i++) mimiSetLayout(s->cards[i], &layout);
  }
  mimiSetTextf(s->panel_text, MIMI_TEXT_PROPERTY_TEXT, "%.0f wide: %u columns",
               width, columns);
}

void page_measurements(Showcase* app, MimiNode parent) {
  (void)app;
  static const char* const names[] = {"Inbox", "Drafts", "Sent", "Archive"};
  State* s = ui_new(sizeof *s);
  MimiNode page = ui_page(parent, s, page_event);
  /* As tall as the window, as the Rust page's window. */
  MimiLayoutInfo gap = {.type = MIMI_TYPE_LAYOUT_INFO,
                        .mask = MIMI_LAYOUT_GAP_BIT | MIMI_LAYOUT_GROW_BIT,
                        .gap = UI_SP(LG),
                        .grow = 1};
  mimiSetLayout(page, &gap);
  s->window_text = ui_caption(page, "");

  s->layout = mimiColumn(page, .gap = UI_SP(LG));
  s->sidebar =
      mimiColumn(s->layout, .gap = UI_SP(SM), .alignItems = MIMI_ALIGN_START);
  mimiSetShrink(s->sidebar, 0);
  for (size_t i = 0; i < UI_LEN(names); i++) mimiButton(s->sidebar, names[i]);

  /* No wider than the room left, whatever its cards' width. */
  MimiNode panel =
      mimiColumn(s->layout, ui_on(panel_sized, s), .gap = UI_SP(SM), .grow = 1,
                 .minWidth = UI_PT(0));
  ui_heading(panel, "Panel");
  s->panel_text = ui_caption(panel, "");
  MimiNode cards = mimiRow(panel, .wrap = MIMI_TRUE);
  for (size_t i = 0; i < CARDS; i++) {
    s->cards[i] =
        mimiColumn(cards, .gap = UI_SP(XS), .padding = mimiEdgesAll(UI_SP(SM)));
    mimiSetTextf(mimiText(s->cards[i], ""), MIMI_TEXT_PROPERTY_TEXT, "Card %u",
                 (unsigned)(i + 1));
    MimiNode progress = mimiProgress(s->cards[i]);
    mimiSetLabel(progress, "Progress");
    mimiSetProgress(progress, (double)(i + 1) / CARDS);
  }
  s->wide = MIMI_TRUE;
  set_wide(s, MIMI_TRUE);

  /* The page's size and the panel's, from when they're first laid out. */
  mimiSetReportsSize(page, MIMI_TRUE);
  mimiSetReportsSize(panel, MIMI_TRUE);
}
