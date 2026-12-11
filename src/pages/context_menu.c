/* Context menus, as mitsuami's examples/context_menu.rs. Right-click (or
   the platform's other gestures) to show each menu.
   - A machine list whose rows each have a menu: a title that changes, an
     item disabled while the machine runs, a submenu of radio items, a check
     item, separators.
   - A list whose menus are built as they open, from the selection then: a
     selected row's menu deletes every selected machine, another row's only
     its own.
   - A box with a menu, over its text but not over the button in it, which
     has its own.
   - A text field with none of ours: the platform's Cut, Copy and Paste.
   The rows' menus follow the machines' state: a row is built again when it
   changes, as its key carries the state's generation. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pages.h"
#include "ui.h"

#define MAX_MACHINES 32

typedef struct {
    unsigned id;
    char name[64];
} Machine;

static struct {
    Machine all[MAX_MACHINES];
    size_t count;
    unsigned running; /* 0: none */
    bool newest, details;
    unsigned generation;
    char keys[MAX_MACHINES][24];
    uint32_t list;
} machines;

enum { START_STOP = 1, DUPLICATE, BY_NAME, BY_NEWEST, DETAILS, DELETE };

static Machine *find(unsigned id)
{
    for (size_t i = 0; i < machines.count; i++)
        if (machines.all[i].id == id)
            return &machines.all[i];
    return NULL;
}

static int by_name(const void *a, const void *b)
{
    return strcmp(((const Machine *)a)->name, ((const Machine *)b)->name);
}

static int by_newest(const void *a, const void *b)
{
    return (int)((const Machine *)b)->id - (int)((const Machine *)a)->id;
}

static void show_machines(void)
{
    qsort(machines.all, machines.count, sizeof(Machine), machines.newest ? by_newest : by_name);
    machines.generation++;
    const char *keys[MAX_MACHINES];
    for (size_t i = 0; i < machines.count; i++) {
        snprintf(machines.keys[i], sizeof machines.keys[i], "%u:%u", machines.all[i].id, machines.generation);
        keys[i] = machines.keys[i];
    }
    ui_list_set_keys(machines.list, keys, machines.count);
}

static void machine_event(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)node;
    if (event->kind != MITSUAMI_EVENT_KIND_CONTEXT_MENU_ITEM)
        return;
    unsigned id = (unsigned)(uintptr_t)user;
    Machine *machine = find(id);
    if (!machine)
        return;
    switch (event->index) {
    case START_STOP:
        machines.running = machines.running == id ? 0 : id;
        break;
    case DUPLICATE:
        if (machines.count < MAX_MACHINES) {
            unsigned next = 0;
            for (size_t i = 0; i < machines.count; i++)
                next = machines.all[i].id > next ? machines.all[i].id : next;
            Machine copy;
            copy.id = next + 1;
            snprintf(copy.name, sizeof copy.name, "%.58s copy", machine->name);
            machines.all[machines.count++] = copy;
        }
        break;
    case BY_NAME:
    case BY_NEWEST:
        machines.newest = event->index == BY_NEWEST;
        break;
    case DETAILS:
        machines.details = !machines.details;
        break;
    case DELETE:
        *machine = machines.all[--machines.count];
        break;
    }
    show_machines();
}

static uint32_t caption_if(bool shown, const char *text)
{
    uint32_t id = ui_caption(text);
    ui_check(mitsuami_set_hidden(id, !shown), "hidden");
    return id;
}

