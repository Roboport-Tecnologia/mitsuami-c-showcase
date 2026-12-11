/* Menu buttons, as mitsuami's examples/menu_button.rs. Click a button to
   open its menu, as the platform shows it.
   - A gallery: a caption, an icon before it, the icon alone, borderless,
     and disabled.
   - A machine's actions: items that change with its state (Start or Stop,
     a disabled Reset while it's off), a submenu of radio items, a check
     item and separators. The log under it says what was chosen.
   - A menu built as it opens: Finish names the branch chosen beside it
     when the menu opens, and isn't there on main.
   - a raw platform setting: GTK's direction up. */

#include <stdio.h>

#include "pages.h"
#include "ui.h"

#define PLUS UI_ICON("plus", "list-add-symbolic", "\xEE\x9C\x90")

static uint32_t add_button(const char *icon, bool icon_only, uint32_t style, bool enabled)
{
    MitsuamiMenuEntry menu[] = {ui_item(1, "Disc image\xE2\x80\xA6"), ui_item(2, "Folder\xE2\x80\xA6"), ui_separator(),
                                ui_item(3, "Guest tools")};
    uint32_t id = ui_labelled(MITSUAMI_KIND_MENU_BUTTON, "Add");
    if (icon)
        ui_set_text(id, MITSUAMI_TEXT_PROP_ICON, icon);
    if (icon_only) {
        ui_set_bool(id, MITSUAMI_BOOL_PROP_ICON_ONLY, true);
        ui_set_text(id, MITSUAMI_TEXT_PROP_TOOLTIP, "Add");
    }
    ui_set_enum(id, MITSUAMI_ENUM_PROP_BUTTON_STYLE, style);
    ui_set_bool(id, MITSUAMI_BOOL_PROP_ENABLED, enabled);
    ui_set_menu(id, menu, UI_LEN(menu));
    return id;
}

static uint32_t gallery(void)
{
    uint32_t section = ui_section("Menu buttons");
    uint32_t row = ui_row(SP_MD);
    ui_add(row, add_button(NULL, false, 0, true), add_button(PLUS, false, 0, true), add_button(PLUS, true, 0, true),
           add_button(PLUS, false, 2, true), add_button(NULL, false, 0, false), 0);
    ui_add(section, row, 0);
    return section;
}

enum { START_STOP = 1, RESET, SLOW, NORMAL, FAST, SOUND };
static const char *const speeds[] = {"Slow", "Normal", "Fast"};

static struct {
    bool running, sound;
    unsigned speed;
    const char *said;
    uint32_t button, state, log;
} machine;

/* The menu as the machine's state has it: set again whenever it changes. */
static void show_machine(void)
{
    MitsuamiMenuEntry menu[] = {
        ui_item(START_STOP, machine.running ? "Stop" : "Start"),
        ui_item_with(RESET, "Reset", machine.running, 0),
        ui_separator(),
        ui_submenu("Speed"),
        ui_item_with(SLOW, "Slow", true, machine.speed == 0 ? 4 : 3),
        ui_item_with(NORMAL, "Normal", true, machine.speed == 1 ? 4 : 3),
        ui_item_with(FAST, "Fast", true, machine.speed == 2 ? 4 : 3),
        ui_submenu_end(),
        ui_item_with(SOUND, "Sound", true, machine.sound ? 2 : 1),
    };
    ui_set_menu(machine.button, menu, UI_LEN(menu));
    ui_set_text(machine.state, MITSUAMI_TEXT_PROP_TEXT,
                machine.running ? "Windows 98 is running" : "Windows 98 is off");
    char text[256];
    snprintf(text, sizeof text, "%s \xC2\xB7 speed %s \xC2\xB7 sound %s", machine.said, speeds[machine.speed],
             machine.sound ? "on" : "off");
    ui_set_text(machine.log, MITSUAMI_TEXT_PROP_TEXT, text);
}

static void chose(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)user;
    (void)node;
    if (event->kind != MITSUAMI_EVENT_KIND_MENU_ITEM)
        return;
    switch (event->index) {
    case START_STOP:
        machine.running = !machine.running;
        machine.said = machine.running ? "Started" : "Stopped";
        break;
    case RESET:
        machine.said = "Reset";
        break;
    case SLOW:
    case NORMAL:
    case FAST:
        machine.speed = (unsigned)(event->index - SLOW);
        break;
    case SOUND:
        machine.sound = !machine.sound;
        break;
    }
    show_machine();
}

