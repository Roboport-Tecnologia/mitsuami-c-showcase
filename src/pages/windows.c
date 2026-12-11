/* Windows opened while the app runs, as mitsuami's examples/windows.rs:
   - a launcher whose "Edit…" buttons open one machine window each;
   - closing a machine window with unsaved changes asks first; without
     changes, it closes;
   - "Advanced…" in a machine window opens a dialog on that window: OK
     applies its changes to the machine window's form, Cancel (or Escape,
     or its close button) drops them. It closes with the machine window;
   - a machine window's "Maximized" and "Resizable" switches maximize it
     and keep the user from resizing it; maximizing it from its title bar
     sets the switch;
   - "About" opens a window that its close button closes;
   - "Open machines as" picks how the machine windows open: plain windows,
     dialogs on the launcher, or dialogs that block the whole app. It
     applies from the next opening.
   The windows close when the page is left. */

#include <stdio.h>
#include <string.h>

#include "pages.h"
#include "ui.h"

typedef struct {
    int memory, cpus;
} Settings;

typedef struct {
    const char *name;
    Settings saved, form;
    /* The window while it's open, and what's in it. */
    uint32_t window, edit, summary, memory, cpus_text, note, save, maximized;
    uint32_t advanced, advanced_cpus;
    int draft_cpus;
} Machine;

static struct {
    Machine machines[2];
    size_t open_as;
    uint32_t about;
} launcher;

static bool unsaved(const Machine *m)
{
    return m->form.memory != m->saved.memory || m->form.cpus != m->saved.cpus;
}

static void show_machine(Machine *m)
{
    char text[128];
    snprintf(text, sizeof text, "%d MB, %d CPU", m->saved.memory, m->saved.cpus);
    ui_set_text(m->summary, MITSUAMI_TEXT_PROP_TEXT, text);
    ui_set_bool(m->edit, MITSUAMI_BOOL_PROP_ENABLED, !m->window);
    if (!m->window)
        return;
    bool changed = unsaved(m);
    if (changed)
        snprintf(text, sizeof text, "%s (edited)", m->name);
    else
        snprintf(text, sizeof text, "%s", m->name);
    ui_set_text(m->window, MITSUAMI_TEXT_PROP_TITLE, text);
    snprintf(text, sizeof text, "Processors: %d", m->form.cpus);
    ui_set_text(m->cpus_text, MITSUAMI_TEXT_PROP_TEXT, text);
    ui_check(mitsuami_set_hidden(m->note, !changed), "hidden");
    ui_set_bool(m->save, MITSUAMI_BOOL_PROP_ENABLED, changed);
}

static void close_advanced(Machine *m)
{
    if (m->advanced)
        mitsuami_destroy(m->advanced);
    m->advanced = 0;
}

static void close_machine(Machine *m)
{
    close_advanced(m);
    if (m->window)
        mitsuami_destroy(m->window);
    m->window = 0;
    show_machine(m);
}

static void ask_answer(void *user, size_t button)
{
    Machine *m = user;
    if (button == 0) {
        m->saved = m->form;
        close_machine(m);
    } else if (button == 2) {
        close_machine(m);
    }
}

static void ask_to_close(Machine *m)
{
    if (!unsaved(m)) {
        close_machine(m);
        return;
    }
    char title[96];
    snprintf(title, sizeof title, "Save the changes to %s?", m->name);
    MitsuamiStr buttons[] = {mitsuami_str("Save"), mitsuami_str("Cancel"), mitsuami_str("Don't Save")};
    ui_check(mitsuami_alert(m->window, mitsuami_str(title),
                            mitsuami_str("Your changes are lost if you don't save them."), buttons, 3, 1, -1,
                            ask_answer, m),
             "alert");
}

enum { CLOSE, MEMORY, ADVANCED, MAXIMIZED, RESIZABLE, CANCEL, SAVE, ADVANCED_CLOSE, ADVANCED_CPUS, ADVANCED_CANCEL,
       ADVANCED_OK, EDIT };

typedef struct {
    Machine *machine;
    int which;
} Target;

static Target targets[2][EDIT + 1];

static void *target(Machine *m, int which)
{
    Target *t = &targets[m - launcher.machines][which];
    t->machine = m;
    t->which = which;
    return t;
}

static void open_advanced(Machine *m);
static void open_machine(Machine *m);

