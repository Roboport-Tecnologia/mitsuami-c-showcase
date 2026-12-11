/* Separator, as mitsuami's examples/separator.rs:
   - lines between groups of settings, across the column;
   - vertical lines between groups of buttons in a row;
   - a playground: turn a bar of buttons from a row to a column, and its
     separators with it.
   - a raw platform setting: GTK's spacer class. */

#include "pages.h"
#include "ui.h"

static uint32_t separator(bool vertical)
{
    uint32_t id = ui_create(MITSUAMI_KIND_SEPARATOR);
    ui_set_enum(id, MITSUAMI_ENUM_PROP_ORIENTATION, vertical);
    return id;
}

static uint32_t gallery(void)
{
    uint32_t section = ui_section("Between groups");
    uint32_t row = ui_row(SP_SM);
    ui_check(mitsuami_set_align_items(row, 4), "align");
    ui_add(row, ui_button("Cut", NULL, NULL), ui_button("Copy", NULL, NULL), ui_button("Paste", NULL, NULL),
           separator(true), ui_button("Undo", NULL, NULL), ui_button("Redo", NULL, NULL), 0);
    ui_add(section, ui_labelled(MITSUAMI_KIND_CHECKBOX, "Start with sound"),
           ui_labelled(MITSUAMI_KIND_CHECKBOX, "Pause in the background"), separator(false),
           ui_labelled(MITSUAMI_KIND_CHECKBOX, "Check for updates"), separator(false), row, 0);
    return section;
}

static uint32_t bar, line;

static void turned(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)user;
    (void)node;
    if (event->kind != MITSUAMI_EVENT_KIND_CHANGED)
        return;
    ui_check(mitsuami_set_direction(bar, !event->flag), "direction");
    ui_set_enum(line, MITSUAMI_ENUM_PROP_ORIENTATION, !event->flag);
}

/* A bar of buttons that turns, and its separators with it. */
static uint32_t playground(void)
{
    uint32_t section = ui_section("Try it");
    uint32_t toggle = ui_labelled(MITSUAMI_KIND_SWITCH, "Buttons in a column");
    ui_on(toggle, turned, NULL);
    uint32_t toggle_row = ui_row(SP_SM);
    ui_add(toggle_row, toggle, ui_text("Buttons in a column"), 0);
    bar = ui_column(SP_SM);
    ui_check(mitsuami_set_direction(bar, true), "direction");
    ui_check(mitsuami_set_align_self(bar, 1), "align");
    line = separator(true);
    ui_add(bar, ui_button("Back", NULL, NULL), ui_button("Forward", NULL, NULL), line,
           ui_button("Reload", NULL, NULL), 0);
    ui_add(section, toggle_row, bar, 0);
    return section;
}

static uint32_t platform_option(void)
{
    uint32_t section = ui_section("A platform option");
    uint32_t tweaked = ui_create(MITSUAMI_KIND_SEPARATOR);
    bool gtk = ui_gtk_add_class(tweaked, "spacer");
    ui_add(section, ui_text("Plain"), ui_create(MITSUAMI_KIND_SEPARATOR), ui_text("Tweaked"), tweaked, 0);
    ui_add(section, ui_caption(gtk ? "GTK: the spacer class keeps the separator's room but draws nothing, as libadwaita spaces groups." : "This port sets it on GTK only."), 0);
    return section;
}

uint32_t page_separator(void)
{
    uint32_t page = ui_page();
    ui_add(page, gallery(), playground(), platform_option(), 0);
    return page;
}