static uint32_t a_machine(void)
{
    machine.running = false;
    machine.sound = true;
    machine.speed = 1;
    machine.said = "Nothing chosen yet";
    uint32_t section = ui_section("A machine");
    uint32_t row = ui_row(SP_MD);
    machine.state = ui_text("");
    ui_check(mitsuami_set_grow(machine.state, 1), "grow");
    machine.button = ui_labelled(MITSUAMI_KIND_MENU_BUTTON, "Actions");
    ui_on(machine.button, chose, NULL);
    machine.log = ui_caption("");
    show_machine();
    ui_add(row, machine.state, machine.button, 0);
    ui_add(section, row, machine.log, 0);
    return section;
}

static const char *const branches[] = {"main", "feature/login", "release/2.0"};

static struct {
    size_t branch;
    uint32_t log;
    char finish[64], finished[96];
} flow;

/* Reads the branch chosen as the menu opens. */
static void build_flow(void *user, uint32_t node)
{
    (void)user;
    snprintf(flow.finish, sizeof flow.finish, "Finish %s", branches[flow.branch]);
    MitsuamiMenuEntry menu[] = {ui_item(1, "Start Feature\xE2\x80\xA6"), ui_item(2, flow.finish)};
    ui_set_menu(node, menu, flow.branch == 0 ? 1 : 2);
}

static void flow_event(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)node;
    if ((uintptr_t)user == 0) {
        if (event->kind == MITSUAMI_EVENT_KIND_CHANGED)
            flow.branch = (size_t)event->index;
        return;
    }
    if (event->kind != MITSUAMI_EVENT_KIND_MENU_ITEM)
        return;
    if (event->index == 1) {
        ui_set_text(flow.log, MITSUAMI_TEXT_PROP_TEXT, "Started a feature");
    } else {
        snprintf(flow.finished, sizeof flow.finished, "Finished %s", branches[flow.branch]);
        ui_set_text(flow.log, MITSUAMI_TEXT_PROP_TEXT, flow.finished);
    }
}

static uint32_t git_flow(void)
{
    flow.branch = 0;
    uint32_t section = ui_section("Built as it opens");
    uint32_t row = ui_row(SP_MD);
    uint32_t branch = ui_select("Branch", branches, UI_LEN(branches), 0);
    ui_on(branch, flow_event, (void *)0);
    uint32_t button = ui_labelled(MITSUAMI_KIND_MENU_BUTTON, "Git-Flow");
    ui_check(mitsuami_set_menu_on_open(button, build_flow, NULL), "menu on open");
    ui_on(button, flow_event, (void *)1);
    flow.log = ui_caption("Nothing chosen yet");
    ui_add(row, branch, button, 0);
    ui_add(section, row, flow.log, 0);
    return section;
}

static uint32_t platform_option(void)
{
    MitsuamiMenuEntry menu[] = {ui_item(1, "Disc image\xE2\x80\xA6"), ui_item(2, "Folder\xE2\x80\xA6")};
    uint32_t section = ui_section("A platform option");
    uint32_t row = ui_row(SP_LG);
    ui_check(mitsuami_set_align_items(row, 2), "align");
    uint32_t plain = ui_labelled(MITSUAMI_KIND_MENU_BUTTON, "Plain");
    ui_set_menu(plain, menu, UI_LEN(menu));
    uint32_t tweaked = ui_labelled(MITSUAMI_KIND_MENU_BUTTON, "Tweaked");
    ui_set_menu(tweaked, menu, UI_LEN(menu));
    /* GTK_ARROW_UP */
    bool gtk = ui_gtk_set_int(tweaked, "gtk_menu_button_set_direction", 0);
    ui_add(row, plain, tweaked, 0);
    ui_add(section, row, 0);
    ui_add(section, ui_caption(gtk ? "GTK: direction up opens the popover above the button, and turns its arrow." : "This port sets it on GTK only."), 0);
    return section;
}

uint32_t page_menu_button(void)
{
    uint32_t page = ui_page();
    ui_add(page, gallery(), a_machine(), git_flow(), platform_option(), 0);
    return page;
}
