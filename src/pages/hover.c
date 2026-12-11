/* Hover, as mitsuami's examples/hover.rs. Move the pointer over things
   here: each says when the platform reports it over them.
   - A box that stays hovered while the pointer is on the button inside.
   - A list whose rows show their Start button while hovered; their
     context menu has Start too, for the keyboard.
   - A label that turns into a field when double-clicked, as a name is
     renamed in place (the button beside it keeps its own clicks).
   - A hint laid over a text area's first line, in the placeholder colour:
     it lets the pointer through, so a click on it reaches the text area.
     Turn "Clicks pass through" off and the hint takes the click instead. */

#include <stdio.h>
#include <stdlib.h>

#include "pages.h"
#include "ui.h"

static uint32_t box_text;

static void box_hover(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)user;
    (void)node;
    if (event->kind == MITSUAMI_EVENT_KIND_HOVER)
        ui_set_text(box_text, MITSUAMI_TEXT_PROP_TEXT, event->flag ? "Hovered" : "Not hovered");
}

static uint32_t a_box(void)
{
    uint32_t section = ui_section("A box and a button inside");
    uint32_t box = ui_row(SP_MD);
    ui_padding(box, SP_MD);
    ui_set_bool(box, MITSUAMI_BOOL_PROP_HOVER, true);
    ui_on(box, box_hover, NULL);
    box_text = ui_text("Not hovered");
    ui_add(box, box_text, ui_button("Inside", NULL, NULL), 0);
    ui_add(section, box, 0);
    return section;
}

static const char *const machine_names[] = {"Windows 98", "Windows XP", "Windows 2000"};

static struct {
    /* Each row's Start button, while the list shows the row. */
    uint32_t start[3];
    uint32_t started;
} rows;

static void start(size_t index)
{
    char text[64];
    snprintf(text, sizeof text, "Started %s", machine_names[index]);
    ui_set_text(rows.started, MITSUAMI_TEXT_PROP_TEXT, text);
}

static void row_event(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)node;
    size_t index = (uintptr_t)user;
    if (event->kind == MITSUAMI_EVENT_KIND_HOVER)
        /* Not checked: the list may have let the row go. */
        mitsuami_set_hidden(rows.start[index], !event->flag);
    else if (event->kind == MITSUAMI_EVENT_KIND_CONTEXT_MENU_ITEM || event->kind == MITSUAMI_EVENT_KIND_CLICK)
        start(index);
}

static uint32_t machine_row(void *user, uint32_t list, const char *key)
{
    (void)user;
    (void)list;
    size_t index = strtoul(key, NULL, 10) - 1;
    if (index >= UI_LEN(machine_names))
        return 0;
    uint32_t row = ui_row(SP_MD);
    MitsuamiLength x = mitsuami_spacing(SP_SM), none = mitsuami_px(0);
    ui_check(mitsuami_set_padding(row, none, x, none, x), "padding");
    ui_check(mitsuami_set_size(row, mitsuami_auto(), mitsuami_px(32)), "size");
    ui_set_bool(row, MITSUAMI_BOOL_PROP_HOVER, true);
    MitsuamiMenuEntry menu[] = {ui_item(1, "Start")};
    ui_check(mitsuami_set_context_menu(row, menu, 1), "context menu");
    ui_on(row, row_event, (void *)(uintptr_t)index);
    uint32_t name = ui_text(machine_names[index]);
    ui_check(mitsuami_set_grow(name, 1), "grow");
    rows.start[index] = ui_button("Start", row_event, (void *)(uintptr_t)index);
    ui_check(mitsuami_set_hidden(rows.start[index], true), "hidden");
    ui_add(row, name, rows.start[index], 0);
    return row;
}

static const UiList row_spec = {machine_row, NULL, NULL, NULL};

static uint32_t machine_rows(void)
{
    static const char *const keys[] = {"1", "2", "3"};
    uint32_t section = ui_section("Rows");
    uint32_t list = ui_list(&row_spec);
    ui_check(mitsuami_set_size(list, mitsuami_px(320), mitsuami_px(120)), "size");
    ui_list_set_keys(list, keys, 3);
    rows.started = ui_text("Nothing started");
    ui_add(section, list, rows.started, 0);
    return section;
}

static struct {
    char name[128];
    uint32_t row, shown;
    bool editing;
} naming;

static void rename_event(void *user, uint32_t node, const MitsuamiEvent *event);

