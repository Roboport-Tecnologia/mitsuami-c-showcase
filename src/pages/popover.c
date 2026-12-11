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
#include "ui.h"

static struct {
    bool branches, rename;
    char name[256], draft[256];
    uint32_t branches_popover, rename_popover, field, status;
    uint64_t timer;
} pop;

static void show_status(void)
{
    char text[300];
    if (pop.branches)
        snprintf(text, sizeof text, "Branches open: click outside or press Escape.");
    else if (pop.rename)
        snprintf(text, sizeof text, "Rename open: Escape cancels.");
    else
        snprintf(text, sizeof text, "The branch is %s.", pop.name);
    ui_set_text(pop.status, MITSUAMI_TEXT_PROP_TEXT, text);
    ui_set_bool(pop.branches_popover, MITSUAMI_BOOL_PROP_POPOVER_SHOWN, pop.branches);
    ui_set_bool(pop.rename_popover, MITSUAMI_BOOL_PROP_POPOVER_SHOWN, pop.rename);
}

static void reopen(void *user)
{
    (void)user;
    pop.timer = 0;
    pop.rename = true;
    show_status();
}

static void stop(void)
{
    if (pop.timer)
        mitsuami_cancel_timer(pop.timer);
    pop.timer = 0;
}

enum { OPEN_BRANCHES, BRANCHES, OPEN_RENAME, RENAME_POPOVER, FIELD, RENAME, CLOSE_AND_REOPEN };

static void pop_event(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)node;
    uintptr_t which = (uintptr_t)user;
    if (event->kind == MITSUAMI_EVENT_KIND_POPOVER_SHOWN_CHANGED) {
        /* The user dismissed it. */
        *(which == BRANCHES ? &pop.branches : &pop.rename) = event->flag;
    } else if (which == FIELD && event->kind == MITSUAMI_EVENT_KIND_CHANGED) {
        ui_event_text(event, pop.draft, sizeof pop.draft);
        return;
    } else if (event->kind != MITSUAMI_EVENT_KIND_CLICK) {
        return;
    } else if (which == OPEN_BRANCHES) {
        pop.branches = true;
    } else if (which == OPEN_RENAME) {
        /* Each opening starts from the name. */
        snprintf(pop.draft, sizeof pop.draft, "%s", pop.name);
        ui_set_text(pop.field, MITSUAMI_TEXT_PROP_VALUE, pop.draft);
        pop.rename = true;
    } else if (which == RENAME) {
        snprintf(pop.name, sizeof pop.name, "%s", pop.draft);
        pop.rename = false;
    } else if (which == CLOSE_AND_REOPEN) {
        pop.rename = false;
        stop();
        pop.timer = mitsuami_set_timer(100, false, reopen, NULL);
    }
    show_status();
}

/* A button and the popover it shows, in a row: the popover's parent is
   what it points at. */
static uint32_t with_popover(const char *label, uintptr_t opens, uint32_t popover)
{
    uint32_t row = ui_row(SP_NONE);
    ui_add(row, ui_button(label, pop_event, (void *)opens), popover, 0);
    return row;
}

static uint32_t popover(uintptr_t which)
{
    uint32_t id = ui_create(MITSUAMI_KIND_POPOVER);
    ui_check(mitsuami_set_gap(id, mitsuami_spacing(SP_SM)), "gap");
    ui_on(id, pop_event, (void *)which);
    return id;
}

uint32_t page_popover(void)
{
    stop();
    pop.branches = pop.rename = false;
    snprintf(pop.name, sizeof pop.name, "feature/popover");
    showcase_on_leave(stop);

    pop.branches_popover = popover(BRANCHES);
    ui_add(pop.branches_popover, ui_heading("Branches"), ui_text("main"), ui_text("develop"),
           ui_text("release/2026.22"), 0);

    pop.rename_popover = popover(RENAME_POPOVER);
    pop.field = ui_create(MITSUAMI_KIND_TEXT_INPUT);
    ui_set_text(pop.field, MITSUAMI_TEXT_PROP_A11Y_LABEL, "Name");
    ui_check(mitsuami_set_size(pop.field, mitsuami_px(240), mitsuami_auto()), "size");
    ui_on(pop.field, pop_event, (void *)FIELD);
    ui_add(pop.rename_popover, pop.field, ui_button("Rename", pop_event, (void *)RENAME),
           ui_button("Close and Reopen", pop_event, (void *)CLOSE_AND_REOPEN), 0);

    pop.status = ui_text("");
    ui_set_text(pop.status, MITSUAMI_TEXT_PROP_TEST_ID, "status");
    show_status();

    uint32_t page = ui_column(SP_LG);
    ui_padding(page, SP_XL);
    ui_check(mitsuami_set_align_items(page, 1), "align");
    ui_add(page, with_popover("Contains in", OPEN_BRANCHES, pop.branches_popover),
           with_popover("Rename\xE2\x80\xA6", OPEN_RENAME, pop.rename_popover), pop.status, 0);
    return page;
}