static void machine_event(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)node;
    Target *t = user;
    Machine *m = t->machine;
    bool click = event->kind == MITSUAMI_EVENT_KIND_CLICK, changed = event->kind == MITSUAMI_EVENT_KIND_CHANGED;
    switch (t->which) {
    case CLOSE:
        if (event->kind == MITSUAMI_EVENT_KIND_CLOSE_REQUESTED)
            ask_to_close(m);
        else if (event->kind == MITSUAMI_EVENT_KIND_MAXIMIZED_CHANGED)
            ui_set_bool(m->maximized, MITSUAMI_BOOL_PROP_CHECKED, event->flag);
        return;
    case MEMORY:
        if (changed)
            m->form.memory = (int)event->number;
        break;
    case ADVANCED:
        if (click)
            open_advanced(m);
        return;
    case MAXIMIZED:
        if (changed)
            ui_set_bool(m->window, MITSUAMI_BOOL_PROP_MAXIMIZED, event->flag);
        return;
    case RESIZABLE:
        if (changed)
            ui_set_bool(m->window, MITSUAMI_BOOL_PROP_RESIZABLE, event->flag);
        return;
    case CANCEL:
        if (click)
            ask_to_close(m);
        return;
    case SAVE:
        if (click) {
            m->saved = m->form;
            close_machine(m);
        }
        return;
    case ADVANCED_CLOSE:
        if (event->kind == MITSUAMI_EVENT_KIND_CLOSE_REQUESTED)
            m->advanced = 0;
        return;
    case ADVANCED_CPUS:
        if (changed)
            m->draft_cpus = (int)event->number;
        return;
    case ADVANCED_CANCEL:
        if (click)
            close_advanced(m);
        return;
    case ADVANCED_OK:
        if (click) {
            m->form.cpus = m->draft_cpus;
            close_advanced(m);
        }
        break;
    case EDIT:
        if (click)
            open_machine(m);
        return;
    }
    show_machine(m);
}

static uint32_t labelled_row(const char *label, uint32_t control)
{
    uint32_t row = ui_row(SP_MD);
    ui_add(row, ui_text(label), control, 0);
    return row;
}

static uint32_t new_window(const char *title, float width, float height)
{
    return ui_node(mitsuami_create_window((const uint8_t *)title, strlen(title), width, height), "window");
}

/* The advanced settings of a machine window's form, in a dialog on that
   window. Its own draft starts from the form at each opening. */
static void open_advanced(Machine *m)
{
    if (m->advanced)
        return;
    m->draft_cpus = m->form.cpus;
    m->advanced = new_window("Advanced", 320, -1);
    ui_check(mitsuami_set_modal(m->advanced, m->window, 0), "modal");
    ui_on(m->advanced, machine_event, target(m, ADVANCED_CLOSE));
    uint32_t content = ui_column(SP_LG);
    ui_padding(content, SP_XL);
    uint32_t cpus = ui_labelled(MITSUAMI_KIND_NUMBER_INPUT, "Processors");
    ui_check(mitsuami_set_range(cpus, 1, 16, 0), "range");
    ui_set_number(cpus, MITSUAMI_NUMBER_PROP_NUMBER, m->draft_cpus);
    ui_on(cpus, machine_event, target(m, ADVANCED_CPUS));
    uint32_t buttons = ui_row(SP_SM);
    ui_check(mitsuami_set_justify(buttons, 2), "justify");
    uint32_t cancel = ui_button("Cancel", machine_event, target(m, ADVANCED_CANCEL));
    ui_set_enum(cancel, MITSUAMI_ENUM_PROP_BUTTON_ROLE, 2);
    uint32_t ok = ui_button("OK", machine_event, target(m, ADVANCED_OK));
    ui_set_enum(ok, MITSUAMI_ENUM_PROP_BUTTON_ROLE, 1);
    ui_add(buttons, cancel, ok, 0);
    ui_add(content, labelled_row("Processors", cpus), buttons, 0);
    ui_add(m->advanced, content, 0);
}