/* The name as a label, or as a field while it's renamed: in the row's
   first place either way. */
static void show_name(void)
{
    if (naming.shown)
        ui_check(mitsuami_destroy(naming.shown), "destroy");
    if (naming.editing) {
        naming.shown = ui_create(MITSUAMI_KIND_TEXT_INPUT);
        ui_set_text(naming.shown, MITSUAMI_TEXT_PROP_A11Y_LABEL, "Name");
        ui_set_text(naming.shown, MITSUAMI_TEXT_PROP_VALUE, naming.name);
        ui_on(naming.shown, rename_event, (void *)1);
    } else {
        naming.shown = ui_text(naming.name);
    }
    ui_check(mitsuami_insert_child(naming.row, naming.shown, 0), "insert");
}

static void rename_event(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)node;
    if ((uintptr_t)user == 0 && event->kind == MITSUAMI_EVENT_KIND_DOUBLE_CLICK && !naming.editing) {
        naming.editing = true;
        show_name();
    } else if ((uintptr_t)user == 1 && event->kind == MITSUAMI_EVENT_KIND_CHANGED) {
        ui_event_text(event, naming.name, sizeof naming.name);
    } else if ((uintptr_t)user == 1 && event->kind == MITSUAMI_EVENT_KIND_SUBMIT) {
        naming.editing = false;
        show_name();
    }
}

static uint32_t renaming(void)
{
    snprintf(naming.name, sizeof naming.name, "Windows 98");
    naming.editing = false;
    naming.shown = 0;
    uint32_t section = ui_section("Double-click to rename");
    naming.row = ui_row(SP_MD);
    ui_set_bool(naming.row, MITSUAMI_BOOL_PROP_DOUBLE_CLICK, true);
    ui_on(naming.row, rename_event, (void *)0);
    ui_add(naming.row, ui_button("Inside", NULL, NULL), 0);
    show_name();
    ui_add(section, naming.row, 0);
    return section;
}

static uint32_t hint_box;

static void hint_event(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)node;
    if (event->kind != MITSUAMI_EVENT_KIND_CHANGED)
        return;
    if ((uintptr_t)user == 0)
        ui_check(mitsuami_set_hidden(hint_box, event->text_len > 0), "hidden");
    else
        ui_set_bool(hint_box, MITSUAMI_BOOL_PROP_CLICK_THROUGH, event->flag);
}

/* A hint over a text area, as an app lays one where the platform's text
   area shows no placeholder: where its first line starts. */
static uint32_t hint(void)
{
    uint32_t section = ui_section("A hint over a text area");
    uint32_t holder = ui_column(SP_NONE);
    ui_check(mitsuami_set_size(holder, mitsuami_px(320), mitsuami_px(100)), "size");
    uint32_t area = ui_create(MITSUAMI_KIND_TEXT_AREA);
    ui_set_text(area, MITSUAMI_TEXT_PROP_A11Y_LABEL, "Message");
    ui_check(mitsuami_set_grow(area, 1), "grow");
    ui_on(area, hint_event, (void *)0);
    float insets[4];
    ui_check(mitsuami_text_area_insets(insets), "insets");
    hint_box = ui_column(SP_NONE);
    ui_check(mitsuami_set_position(hint_box, true, mitsuami_px(insets[0]), mitsuami_auto(), mitsuami_auto(),
                                   mitsuami_px(insets[3])),
             "position");
    ui_set_bool(hint_box, MITSUAMI_BOOL_PROP_CLICK_THROUGH, true);
    uint32_t hint_text = ui_text("Write a message");
    ui_check(mitsuami_set_color(hint_text, MITSUAMI_COLOR_PROP_TEXT_COLOR, 10, 0, 0, 0, 0), "colour");
    ui_add(hint_box, hint_text, 0);
    ui_add(holder, area, hint_box, 0);
    uint32_t through = ui_labelled(MITSUAMI_KIND_SWITCH, "Clicks pass through");
    ui_set_bool(through, MITSUAMI_BOOL_PROP_CHECKED, true);
    ui_on(through, hint_event, (void *)1);
    uint32_t row = ui_row(SP_MD);
    ui_add(row, ui_text("Clicks pass through"), through, 0);
    ui_add(section, holder, row, 0);
    return section;
}

uint32_t page_hover(void)
{
    uint32_t page = ui_page();
    ui_add(page, a_box(), machine_rows(), renaming(), hint(), 0);
    return page;
}
