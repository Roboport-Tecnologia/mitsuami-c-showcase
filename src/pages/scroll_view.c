/* Scroll view, as mitsuami's examples/scroll_view.rs:
   - scroll views along each axis: a vertical list of rows, a horizontal
     strip, and a grid that scrolls both ways;
   - a playground: hide the scroll bars (it still scrolls), and watch the
     offset as it scrolls.
   - a raw platform setting: classic scroll bars on GTK. */

#include <stdio.h>

#include "pages.h"
#include "ui.h"

static uint32_t scroll_view(uint32_t axes, uint32_t content, float width, float height)
{
    uint32_t body;
    uint32_t id = ui_node(mitsuami_create_scroll_view(axes, &body), "scroll view");
    ui_add(body, content, 0);
    ui_check(mitsuami_set_size(id, width > 0 ? mitsuami_px(width) : mitsuami_auto(), mitsuami_px(height)), "size");
    return id;
}

static uint32_t rows(unsigned count)
{
    uint32_t column = ui_column(SP_XS);
    char text[16];
    for (unsigned i = 1; i <= count; i++) {
        snprintf(text, sizeof text, "Row %u", i);
        ui_add(column, ui_text(text), 0);
    }
    return column;
}

/* A tile for the horizontal and two-way scroll views. */
static uint32_t tile(const char *label)
{
    uint32_t id = ui_column(SP_NONE);
    ui_check(mitsuami_set_size(id, mitsuami_px(72), mitsuami_px(48)), "size");
    ui_check(mitsuami_set_justify(id, 3), "justify");
    ui_check(mitsuami_set_align_items(id, 3), "align");
    ui_add(id, ui_text(label), 0);
    return id;
}

static uint32_t gallery(void)
{
    char text[16];
    uint32_t section = ui_section("Axes");
    uint32_t strip = ui_row(SP_SM);
    for (unsigned i = 1; i <= 12; i++) {
        snprintf(text, sizeof text, "%u", i);
        ui_add(strip, tile(text), 0);
    }
    uint32_t grid = ui_create(MITSUAMI_KIND_CONTAINER);
    MitsuamiTrack columns[8];
    for (size_t i = 0; i < 8; i++)
        columns[i] = mitsuami_track(mitsuami_px(72));
    ui_check(mitsuami_set_grid_columns(grid, columns, 8), "grid");
    ui_check(mitsuami_set_gap(grid, mitsuami_spacing(SP_SM)), "gap");
    for (unsigned i = 0; i < 48; i++) {
        snprintf(text, sizeof text, "%u,%u", i / 8 + 1, i % 8 + 1);
        ui_add(grid, tile(text), 0);
    }

    uint32_t left = ui_column(SP_SM);
    ui_add(left, ui_caption("Vertical"), scroll_view(0, rows(20), 160, 120), 0);
    /* Without a least width of 0, the column is as wide as the widest
       content in it (as in CSS), and the scroll views in it with it: they'd
       have nothing to scroll. */
    uint32_t right = ui_column(SP_SM);
    ui_check(mitsuami_set_grow(right, 1), "grow");
    ui_check(mitsuami_set_min_size(right, mitsuami_px(0), mitsuami_auto()), "min size");
    ui_add(right, ui_caption("Horizontal"), scroll_view(1, strip, 0, 56), ui_caption("Both"),
           scroll_view(2, grid, 0, 120), 0);
    uint32_t row = ui_row(SP_LG);
    ui_check(mitsuami_set_align_items(row, 1), "align");
    ui_add(row, left, right, 0);
    ui_add(section, row, 0);
    return section;
}

static struct {
    uint32_t view, offset;
} play;

static void play_event(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)node;
    if ((uintptr_t)user == 0 && event->kind == MITSUAMI_EVENT_KIND_CHANGED) {
        ui_set_bool(play.view, MITSUAMI_BOOL_PROP_SCROLL_BARS, event->flag);
    } else if ((uintptr_t)user == 1 && event->kind == MITSUAMI_EVENT_KIND_SCROLLED) {
        char text[32];
        snprintf(text, sizeof text, "Scrolled to %.0f", event->y);
        ui_set_text(play.offset, MITSUAMI_TEXT_PROP_TEXT, text);
    }
}

/* One scroll view, its scroll bars to turn off, and its offset. */
static uint32_t playground(void)
{
    uint32_t section = ui_section("Try it");
    uint32_t bars = ui_labelled(MITSUAMI_KIND_SWITCH, "Scroll bars");
    ui_set_bool(bars, MITSUAMI_BOOL_PROP_CHECKED, true);
    ui_on(bars, play_event, (void *)0);
    play.offset = ui_caption("Scrolled to 0");
    uint32_t row = ui_row(SP_MD);
    ui_add(row, ui_text("Scroll bars"), bars, play.offset, 0);
    play.view = scroll_view(0, rows(40), 0, 120);
    ui_on(play.view, play_event, (void *)1);
    ui_add(section, row, play.view, 0);
    return section;
}

static uint32_t platform_option(void)
{
    uint32_t section = ui_section("A platform option");
    uint32_t row = ui_row(SP_LG);
    uint32_t tweaked = scroll_view(0, rows(20), 160, 120);
    bool gtk = ui_gtk_set_int(tweaked, "gtk_scrolled_window_set_overlay_scrolling", 0);
    ui_add(row, scroll_view(0, rows(20), 160, 120), tweaked, 0);
    ui_add(section, row, 0);
    ui_add(section, ui_caption(gtk ? "GTK: overlay-scrolling off gives classic scroll bars, beside the content and always shown." : "This port sets it on GTK only."), 0);
    return section;
}

uint32_t page_scroll_view(void)
{
    uint32_t page = ui_page();
    ui_add(page, gallery(), playground(), platform_option(), 0);
    return page;
}
