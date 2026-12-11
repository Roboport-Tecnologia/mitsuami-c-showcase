/* Measurements, as mitsuami's examples/measurements.rs. Resize the window
   and watch the layout adapt:
   - a media query: the window's content size. Below 640 wide, the sidebar
     moves above the content;
   - a container query: the panel's size. Its cards go in as many columns
     as it has room for, whatever the window's width, so they change when
     the sidebar moves too. */

#include <stdio.h>

#include "pages.h"
#include "ui.h"

static struct {
    bool wide;
    unsigned columns;
    uint64_t observers[2];
    uint32_t window_text, layout, sidebar, panel_text, cards[6];
} measure;

static void set_wide(bool wide)
{
    measure.wide = wide;
    ui_check(mitsuami_set_direction(measure.layout, wide), "direction");
    /* A column beside the content, or a row above it. */
    ui_check(mitsuami_set_direction(measure.sidebar, !wide), "direction");
    ui_check(mitsuami_set_size(measure.sidebar, wide ? mitsuami_px(160) : mitsuami_auto(), mitsuami_auto()), "size");
}

static void window_sized(void *user, uint32_t node, float width, float height)
{
    (void)user;
    (void)node;
    bool wide = width >= 640;
    if (wide != measure.wide)
        set_wide(wide);
    char text[96];
    snprintf(text, sizeof text, "Window %.0f \xC3\x97 %.0f: %s", width, height,
             wide ? "sidebar beside" : "sidebar above");
    ui_set_text(measure.window_text, MITSUAMI_TEXT_PROP_TEXT, text);
}

static void panel_sized(void *user, uint32_t node, float width, float height)
{
    (void)user;
    (void)node;
    (void)height;
    unsigned columns = width >= 480 ? 3 : width >= 300 ? 2 : 1;
    if (columns != measure.columns) {
        measure.columns = columns;
        for (size_t i = 0; i < 6; i++)
            ui_check(mitsuami_set_size(measure.cards[i], mitsuami_percent(100.0f / columns), mitsuami_auto()), "size");
    }
    char text[64];
    snprintf(text, sizeof text, "%.0f wide: %u columns", width, columns);
    ui_set_text(measure.panel_text, MITSUAMI_TEXT_PROP_TEXT, text);
}

static void stop(void)
{
    for (size_t i = 0; i < 2; i++)
        if (measure.observers[i])
            mitsuami_unobserve_size(measure.observers[i]);
    measure.observers[0] = measure.observers[1] = 0;
}

uint32_t page_measurements(void)
{
    static const char *const names[] = {"Inbox", "Drafts", "Sent", "Archive"};
    stop();
    measure.wide = true;
    measure.columns = 0;
    showcase_on_leave(stop);

    uint32_t page = ui_column(SP_LG);
    ui_padding(page, SP_XL);
    measure.window_text = ui_caption("");

    measure.sidebar = ui_column(SP_SM);
    ui_check(mitsuami_set_align_items(measure.sidebar, 1), "align");
    ui_check(mitsuami_set_shrink(measure.sidebar, 0), "shrink");
    for (size_t i = 0; i < UI_LEN(names); i++)
        ui_add(measure.sidebar, ui_button(names[i], NULL, NULL), 0);

    /* No wider than the room left, whatever its cards' width. */
    uint32_t panel = ui_column(SP_SM);
    ui_check(mitsuami_set_grow(panel, 1), "grow");
    ui_check(mitsuami_set_min_size(panel, mitsuami_px(0), mitsuami_auto()), "min size");
    measure.panel_text = ui_caption("");
    uint32_t cards = ui_row(SP_NONE);
    ui_check(mitsuami_set_align_items(cards, 0), "align");
    ui_check(mitsuami_set_wrap(cards, true), "wrap");
    for (size_t i = 0; i < 6; i++) {
        char title[16];
        snprintf(title, sizeof title, "Card %zu", i + 1);
        measure.cards[i] = ui_column(SP_XS);
        ui_padding(measure.cards[i], SP_SM);
        uint32_t progress = ui_labelled(MITSUAMI_KIND_PROGRESS, "Progress");
        ui_set_number(progress, MITSUAMI_NUMBER_PROP_PROGRESS, (i + 1) / 6.0);
        ui_add(measure.cards[i], ui_text(title), progress, 0);
        ui_add(cards, measure.cards[i], 0);
    }
    ui_add(panel, ui_heading("Panel"), measure.panel_text, cards, 0);

    measure.layout = ui_column(SP_LG);
    ui_add(measure.layout, measure.sidebar, panel, 0);
    set_wide(true);
    ui_add(page, measure.window_text, measure.layout, 0);

    measure.observers[0] = mitsuami_observe_size(showcase_window(), window_sized, NULL);
    measure.observers[1] = mitsuami_observe_size(panel, panel_sized, NULL);
    ui_check(measure.observers[0] && measure.observers[1], "observe size");
    return page;
}
