/* Splits, as mitsuami's examples/split.rs: a Git client's window, the
   branches beside the history, and the history over a commit's details,
   each split by the platform's divider.
   - Drag a divider: the label under the branches follows it.
   - The branches are at least 160 wide and the history 200: the divider
     stops there.
   - "Reset" puts the sidebar back at 220, which isn't reported as a move.
   - "Hide Branches" hides the sidebar: its pane collapses with the
     divider. Shown again, it comes back at the width it had.
   - The branches are a sidebar pane: on Windows, under tabs in the title
     bar, it's on the layer WinUI puts navigation on. */

#include <stdio.h>

#include "pages.h"
#include "ui.h"

static uint32_t secondary(const char *text)
{
    uint32_t id = ui_text(text);
    ui_check(mitsuami_set_color(id, MITSUAMI_COLOR_PROP_TEXT_COLOR, 1, 0, 0, 0, 0), "colour");
    return id;
}

static uint32_t pane(float min_width, float min_height)
{
    uint32_t id = ui_column(SP_NONE);
    MitsuamiLength p = mitsuami_px(12);
    ui_check(mitsuami_set_padding(id, p, p, p, p), "padding");
    ui_check(mitsuami_set_min_size(id, min_width > 0 ? mitsuami_px(min_width) : mitsuami_auto(),
                                   min_height > 0 ? mitsuami_px(min_height) : mitsuami_auto()),
             "min size");
    return id;
}

static struct {
    bool branches_shown;
    uint32_t outer, branches, width, toggle;
} split;

static void show_width(double width)
{
    char text[32];
    snprintf(text, sizeof text, "%.0f wide", width);
    ui_set_text(split.width, MITSUAMI_TEXT_PROP_TEXT, text);
}

enum { MOVED, RESET, TOGGLE };

static void split_event(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)node;
    switch ((uintptr_t)user) {
    case MOVED:
        if (event->kind == MITSUAMI_EVENT_KIND_CHANGED)
            show_width(event->number);
        break;
    case RESET:
        if (event->kind != MITSUAMI_EVENT_KIND_CLICK)
            break;
        ui_set_number(split.outer, MITSUAMI_NUMBER_PROP_NUMBER, 220);
        show_width(220);
        break;
    case TOGGLE:
        if (event->kind != MITSUAMI_EVENT_KIND_CLICK)
            break;
        split.branches_shown = !split.branches_shown;
        ui_check(mitsuami_set_hidden(split.branches, !split.branches_shown), "hidden");
        ui_set_text(split.toggle, MITSUAMI_TEXT_PROP_LABEL, split.branches_shown ? "Hide Branches" : "Show Branches");
        break;
    }
}

uint32_t page_split(void)
{
    split.branches_shown = true;
    split.outer = ui_create(MITSUAMI_KIND_SPLIT);
    ui_set_number(split.outer, MITSUAMI_NUMBER_PROP_NUMBER, 220);
    ui_check(mitsuami_set_grow(split.outer, 1), "grow");
    ui_on(split.outer, split_event, (void *)MOVED);

    split.branches = pane(160, 0);
    ui_check(mitsuami_set_gap(split.branches, mitsuami_px(6)), "gap");
    ui_set_bool(split.branches, MITSUAMI_BOOL_PROP_SIDEBAR_PANE, true);
    uint32_t heading = ui_caption("LOCAL BRANCHES");
    ui_check(mitsuami_set_color(heading, MITSUAMI_COLOR_PROP_TEXT_COLOR, 1, 0, 0, 0, 0), "colour");
    split.width = secondary("");
    show_width(220);
    uint32_t reset_row = ui_row(SP_NONE);
    ui_add(reset_row, ui_button("Reset", split_event, (void *)RESET), 0);
    ui_add(split.branches, heading, ui_text("main"), ui_text("feature/split"), split.width, reset_row, 0);

    uint32_t inner = ui_create(MITSUAMI_KIND_SPLIT);
    ui_set_enum(inner, MITSUAMI_ENUM_PROP_ORIENTATION, 1);
    ui_set_number(inner, MITSUAMI_NUMBER_PROP_NUMBER, 260);
    ui_check(mitsuami_set_min_size(inner, mitsuami_px(200), mitsuami_auto()), "min size");
    uint32_t history = pane(0, 80);
    ui_check(mitsuami_set_gap(history, mitsuami_px(6)), "gap");
    split.toggle = ui_button("Hide Branches", split_event, (void *)TOGGLE);
    uint32_t toggle_row = ui_row(SP_NONE);
    ui_add(toggle_row, split.toggle, 0);
    ui_add(history, toggle_row, ui_text("Add splits"), ui_text("Colour buttons' and toggle buttons' icons"),
           ui_text("Send every node's first frame"), 0);
    uint32_t details = pane(0, 80);
    ui_add(details, secondary("Commit 54b9153"), 0);
    ui_add(inner, history, details, 0);
    ui_add(split.outer, split.branches, inner, 0);

    /* The split fills the page, at least as tall as the window has room
       for, as the Rust page's does. */
    uint32_t page = ui_column(SP_NONE);
    ui_check(mitsuami_set_min_size(page, mitsuami_auto(), mitsuami_px(560)), "min size");
    ui_add(page, split.outer, 0);
    return page;
}
