/* Grid, as mitsuami's examples/grid.rs:
   - a form: labels in a column as wide as the widest, fields taking the
     rest, each pair on its own row;
   - cells placed by line and span: a heading across the whole grid, a
     tile two rows tall, a tile placed from the end;
   - a playground: widen a tile across one to three columns, and the
     others flow around it.

   A grid is the core's layout, not a native control: it looks and lays
   out the same on every platform, and has no platform option. */

#include "pages.h"

typedef struct {
  MimiNode widened;
} State;

static MimiTrack track(MimiLength length) {
  MimiTrack t;
  t.min = length;
  t.max = length;
  return t;
}

static const MimiLength max_content = {MIMI_LENGTH_UNIT_MAX_CONTENT, 0};

/* Labels and fields: the first column as wide as its widest label, the
   second the rest. */
static void form(MimiNode page) {
  MimiNode section = ui_section(page, "A form");
  const MimiTrack columns[] = {track(max_content), track(mimiLengthFr(1))};
  MimiNode grid = mimiContainer(section, .gridColumnCount = UI_LEN(columns),
                                .gridColumns = columns, .gap = UI_SP(SM));
  mimiText(grid, "Name", .alignSelf = MIMI_ALIGN_CENTER);
  mimiSetA11yLabel(mimiTextInput(grid), "Name");
  mimiText(grid, "Email address", .alignSelf = MIMI_ALIGN_CENTER);
  mimiSetA11yLabel(mimiTextInput(grid), "Email address");
  mimiText(grid, "Role", .alignSelf = MIMI_ALIGN_CENTER);
  static const char* const roles[] = {"Reader", "Editor", "Owner"};
  MimiNode role = mimiSelect(grid);
  mimiSetLabel(role, "Role");
  mimiSetOptions(role, UI_LEN(roles), roles);
}

/* A tile, the platform's own card, named for where it goes. */
static MimiNode tile(MimiNode grid, const char* text, MimiGridPlacement row,
                     MimiGridPlacement column) {
  MimiNode group = mimiGroup(grid, .gridRow = row, .gridColumn = column);
  mimiText(group, text);
  return group;
}

/* Cells placed by line and span: lines count from 1, and from the end
   when negative; a span is how many tracks a cell takes. */
static void placed(MimiNode page) {
  static const MimiGridPlacement flow = {0, 0};
  MimiNode section = ui_section(page, "Placed by line and span");
  const MimiTrack fr = track(mimiLengthFr(1));
  const MimiTrack columns[] = {fr, fr, fr};
  const MimiTrack rows[] = {track(max_content), track(UI_PT(60)),
                            track(UI_PT(60))};
  MimiNode grid = mimiContainer(
      section, .gridColumnCount = UI_LEN(columns), .gridColumns = columns,
      .gridRowCount = UI_LEN(rows), .gridRows = rows, .gap = UI_SP(SM));
  tile(grid, "Across all three columns", flow, (MimiGridPlacement){0, 3});
  tile(grid, "Two rows tall", (MimiGridPlacement){0, 2}, flow);
  tile(grid, "Next in the flow", flow, flow);
  tile(grid, "In the last column", flow, (MimiGridPlacement){-2, 0});
  tile(grid, "Under it, in the flow", flow, flow);
}

static void span_changed(void* user, MimiNode node,
                         const MimiEventDataBaseHeader* event) {
  (void)node;
  State* s = user;
  const MimiEventDataNumberChanged* changed = mimiEventAsNumberChanged(event);
  if (changed)
    mimiSetGridColumn(s->widened,
                      (MimiGridPlacement){0, (uint32_t)changed->value});
}

/* A tile widened across one to three columns, the others flowing
   around. */
static void playground(State* s, MimiNode page) {
  static const MimiGridPlacement flow = {0, 0};
  MimiNode section = ui_section(page, "Try it");
  MimiNode slider = mimiSlider(section, ui_on(span_changed, s));
  mimiSetLabel(slider, "Columns the first tile takes");
  mimiSetNumberRange(slider, 1, 3, 1);
  mimiSetValueNumber(slider, 1);
  const MimiTrack fr = track(mimiLengthFr(1));
  const MimiTrack columns[] = {fr, fr, fr};
  MimiNode grid = mimiContainer(section, .gridColumnCount = UI_LEN(columns),
                                .gridColumns = columns, .gap = UI_SP(SM));
  s->widened = tile(grid, "Widened", flow, (MimiGridPlacement){0, 1});
  tile(grid, "Two", flow, flow);
  tile(grid, "Three", flow, flow);
  tile(grid, "Four", flow, flow);
  tile(grid, "Five", flow, flow);
}

void page_grid(Showcase* app, MimiNode parent) {
  (void)app;
  State* s = ui_new(sizeof *s);
  MimiNode page = ui_page(parent, s, NULL);
  form(page);
  placed(page);
  playground(s, page);
}