static void open_machine(Machine *m)
{
    if (m->window)
        return;
    /* Each opening starts from what's saved. A dialog is as tall as what
       it shows; a plain window has a size of its own. */
    m->form = m->saved;
    bool plain = launcher.open_as == 0;
    m->window = new_window(m->name, 360, plain ? 260 : -1);
    if (!plain)
        ui_check(mitsuami_set_modal(m->window, showcase_window(), launcher.open_as == 1 ? 0 : 1), "modal");
    ui_check(mitsuami_set_asks_before_closing(m->window, true), "asks");
    ui_on(m->window, machine_event, target(m, CLOSE));

    uint32_t content = ui_column(SP_LG);
    ui_padding(content, SP_XL);
    m->memory = ui_labelled(MITSUAMI_KIND_NUMBER_INPUT, "Memory (MB)");
    ui_check(mitsuami_set_range(m->memory, 16, 512, 16), "range");
    ui_set_number(m->memory, MITSUAMI_NUMBER_PROP_NUMBER, m->form.memory);
    ui_on(m->memory, machine_event, target(m, MEMORY));

    uint32_t cpus_row = ui_row(SP_MD);
    m->cpus_text = ui_text("");
    ui_check(mitsuami_set_grow(m->cpus_text, 1), "grow");
    ui_add(cpus_row, m->cpus_text, ui_button("Advanced\xE2\x80\xA6", machine_event, target(m, ADVANCED)), 0);

    m->maximized = ui_labelled(MITSUAMI_KIND_SWITCH, "Maximized");
    ui_on(m->maximized, machine_event, target(m, MAXIMIZED));
    uint32_t resizable = ui_labelled(MITSUAMI_KIND_SWITCH, "Resizable");
    ui_set_bool(resizable, MITSUAMI_BOOL_PROP_CHECKED, true);
    ui_on(resizable, machine_event, target(m, RESIZABLE));
    uint32_t switches = ui_row(SP_MD);
    ui_add(switches, ui_text("Maximized"), m->maximized, ui_text("Resizable"), resizable, 0);

    m->note = ui_text("Changes take effect the next time the machine starts.");
    uint32_t buttons = ui_row(SP_SM);
    ui_check(mitsuami_set_justify(buttons, 2), "justify");
    uint32_t cancel = ui_button("Cancel", machine_event, target(m, CANCEL));
    ui_set_enum(cancel, MITSUAMI_ENUM_PROP_BUTTON_ROLE, 2);
    m->save = ui_button("Save", machine_event, target(m, SAVE));
    ui_set_enum(m->save, MITSUAMI_ENUM_PROP_BUTTON_ROLE, 1);
    ui_add(buttons, cancel, m->save, 0);
    ui_add(content, labelled_row("Memory (MB)", m->memory), cpus_row, switches, m->note, buttons, 0);
    ui_add(m->window, content, 0);
    show_machine(m);
}

static uint32_t machine_row(Machine *m)
{
    uint32_t row = ui_row(SP_MD);
    uint32_t name = ui_text(m->name);
    ui_check(mitsuami_set_grow(name, 1), "grow");
    m->summary = ui_text("");
    m->edit = ui_button("Edit\xE2\x80\xA6", machine_event, target(m, EDIT));
    ui_add(row, name, m->summary, m->edit, 0);
    show_machine(m);
    return row;
}

static void about_event(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)node;
    if ((uintptr_t)user == 0 && event->kind == MITSUAMI_EVENT_KIND_CLOSE_REQUESTED) {
        launcher.about = 0;
    } else if ((uintptr_t)user == 1 && event->kind == MITSUAMI_EVENT_KIND_CLICK && !launcher.about) {
        launcher.about = new_window("About", 320, -1);
        ui_on(launcher.about, about_event, (void *)0);
        uint32_t content = ui_column(SP_SM);
        ui_padding(content, SP_XL);
        ui_add(content, ui_heading("mitsuami"), ui_text("Windows opened while the app runs."), 0);
        ui_add(launcher.about, content, 0);
    }
}

static void open_as(void *user, uint32_t node, const MitsuamiEvent *event)
{
    (void)user;
    (void)node;
    if (event->kind == MITSUAMI_EVENT_KIND_CHANGED)
        launcher.open_as = (size_t)event->index;
}

static void leave(void)
{
    for (size_t i = 0; i < 2; i++) {
        Machine *m = &launcher.machines[i];
        close_advanced(m);
        if (m->window)
            mitsuami_destroy(m->window);
        m->window = 0;
    }
    if (launcher.about)
        mitsuami_destroy(launcher.about);
    launcher.about = 0;
}

uint32_t page_windows(void)
{
    static const char *const ways[] = {"Plain windows", "Blocking this window", "Blocking the app"};
    memset(&launcher, 0, sizeof launcher);
    launcher.open_as = 1;
    launcher.machines[0].name = "Windows 98";
    launcher.machines[0].saved = (Settings){64, 1};
    launcher.machines[1].name = "Windows XP";
    launcher.machines[1].saved = (Settings){256, 2};
    showcase_on_leave(leave);

    uint32_t page = ui_column(SP_MD);
    ui_padding(page, SP_XL);
    uint32_t way = ui_select("Open machines as", ways, 3, launcher.open_as);
    ui_on(way, open_as, NULL);
    uint32_t about_row = ui_row(SP_NONE);
    ui_check(mitsuami_set_justify(about_row, 2), "justify");
    ui_add(about_row, ui_button("About", about_event, (void *)1), 0);
    ui_add(page, ui_styled("Machines", 1), labelled_row("Open machines as", way),
           machine_row(&launcher.machines[0]), machine_row(&launcher.machines[1]), about_row, 0);
    return page;
}
