/* A window's toolbar, as mitsuami's examples/toolbar.rs: 2ksbox's
   launcher header, at the bar's trailing end a download's progress (only
   while it runs) and a status line cut off at one line.
   - Start and stop the download: its item comes and goes.
   - Make the status long: it's cut off, and its tooltip has all of it.
   - The toolbar's button works like any other.
   The items are the showcase window's, so they go when the page is left. */

#include <stdio.h>

#include "pages.h"
#include "ui.h"

static const char long_status[] = "Couldn't start the player: /Applications/2ksbox.app/Contents/MacOS/player exited "
                                  "with status 1 before its window opened.";

static struct {
    bool busy;
    unsigned machines;
    char status[256];
    uint32_t items[3], status_text, machines_text, toggle;
} bar;

static void show_machines(void)
{
    char text[32];
    if (bar.machines == 0)
        snprintf(text, sizeof text, "No machines yet.");
    else if (bar.machines == 1)
        snprintf(text, sizeof text, "1 machine.");
    else
        snprintf(text, sizeof text, "%u machines.", bar.machines);
    ui_set_text(bar.machines_text, MITSUAMI_TEXT_PROP_TEXT, text);
}

static void set_status(const char *text)
{
    /* Copying the buffer onto itself is undefined (glibc empties it). */
    if (text != bar.status)
        snprintf(bar.status, sizeof bar.status, "%s", text);
    ui_set_text(bar.status_text, MITSUAMI_TEXT_PROP_TEXT, text);
    ui_set_text(bar.status_text, MITSUAMI_TEXT_PROP_TOOLTIP, text);
}

static uint32_t item(uint32_t content)
{
    uint32_t id = ui_create(MITSUAMI_KIND_TOOLBAR_ITEM);
    ui_add(id, content, 0);
    ui_add(showcase_window(), id, 0);
    return id;
}

static void remove_items(void)
{
    for (size_t i = 0; i < UI_LEN(bar.items); i++)
        if (bar.items[i]) {
            mitsuami_destroy(bar.items[i]);
            bar.items[i] = 0;
        }
}

enum { NEW_MACHINE, DOWNLOAD, LONG, SHORT };

static void bar_event(void *user, uint32_t node, const MitsuamiEvent *event);

/* The items, in order: made again as the download's comes and goes, as
   items go after those already in the bar. */
static void show_items(void)
{
    remove_items();
    if (bar.busy) {
        uint32_t row = ui_row(SP_SM);
        ui_add(row, ui_labelled(MITSUAMI_KIND_SPINNER, "Downloading presets"),
               ui_text("Downloading presets\xE2\x80\xA6 12 MB"), 0);
        bar.items[0] = item(row);
    }
    bar.status_text = ui_text("");
    ui_set_number(bar.status_text, MITSUAMI_NUMBER_PROP_MAX_LINES, 1);
    ui_check(mitsuami_set_max_size(bar.status_text, mitsuami_px(320), mitsuami_auto()), "max size");
    set_status(bar.status);
    bar.items[1] = item(bar.status_text);
    bar.items[2] = item(ui_button("New machine", bar_event, (void *)NEW_MACHINE));
}

static void bar_event(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)node;
    if (event->kind != MITSUAMI_EVENT_KIND_CLICK)
        return;
    switch ((uintptr_t)user) {
    case NEW_MACHINE:
        bar.machines++;
        show_machines();
        break;
    case DOWNLOAD:
        bar.busy = !bar.busy;
        ui_set_text(bar.toggle, MITSUAMI_TEXT_PROP_LABEL, bar.busy ? "Stop the download" : "Start a download");
        show_items();
        break;
    case LONG:
        set_status(long_status);
        break;
    case SHORT:
        set_status("Ready");
        break;
    }
}

uint32_t page_toolbar(void)
{
    bar.busy = false;
    bar.machines = 0;
    snprintf(bar.status, sizeof bar.status, "Ready");
    showcase_on_leave(remove_items);
    show_items();
    uint32_t page = ui_column(SP_LG);
    ui_padding(page, SP_XL);
    bar.machines_text = ui_text("");
    show_machines();
    uint32_t buttons = ui_row(SP_MD);
    bar.toggle = ui_button("Start a download", bar_event, (void *)DOWNLOAD);
    ui_add(buttons, bar.toggle, ui_button("Long status", bar_event, (void *)LONG),
           ui_button("Short status", bar_event, (void *)SHORT), 0);
    ui_add(page, bar.machines_text, buttons, 0);
    return page;
}