static uint32_t machine_row(void *user, uint32_t list, const char *key)
{
    (void)user;
    (void)list;
    unsigned id = (unsigned)strtoul(key, NULL, 10);
    Machine *machine = find(id);
    if (!machine)
        return 0;
    bool running = machines.running == id;
    uint32_t row = ui_row(SP_NONE);
    ui_check(mitsuami_set_gap(row, mitsuami_px(8)), "gap");
    MitsuamiLength x = mitsuami_px(8), none = mitsuami_px(0);
    ui_check(mitsuami_set_padding(row, none, x, none, x), "padding");
    ui_check(mitsuami_set_size(row, mitsuami_auto(), mitsuami_px(28)), "size");
    uint32_t name = ui_text(machine->name);
    ui_check(mitsuami_set_grow(name, 1), "grow");
    char number[16];
    snprintf(number, sizeof number, "#%u", id);
    ui_add(row, name, caption_if(machines.details, number), caption_if(running, "Running"), 0);
    MitsuamiMenuEntry menu[] = {
        ui_item(START_STOP, running ? "Stop" : "Start"),
        ui_item(DUPLICATE, "Duplicate"),
        ui_separator(),
        ui_submenu("Sort By"),
        ui_item_with(BY_NAME, "Name", true, machines.newest ? 3 : 4),
        ui_item_with(BY_NEWEST, "Newest", true, machines.newest ? 4 : 3),
        ui_submenu_end(),
        ui_item_with(DETAILS, "Show Details", true, machines.details ? 2 : 1),
        ui_separator(),
        ui_item_with(DELETE, "Delete", !running, 0),
    };
    ui_check(mitsuami_set_context_menu(row, menu, UI_LEN(menu)), "context menu");
    ui_on(row, machine_event, (void *)(uintptr_t)id);
    return row;
}

static const UiList machine_spec = {machine_row, NULL, NULL, NULL};

static uint32_t machine_list(void)
{
    static const char *const names[] = {"Windows 98", "Windows 2000", "Windows XP"};
    machines.count = 0;
    for (unsigned i = 0; i < 3; i++) {
        machines.all[i].id = i + 1;
        snprintf(machines.all[i].name, sizeof machines.all[i].name, "%s", names[i]);
        machines.count++;
    }
    machines.running = 0;
    machines.newest = machines.details = false;
    uint32_t section = ui_column(SP_SM);
    machines.list = ui_list(&machine_spec);
    ui_check(mitsuami_set_size(machines.list, mitsuami_auto(), mitsuami_px(160)), "size");
    show_machines();
    ui_add(section, ui_heading("Machines"), machines.list, 0);
    return section;
}

static struct {
    Machine all[3];
    size_t count;
    uint32_t list;
    char title[96];
    /* What the menu last built deletes: its keys. */
    char doomed_buf[256];
    const char *doomed[3];
    size_t doomed_count;
} chosen;

static const char *key_of(unsigned id)
{
    static char keys[4][8];
    snprintf(keys[id], sizeof keys[id], "%u", id);
    return keys[id];
}

static void show_chosen(void)
{
    const char *keys[3];
    for (size_t i = 0; i < chosen.count; i++)
        keys[i] = key_of(chosen.all[i].id);
    ui_list_set_keys(chosen.list, keys, chosen.count);
}

/* Read as the menu opens: the selection if the row is in it, else the row. */
static void build_menu(void *user, uint32_t row)
{
    unsigned id = (unsigned)(uintptr_t)user;
    chosen.doomed_count =
        ui_list_selected(chosen.list, chosen.doomed_buf, sizeof chosen.doomed_buf, chosen.doomed, 3);
    bool in_selection = false;
    for (size_t i = 0; i < chosen.doomed_count; i++)
        in_selection |= strtoul(chosen.doomed[i], NULL, 10) == id;
    if (!in_selection) {
        snprintf(chosen.doomed_buf, sizeof chosen.doomed_buf, "%u", id);
        chosen.doomed[0] = chosen.doomed_buf;
        chosen.doomed_count = 1;
    }
    const char *name = "";
    for (size_t i = 0; i < chosen.count; i++)
        if (chosen.all[i].id == id)
            name = chosen.all[i].name;
    if (chosen.doomed_count == 1)
        snprintf(chosen.title, sizeof chosen.title, "Delete %s", name);
    else
        snprintf(chosen.title, sizeof chosen.title, "Delete %zu Machines", chosen.doomed_count);
    MitsuamiMenuEntry menu[] = {ui_item(1, chosen.title)};
    ui_check(mitsuami_set_context_menu(row, menu, 1), "context menu");
}

static void delete_chosen(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)user;
    (void)node;
    if (event->kind != MITSUAMI_EVENT_KIND_CONTEXT_MENU_ITEM)
        return;
    size_t kept = 0;
    for (size_t i = 0; i < chosen.count; i++) {
        bool doomed = false;
        for (size_t j = 0; j < chosen.doomed_count; j++)
            doomed |= strtoul(chosen.doomed[j], NULL, 10) == chosen.all[i].id;
        if (!doomed)
            chosen.all[kept++] = chosen.all[i];
    }
    chosen.count = kept;
    show_chosen();
}

static uint32_t chosen_row(void *user, uint32_t list, const char *key)
{
    (void)user;
    (void)list;
    unsigned id = (unsigned)strtoul(key, NULL, 10);
    uint32_t row = ui_row(SP_NONE);
    MitsuamiLength x = mitsuami_px(8), none = mitsuami_px(0);
    ui_check(mitsuami_set_padding(row, none, x, none, x), "padding");
    ui_check(mitsuami_set_size(row, mitsuami_auto(), mitsuami_px(28)), "size");
    for (size_t i = 0; i < chosen.count; i++)
        if (chosen.all[i].id == id)
            ui_add(row, ui_text(chosen.all[i].name), 0);
    ui_check(mitsuami_set_context_menu_on_open(row, build_menu, (void *)(uintptr_t)id), "menu on open");
    ui_on(row, delete_chosen, NULL);
    return row;
}

static const UiList chosen_spec = {chosen_row, NULL, NULL, NULL};

static uint32_t selection(void)
{
    static const char *const names[] = {"Windows 98", "Windows XP", "Windows 7"};
    chosen.count = 3;
    for (unsigned i = 0; i < 3; i++) {
        chosen.all[i].id = i + 1;
        snprintf(chosen.all[i].name, sizeof chosen.all[i].name, "%s", names[i]);
    }
    uint32_t section = ui_column(SP_SM);
    chosen.list = ui_list(&chosen_spec);
    ui_set_enum(chosen.list, MITSUAMI_ENUM_PROP_SELECTION_MODE, 2);
    ui_check(mitsuami_set_size(chosen.list, mitsuami_auto(), mitsuami_px(120)), "size");
    show_chosen();
    ui_add(section, ui_heading("The selection"), chosen.list, 0);
    return section;
}

static uint32_t said;

static void box_event(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)node;
    if (event->kind == MITSUAMI_EVENT_KIND_CONTEXT_MENU_ITEM)
        ui_set_text(said, MITSUAMI_TEXT_PROP_TEXT, user);
}

static uint32_t boxes(void)
{
    uint32_t section = ui_column(SP_SM);
    uint32_t box = ui_row(SP_MD);
    ui_padding(box, SP_MD);
    MitsuamiMenuEntry box_menu[] = {ui_item(1, "The Box's Item")};
    ui_check(mitsuami_set_context_menu(box, box_menu, 1), "context menu");
    ui_on(box, box_event, (void *)"The box's item");
    said = ui_text("Nothing chosen yet");
    ui_check(mitsuami_set_grow(said, 1), "grow");
    uint32_t button = ui_button("Button", NULL, NULL);
    MitsuamiMenuEntry button_menu[] = {ui_item(1, "The Button's Item")};
    ui_check(mitsuami_set_context_menu(button, button_menu, 1), "context menu");
    ui_on(button, box_event, (void *)"The button's item");
    ui_add(box, said, button, 0);
    uint32_t field = ui_create(MITSUAMI_KIND_TEXT_INPUT);
    ui_set_text(field, MITSUAMI_TEXT_PROP_PLACEHOLDER, "The platform's own menu");
    ui_add(section, ui_heading("A box and a button"), box, field, 0);
    return section;
}

uint32_t page_context_menu(void)
{
    uint32_t page = ui_page();
    ui_add(page, machine_list(), selection(), boxes(), 0);
    return page;
}
